#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/wizard_thunder_cold.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// TryDoingMagicAttack 0x14FAE10 chain range when the level's y is 0
constexpr int32_t kDefaultChainLightningRange = 150;
// _ZtlSecureGet_bIceAura_ 0xFF0590: extra 0 -> SS+9828, nonzero is the caster
constexpr size_t kIceAuraModeExtra = 0;
constexpr int32_t kIceAuraCaster = 1;
constexpr int32_t kIceAuraMember = 0;
// A member copy's caster, an extra DecodeForLocal never reads
constexpr size_t kIceAuraCasterIdExtra = 1;
// The 2221054 SkillValues slot, the steady clock ms of the next aura sync
constexpr size_t kIceAuraSyncReadyValue = 0;

constexpr int32_t kAbsoluteZeroAura =
    SkillIdValue(SkillId::kArchmageThunderColdAbsoluteZeroAura);

// NotDamaged r 2221011 is IsSpecialNotDamagedStat 0x1410510's special case
void GuardFreezingBreath(user::User& user, const wz::SkillEntry& skill,
                         const int32_t level,
                         const stat::TemporaryStatClock::time_point now) {
  const stat::TemporaryStatEntry* guard =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kNotDamaged);
  if (guard != nullptr && (guard->reason != skill.skill_id() ||
                           guard->expire - now > kFreezingBreathGuardRenew)) {
    return;
  }
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now);
  entry.duration_ms = static_cast<int32_t>(kFreezingBreathGuardTime.count());
  entry.expire = now + kFreezingBreathGuardTime;
  entry.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

// A listed mob frozen by the breath is renewed once half its freeze is gone
void FreezeBreathTargets(const user::User& user, field::Field& field,
                         const int32_t skill_id, const wz::SkillLevelData& data,
                         const SkillTargetMobs& targets,
                         const field::FieldClock::time_point now) {
  const user::FieldPosition& from = user.position();
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = from.x, .y = from.y}, (from.move_action & 1) != 0);
  if (!rect) {
    return;
  }
  const std::span<const uint32_t> listed = targets.list();
  for (const uint32_t mob_id : listed.first(
           std::min(listed.size(),
                    static_cast<size_t>(std::max(data.mob_count(), 0))))) {
    if (user.field() != &field) {
      return;
    }
    const mob::Mob* mob = field.mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !rect->ContainsMob(*mob, kFreezingBreathRectSlack)) {
      continue;
    }
    const std::chrono::milliseconds time =
        mob->IsBossMob()
            ? std::chrono::milliseconds(constants::kFreezingBreathFreezeTime) /
                  kBossFreezeDivisor
            : std::chrono::milliseconds(constants::kFreezingBreathFreezeTime);
    const mob::MobTemporaryStatEntry* frozen =
        mob->GetTemporaryStat(mob::MobStatFlag::kFreeze);
    if (frozen != nullptr && frozen->reason == skill_id &&
        frozen->expire - now > time / 2) {
      continue;
    }
    const field::FieldClock::time_point expire = now + time;
    const std::array stats = {
        mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kFreeze,
                                   .value = kSkillMobStatusActive,
                                   .reason = skill_id,
                                   .expire = expire},
        mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kPDR,
                                   .value = data.x(),
                                   .reason = skill_id,
                                   .expire = expire},
        mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kMDR,
                                   .value = data.y(),
                                   .reason = skill_id,
                                   .expire = expire},
    };
    std::ignore = field.SetMobTemporaryStat(mob_id, stats, now);
  }
}

// The caster's own IceAura entry, nullptr for none or a member copy
[[nodiscard]] const stat::TemporaryStatEntry* FindCasterIceAura(
    const user::User& user) {
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kIceAura);
  if (aura == nullptr || aura->reason != kAbsoluteZeroAura ||
      aura->extra[kIceAuraModeExtra] == kIceAuraMember) {
    return nullptr;
  }
  return aura;
}

