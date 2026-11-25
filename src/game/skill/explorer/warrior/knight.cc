#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/page.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// DecodeForLocal reads Restoration n as a u16
constexpr int32_t kMaxRestorationValue = 0xFFFF;
// CheckPDamageMiss 0xD11130 only tests BlessingArmor n above 0
constexpr int32_t kBlessingArmorActive = 1;
// The 1210016 SkillValues slot, the blows the shield still absorbs
constexpr size_t kDivineShieldBlowsValue = 0;
// SecondaryStat::_ZtlSecureGet_bKnightsAura_ 0x1488110 +0x26C4 nonzero: caster
constexpr int32_t kKnightsAuraCaster = 1;
constexpr int32_t kKnightsAuraMember = 0;
// A member copy's caster, an extra DecodeForLocal never reads
constexpr size_t kKnightsAuraCasterIdExtra = 1;
// The 1211014 SkillValues slot, the steady clock ms of the next aura sync
constexpr size_t kAuraSyncReadyValue = 0;
// How often a caster's members and a member's caster are checked
constexpr std::chrono::milliseconds kAuraSyncInterval{1000};

constexpr int32_t kParashockGuard =
    SkillIdValue(SkillId::kKnightParashockGuard);

// The caster's own KnightsAura entry, nullptr for none or a member copy
[[nodiscard]] const stat::TemporaryStatEntry* FindCasterKnightsAura(
    const user::User& user) {
  const stat::TemporaryStatEntry* aura =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kKnightsAura);
  if (aura == nullptr || aura->reason != kParashockGuard ||
      aura->extra[stat::kKnightsAuraModeExtra] == kKnightsAuraMember) {
    return nullptr;
  }
  return aura;
}

// A party member of the caster, alive, inside the caster's level rect
[[nodiscard]] bool IsInAura(const user::User& caster,
                            const user::User& member) {
  const stat::TemporaryStatEntry* aura = FindCasterKnightsAura(caster);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(kParashockGuard);
  if (aura == nullptr || skill == nullptr || caster.dead() || member.dead() ||
      caster.field() != member.field() ||
      !caster.party().party_members().FindSlot(member.character_id()) ||
      !member.party().party_members().FindSlot(caster.character_id())) {
    return false;
  }
  const user::FieldPosition& from = caster.position();
  return IsInPartySkillRange(
      skill->GetLevelData(aura->value), {.x = from.x, .y = from.y},
      (from.move_action & 1) != 0,
      {.x = member.position().x, .y = member.position().y});
}

// The members in the box get a copy, one LP 45 each, only when they lack it
void SyncAuraMembers(const user::User& caster) {
  const stat::TemporaryStatEntry* aura = FindCasterKnightsAura(caster);
  const field::Field* field = caster.field();
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(kParashockGuard);
  if (aura == nullptr || field == nullptr || skill == nullptr ||
      caster.party().party_members().party_id == 0) {
    return;
  }
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    if (member_id == 0 || member_id == caster.character_id()) {
      continue;
    }
    user::User* member = field->user_pool().Find(member_id);
    if (member == nullptr ||
        member->buffs().temporary_stats().IsSet(
            CharacterTemporaryStat::kKnightsAura) ||
        !IsInAura(caster, *member)) {
      continue;
    }
    stat::TemporaryStatEntry copy = MakeSkillTemporaryStat(
        CharacterTemporaryStat::kKnightsAura, aura->value, *skill, aura->value,
        stat::TemporaryStatClock::now());
    copy.expire = stat::TemporaryStatClock::time_point::max();
    copy.extra[stat::kKnightsAuraModeExtra] = kKnightsAuraMember;
    copy.extra[kKnightsAuraCasterIdExtra] =
        static_cast<int32_t>(caster.character_id());
    member->buffs().SetTemporaryStat(std::span(&copy, 1));
  }
}

// A member copy ends once its caster is gone, out of the party or the box
void CheckAuraCaster(user::User& member) {
  const stat::TemporaryStatEntry* aura = member.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kKnightsAura);
  const field::Field* field = member.field();
  if (aura == nullptr || aura->reason != kParashockGuard ||
      aura->extra[stat::kKnightsAuraModeExtra] != kKnightsAuraMember) {
    return;
  }
  const user::User* caster =
      field == nullptr ? nullptr
                       : field->user_pool().Find(static_cast<uint32_t>(
                             aura->extra[kKnightsAuraCasterIdExtra]));
  if (caster == nullptr || !IsInAura(*caster, member)) {
    member.buffs().ResetTemporaryStat(kParashockGuard);
  }
}