// IceAura n is the level whose y SetDamaged 0x150CE54 absorbs, then x and v
void ApplyIceAura(user::User& target, const wz::SkillEntry& skill,
                  const int32_t level, const int32_t mode,
                  const uint32_t caster_id) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 4> entries{};
  size_t count = 0;
  const auto add = [&](const CharacterTemporaryStat temporary_stat,
                       const int32_t value) {
    const stat::TemporaryStatEntry* held =
        target.buffs().temporary_stats().Get(temporary_stat);
    if (value <= 0 || (held != nullptr && held->reason != skill.skill_id())) {
      return;
    }
    entries[count] =
        MakeSkillTemporaryStat(temporary_stat, value, skill, level, now);
    HoldUntilToggledOff(entries[count], now);
    entries[count].caster_only = true;
    ++count;
  };
  add(CharacterTemporaryStat::kIceAura, level);
  if (count == 0) {
    return;
  }
  entries[0].extra[kIceAuraModeExtra] = mode;
  entries[0].extra[kIceAuraCasterIdExtra] = static_cast<int32_t>(caster_id);
  add(CharacterTemporaryStat::kStance, data.x());
  add(CharacterTemporaryStat::kAsrR, data.v());
  add(CharacterTemporaryStat::kTerR, data.v());
  target.buffs().SetTemporaryStat(std::span(entries).first(count));
}

// A party member of the caster, alive, inside the caster's level rect
[[nodiscard]] bool IsInIceAura(const user::User& caster,
                               const wz::SkillEntry& skill,
                               const user::User& member) {
  const stat::TemporaryStatEntry* aura = FindCasterIceAura(caster);
  if (aura == nullptr || caster.dead() || member.dead() ||
      caster.field() != member.field() ||
      !caster.party().party_members().FindSlot(member.character_id()) ||
      !member.party().party_members().FindSlot(caster.character_id())) {
    return false;
  }
  const user::FieldPosition& from = caster.position();
  return IsInPartySkillRange(
      skill.GetLevelData(aura->value), {.x = from.x, .y = from.y},
      (from.move_action & 1) != 0,
      {.x = member.position().x, .y = member.position().y});
}

void SyncIceAuraMembers(const user::User& caster, const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* aura = FindCasterIceAura(caster);
  const field::Field* field = caster.field();
  if (aura == nullptr || field == nullptr ||
      caster.party().party_members().party_id == 0) {
    return;
  }
  const int32_t level = aura->value;
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    if (member_id == 0 || member_id == caster.character_id()) {
      continue;
    }
    user::User* member = field->user_pool().Find(member_id);
    if (member == nullptr ||
        member->buffs().temporary_stats().IsSet(
            CharacterTemporaryStat::kIceAura) ||
        !IsInIceAura(caster, skill, *member)) {
      continue;
    }
    ApplyIceAura(*member, skill, level, kIceAuraMember, caster.character_id());
  }
}

// A member copy ends once its caster is gone, out of the party or the box
void CheckIceAuraCaster(user::User& member, const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* aura =
      member.buffs().temporary_stats().Get(CharacterTemporaryStat::kIceAura);
  const field::Field* field = member.field();
  if (aura == nullptr || aura->reason != kAbsoluteZeroAura ||
      aura->extra[kIceAuraModeExtra] != kIceAuraMember) {
    return;
  }
  const user::User* caster =
      field == nullptr ? nullptr
                       : field->user_pool().Find(static_cast<uint32_t>(
                             aura->extra[kIceAuraCasterIdExtra]));
  if (caster == nullptr || !IsInIceAura(*caster, skill, member)) {
    member.buffs().ResetTemporaryStat(kAbsoluteZeroAura);
  }
}

void SyncIceAura(user::User& user, const wz::SkillEntry& skill) {
  if (FindCasterIceAura(user) != nullptr) {
    SyncIceAuraMembers(user, skill);
  } else {
    CheckIceAuraCaster(user, skill);
  }
}

}  // namespace

bool IsIceAuraCaster(const user::User& user) {
  return FindCasterIceAura(user) != nullptr;
}

// The chain hops from a hit mob to the next within y (TryDoingMagicAttack)
LONEMS_ATTACK_GATE(SkillId::kArchmageThunderColdChainLightning) {
  const int32_t reach =
      (skill.y() > 0 ? skill.y() : kDefaultChainLightningRange) +
      kChainLightningRangeSlack;
  const std::span<const combat::AttackTarget> targets = request.target_list();
  for (size_t index = 1; index < targets.size(); ++index) {
    const combat::AttackTarget& next = targets[index];
    if (std::ranges::none_of(targets.first(index),
                             [&](const combat::AttackTarget& prior) {
                               return std::abs(next.x - prior.x) <= reach &&
                                      std::abs(next.y - prior.y) <= reach;
                             })) {
      return {.result = combat::AttackGateResult::kRefuse,
              .reason = "a chain target beyond the reach of every earlier one"};
    }
  }
  return {};
}