void SyncAura(user::User& user) {
  if (FindCasterKnightsAura(user) != nullptr) {
    SyncAuraMembers(user);
  } else {
    CheckAuraCaster(user);
  }
}

}  // namespace

LONEMS_ATTACK_HANDLER(SkillId::kKnightLightningCharge) {
  ApplyChargeStatuses(user, request, skill, result);
}

// Restoration n counts y per cast in the window, the icon shows n / y
LONEMS_SKILL_HANDLER(SkillId::kKnightHpRecovery) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t held = user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kRestoration);
  const int64_t mhp = user.stat().basic_stat().mhp;
  const int64_t room = mhp - user.character_data().character_stat().hp;
  const int64_t heal = std::min(
      mhp * std::max(data.x() - held, data.z()) / util::kPercent32, room);
  if (heal > 0) {
    user.stat().IncHp(static_cast<int32_t>(heal));
  }
  const stat::TemporaryStatEntry restoration =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kRestoration,
                             std::min(held + data.y(), kMaxRestorationValue),
                             skill, level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&restoration, 1));
}

// CombatOrders n is the skill levels RecalcStats adds, members copy it
LONEMS_SKILL_BUFF(SkillId::kKnightCombatOrders,
                  {CharacterTemporaryStat::kCombatOrders, wz::SkillField::kX})

// PDamageForMvP 0xD1182A reads PAD and MAD n of 1211013 as a percent
LONEMS_SKILL_HANDLER(SkillId::kKnightThreaten) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t enhance_rate = LearnedValue(
      user, SkillId::kPaladinThreatenEnhance, &wz::SkillLevelData::x);
  const int32_t enhance_acc = LearnedValue(
      user, SkillId::kPaladinThreatenEnhance, &wz::SkillLevelData::y);
  const int32_t prop =
      data.prop() + LearnedValue(user, SkillId::kPaladinThreatenOpportunity,
                                 &wz::SkillLevelData::prop);
  const std::chrono::seconds time(
      data.time() + LearnedValue(user, SkillId::kPaladinThreatenPersist,
                                 &wz::SkillLevelData::time));
  const field::FieldClock::time_point now = field::FieldClock::now();
  const auto make = [&](const mob::MobStatFlag status, const int32_t value,
                        const std::chrono::seconds duration) {
    return mob::MobTemporaryStatEntry{.stat = status,
                                      .value = value,
                                      .reason = request.skill_id,
                                      .expire = now + duration};
  };
  const std::array weakened = {
      make(mob::MobStatFlag::kPAD, data.x() + enhance_rate, time),
      make(mob::MobStatFlag::kMAD, data.x() + enhance_rate, time),
      make(mob::MobStatFlag::kPDR, data.y() + enhance_rate, time),
      make(mob::MobStatFlag::kMDR, data.y() + enhance_rate, time),
  };
  const user::FieldPosition& caster = user.position();
  const std::span<const uint32_t> listed = request.target_mobs.list();
  for (const uint32_t mob_id : listed.first(
           std::min(listed.size(),
                    static_cast<size_t>(std::max(data.mob_count(), 0))))) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !IsInPartySkillRange(data, {.x = caster.x, .y = caster.y},
                             (caster.move_action & 1) != 0,
                             {.x = mob->x(), .y = mob->y()}) ||
        !RollSkillProp(*field, prop)) {
      continue;
    }
    const mob::MobTemporaryStatEntry accuracy =
        make(mob::MobStatFlag::kACC,
             -(mob->mob_template().acc() * (data.z() + enhance_acc) /
               util::kPercent32),
             std::chrono::seconds(data.sub_time()));
    std::ignore = field->SetMobTemporaryStat(mob_id, weakened, now);
    std::ignore =
        field->SetMobTemporaryStat(mob_id, std::span(&accuracy, 1), now);
  }
}

// subProp of the client's Page guards stun the mob it blocked
LONEMS_SKILL_EVENT(SkillId::kKnightShieldMastery, SkillEvent::kMobHitMissed) {
  const SkillEventData::MobHitMissed& missed = event.mob_hit_missed;
  const int32_t job = user.character_data().character_stat().job;
  field::Field* field = user.field();
  if (level <= 0 || missed.page_guard == combat::PageGuard::kNone ||
      field == nullptr ||
      (job != job::JobId(job::Job::kKnight) &&
       job != job::JobId(job::Job::kPaladin)) ||
      !stat::IsShieldEquipped(user.character_data())) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(missed.mob_id);
  if (mob == nullptr || mob->dead() || mob->mob_template().boss() != 0 ||
      std::abs(mob->x() - user.position().x) > constants::kHitRangeX ||
      std::abs(mob->y() - user.position().y) > constants::kHitRangeY) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!RollSkillProp(*field, data.sub_prop())) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill.skill_id(),
      .expire = now + std::chrono::seconds(data.time())};
  std::ignore =
      field->SetMobTemporaryStat(missed.mob_id, std::span(&stun, 1), now);
}

// No client code rolls the shield: prop on a hit, then x blows and cooltime
LONEMS_SKILL_EVENT(SkillId::kKnightDivineShield, SkillEvent::kHit) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const field::Field* field = user.field();
  if (level <= 0 || event.hit.lethal || event.hit.damage <= 0 ||
      field == nullptr ||
      user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kBlessingArmor) ||
      user.skills().IsSkillCoolingDown(skill.skill_id(), now)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!RollSkillProp(*field, data.prop())) {
    return;
  }
  const stat::TemporaryStatClock::time_point stat_now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBlessingArmor,
                             kBlessingArmorActive, skill, level, stat_now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBlessingArmorIncPAD,
                             data.epad(), skill, level, stat_now),
  };
  user.buffs().SetTemporaryStat(entries);
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kDivineShieldBlowsValue, data.x());
  user.skills().SetSkillCooltime(skill.skill_id(), data.cooltime(), now);
}

// Each blow the shield turned into a miss counts. One LP 46 at the last
LONEMS_SKILL_EVENT(SkillId::kKnightDivineShield, SkillEvent::kMobHitMissed) {
  const stat::TemporaryStatEntry* shield = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kBlessingArmor);
  if (shield == nullptr || shield->reason != skill.skill_id()) {
    return;
  }
  const int64_t stored = user.skills().skill_values().Get(
      skill.skill_id(), kDivineShieldBlowsValue);
  const int64_t left =
      (stored > 0 ? stored : skill.GetLevelData(std::max(level, 1)).x()) - 1;
  if (left <= 0) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
    return;
  }
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kDivineShieldBlowsValue, left);
}

LONEMS_SKILL_EVENT(SkillId::kKnightDivineShield,
                   SkillEvent::kTemporaryStatEnded) {
  user.skills().ClearSkillValues(skill.skill_id());
}

// A toggle: the client sends CP 230 while KnightsAura extra 0 is nonzero
LONEMS_SKILL_HANDLER(SkillId::kKnightParashockGuard) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kKnightsAura, level, skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePDDR,
                             data.indie_pdd_r(), skill, level, now),
  };
  for (stat::TemporaryStatEntry& entry : entries) {
    entry.expire = stat::TemporaryStatClock::time_point::max();
    entry.caster_only = true;
  }
  entries[0].extra[stat::kKnightsAuraModeExtra] = kKnightsAuraCaster;
  user.buffs().SetTemporaryStat(entries);
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kAuraSyncReadyValue,
      util::NowSteadyMillis() + kAuraSyncInterval.count());
  SyncAuraMembers(user);
}

LONEMS_SKILL_EVENT(SkillId::kKnightParashockGuard, SkillEvent::kFieldTick) {
  if (!user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kKnightsAura)) {
    if (user.skills().skill_values().Has(skill.skill_id())) {
      user.skills().ClearSkillValues(skill.skill_id());
    }
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms <
      user.skills().skill_values().Get(skill.skill_id(), kAuraSyncReadyValue)) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(skill.skill_id(), kAuraSyncReadyValue,
                                  now_ms + kAuraSyncInterval.count());
  SyncAura(user);
}

// A copy that rode a migration ends here, a caster's aura reaches the field
LONEMS_SKILL_EVENT(SkillId::kKnightParashockGuard, SkillEvent::kEnterField) {
  SyncAura(user);
}

// The caster's aura ended: every member copy of it ends with it
LONEMS_SKILL_EVENT(SkillId::kKnightParashockGuard,
                   SkillEvent::kTemporaryStatEnded) {
  const auto aura = std::ranges::find(event.temporary_stat_ended.entries,
                                      CharacterTemporaryStat::kKnightsAura,
                                      &stat::TemporaryStatEntry::stat);
  const field::Field* field = user.field();
  if (aura == event.temporary_stat_ended.entries.end() ||
      aura->extra[stat::kKnightsAuraModeExtra] == kKnightsAuraMember ||
      field == nullptr) {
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
        member->buffs().temporary_stats().Get(
            CharacterTemporaryStat::kKnightsAura);
    if (copy != nullptr && copy->reason == kParashockGuard &&
        copy->extra[stat::kKnightsAuraModeExtra] == kKnightsAuraMember &&
        static_cast<uint32_t>(copy->extra[kKnightsAuraCasterIdExtra]) ==
            user.character_id()) {
      member->buffs().ResetTemporaryStat(kParashockGuard);
    }
  }
}

}  // namespace lonems::game::skill