// Its text: each normal target is stunned for time s on a prop roll
LONEMS_ATTACK_HANDLER(SkillId::kArchmageThunderColdChainLightning) {
  StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
}

LONEMS_ATTACK_HANDLER(SkillId::kArchmageThunderColdBlizzard1007) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// The spear the LP 672 for a CP 145 during Blizzard's cooltime allowed
LONEMS_ATTACK_HANDLER(SkillId::kArchmageThunderColdBlizzard14) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// Each pass of a live orb, its throw paid the MP and the cooltime
LONEMS_ATTACK_HANDLER(SkillId::kArchmageThunderColdFrozenOrb) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// TryDoingPreparedSkill 0x1556D93 holds it at most time s
LONEMS_SKILL_TICK(SkillId::kArchmageThunderColdFreezingBreath) {
  field::Field* field = user.field();
  const std::optional<combat::KeydownHold>& hold = user.skills().keydown_hold();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || !hold ||
      now - hold->started >
          std::chrono::seconds(data.time()) + kFreezingBreathHoldSlack) {
    return false;
  }
  GuardFreezingBreath(user, skill, level, now);
  FreezeBreathTargets(user, *field, skill.skill_id(), data, request.target_mobs,
                      now);
  return true;
}

// DoActiveSkill_Aura 0x1547C50 casts it, CP 230 ends it
LONEMS_SKILL_HANDLER(SkillId::kArchmageThunderColdAbsoluteZeroAura) {
  ApplyIceAura(user, skill, level, kIceAuraCaster, user.character_id());
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kIceAuraSyncReadyValue,
      util::NowSteadyMillis() + kIceAuraSyncInterval.count());
  SyncIceAuraMembers(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kArchmageThunderColdAbsoluteZeroAura,
                   SkillEvent::kFieldTick) {
  if (!user.buffs().temporary_stats().IsSet(CharacterTemporaryStat::kIceAura)) {
    if (user.skills().skill_values().Has(skill.skill_id())) {
      user.skills().ClearSkillValues(skill.skill_id());
    }
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skills().skill_values().Get(skill.skill_id(),
                                                kIceAuraSyncReadyValue)) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(skill.skill_id(), kIceAuraSyncReadyValue,
                                  now_ms + kIceAuraSyncInterval.count());
  SyncIceAura(user, skill);
}

// A copy that rode a migration ends here, a caster's aura reaches the field
LONEMS_SKILL_EVENT(SkillId::kArchmageThunderColdAbsoluteZeroAura,
                   SkillEvent::kEnterField) {
  SyncIceAura(user, skill);
}

// The caster's aura ended: every member copy of it ends with it
LONEMS_SKILL_EVENT(SkillId::kArchmageThunderColdAbsoluteZeroAura,
                   SkillEvent::kTemporaryStatEnded) {
  const auto aura = std::ranges::find(event.temporary_stat_ended.entries,
                                      CharacterTemporaryStat::kIceAura,
                                      &stat::TemporaryStatEntry::stat);
  const field::Field* field = user.field();
  if (aura == event.temporary_stat_ended.entries.end() ||
      aura->extra[kIceAuraModeExtra] == kIceAuraMember || field == nullptr) {
    return;
  }
  for (const uint32_t member_id : user.party().party_members().character_ids) {
    user::User* member = member_id == 0 || member_id == user.character_id()
                             ? nullptr
                             : field->user_pool().Find(member_id);
    if (member == nullptr) {
      continue;
    }
    const stat::TemporaryStatEntry* copy =
        member->buffs().temporary_stats().Get(CharacterTemporaryStat::kIceAura);
    if (copy != nullptr && copy->reason == kAbsoluteZeroAura &&
        copy->extra[kIceAuraModeExtra] == kIceAuraMember &&
        static_cast<uint32_t>(copy->extra[kIceAuraCasterIdExtra]) ==
            user.character_id()) {
      member->buffs().ResetTemporaryStat(kAbsoluteZeroAura);
    }
  }
}

}  // namespace lonems::game::skill
