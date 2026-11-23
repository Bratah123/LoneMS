#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;
using wz::SkillField;

// 0x437B10 -> SS+12384, CUser::ShowAffectedSkillAni reads 1 as the caster
constexpr size_t kZeroAuraModeExtra = 0;
constexpr int32_t kZeroAuraCaster = 1;
constexpr int32_t kZeroAuraMember = 0;
// A member copy's caster, an extra DecodeForLocal never reads
constexpr size_t kZeroAuraCasterIdExtra = 1;
// The aura skill's SkillValues slot, the steady clock ms of the next sync
constexpr size_t kZeroAuraSyncReadyValue = 0;
// How often a caster's members and a member's caster are checked
constexpr std::chrono::milliseconds kZeroAuraSyncInterval{1000};

// IsSetReviveOnce 0x40CAD0 tests ReviveOnce n only for nonzero
constexpr int32_t kReviveOnceActive = 1;

// The 100000267 SkillValues slots: the skill of the last stack, the last cut
constexpr size_t kDoubletimeLastStackValue = 0;
constexpr size_t kDoubletimeLastCutValue = 1;

// The 100001261 SkillValues slots: the area pulsed, the pulses it gave
constexpr size_t kTimeDistortionAreaValue = 0;
constexpr size_t kTimeDistortionPulseValue = 1;

// is_zero_skill 0xC6D5E0: the skill ids of the jobs 10000 to 10112
constexpr int32_t kFirstZeroSkillId = 100000000;
constexpr int32_t kZeroSkillIdEnd = 101130000;

constexpr int32_t kDivineForce = SkillIdValue(SkillId::kZeroJrDivineForce);
constexpr int32_t kDivineSpeed = SkillIdValue(SkillId::kZeroJrDivineSpeed);
constexpr int32_t kTimeHolding = SkillIdValue(SkillId::kZeroJrTimeHolding);
constexpr int32_t kRewind = SkillIdValue(SkillId::kZeroJrRewind);
constexpr int32_t kDoubletime = SkillIdValue(SkillId::kZeroJrDoubletime);
constexpr int32_t kTimeDistortion =
    SkillIdValue(SkillId::kZeroJrTimeDistortion);

struct AuraStat {
  CharacterTemporaryStat stat;
  SkillField field;
};

// One Zero aura: its own stat and the Indie stats from its level data
struct ZeroAura {
  int32_t skill_id;
  CharacterTemporaryStat stat;
  std::span<const AuraStat> indie;
};

constexpr std::array kDivineForceStats = {
    AuraStat{.stat = CharacterTemporaryStat::kIndiePAD,
             .field = SkillField::kIndiePad},
    AuraStat{.stat = CharacterTemporaryStat::kIndieMAD,
             .field = SkillField::kIndieMad},
    AuraStat{.stat = CharacterTemporaryStat::kIndiePDD,
             .field = SkillField::kIndiePdd},
    AuraStat{.stat = CharacterTemporaryStat::kIndieMDD,
             .field = SkillField::kIndieMdd},
    AuraStat{.stat = CharacterTemporaryStat::kIndieTerR,
             .field = SkillField::kIndieTerR},
    AuraStat{.stat = CharacterTemporaryStat::kIndieAsrR,
             .field = SkillField::kIndieAsrR},
};
constexpr std::array kDivineSpeedStats = {
    AuraStat{.stat = CharacterTemporaryStat::kIndieSpeed,
             .field = SkillField::kIndieSpeed},
    AuraStat{.stat = CharacterTemporaryStat::kIndieJump,
             .field = SkillField::kIndieJump},
    AuraStat{.stat = CharacterTemporaryStat::kIndieEVA,
             .field = SkillField::kIndieEva},
    AuraStat{.stat = CharacterTemporaryStat::kIndieACC,
             .field = SkillField::kIndieAcc},
    AuraStat{.stat = CharacterTemporaryStat::kIndieBooster,
             .field = SkillField::kIndieBooster},
};

constexpr ZeroAura kDivineForceAura{
    .skill_id = kDivineForce,
    .stat = CharacterTemporaryStat::kZeroAuraStr,
    .indie = kDivineForceStats};
constexpr ZeroAura kDivineSpeedAura{
    .skill_id = kDivineSpeed,
    .stat = CharacterTemporaryStat::kZeroAuraSpd,
    .indie = kDivineSpeedStats};

// The caster's own aura entry, nullptr for none or a member copy
[[nodiscard]] const stat::TemporaryStatEntry* FindCasterAura(
    const user::User& user, const ZeroAura& aura) {
  const stat::TemporaryStatEntry* entry =
      user.buffs().temporary_stats().Get(aura.stat);
  if (entry == nullptr || entry->reason != aura.skill_id ||
      entry->extra[kZeroAuraModeExtra] == kZeroAuraMember) {
    return nullptr;
  }
  return entry;
}

// The aura stat with n = level and its Indie stats, all until toggled off
void ApplyZeroAura(user::User& target, const ZeroAura& aura,
                   const wz::SkillEntry& skill, const int32_t level,
                   const int32_t mode, const uint32_t caster_id) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, kDivineForceStats.size() + 1> entries{};
  size_t count = 0;
  const auto add = [&](const CharacterTemporaryStat temporary_stat,
                       const int32_t value) {
    if (value == 0 || count == entries.size()) {
      return;
    }
    entries[count] =
        MakeSkillTemporaryStat(temporary_stat, value, skill, level, now);
    HoldUntilToggledOff(entries[count], now);
    entries[count].caster_only = true;
    ++count;
  };
  add(aura.stat, level);
  if (count == 0) {
    return;
  }
  entries[0].extra[kZeroAuraModeExtra] = mode;
  entries[0].extra[kZeroAuraCasterIdExtra] = static_cast<int32_t>(caster_id);
  for (const AuraStat& indie : aura.indie) {
    add(indie.stat, data.Get(indie.field));
  }
  target.buffs().SetTemporaryStat(std::span(entries).first(count));
}

// A party member of the caster, alive, inside the caster's level rect
[[nodiscard]] bool IsInZeroAura(const user::User& caster, const ZeroAura& aura,
                                const wz::SkillEntry& skill,
                                const user::User& member) {
  const stat::TemporaryStatEntry* entry = FindCasterAura(caster, aura);
  if (entry == nullptr || caster.dead() || member.dead() ||
      caster.field() != member.field() ||
      !caster.party().party_members().FindSlot(member.character_id()) ||
      !member.party().party_members().FindSlot(caster.character_id())) {
    return false;
  }
  const user::FieldPosition& from = caster.position();
  return IsInPartySkillRange(
      skill.GetLevelData(entry->value), {.x = from.x, .y = from.y},
      (from.move_action & 1) != 0,
      {.x = member.position().x, .y = member.position().y});
}

// The members in the box get a copy, one LP 45 each, only when they lack it
void SyncZeroAuraMembers(const user::User& caster, const ZeroAura& aura,
                         const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* entry = FindCasterAura(caster, aura);
  const field::Field* field = caster.field();
  if (entry == nullptr || field == nullptr ||
      caster.party().party_members().party_id == 0) {
    return;
  }
  const int32_t level = entry->value;
  for (const uint32_t member_id :
       caster.party().party_members().character_ids) {
    if (member_id == 0 || member_id == caster.character_id()) {
      continue;
    }
    user::User* member = field->user_pool().Find(member_id);
    if (member == nullptr ||
        member->buffs().temporary_stats().IsSet(aura.stat) ||
        !CanReceivePartySkill(aura.skill_id,
                              member->character_data().character_stat().job) ||
        !IsInZeroAura(caster, aura, skill, *member)) {
      continue;
    }
    ApplyZeroAura(*member, aura, skill, level, kZeroAuraMember,
                  caster.character_id());
  }
}

// A member copy ends once its caster is gone, out of the party or the box
void CheckZeroAuraCaster(user::User& member, const ZeroAura& aura,
                         const wz::SkillEntry& skill) {
  const stat::TemporaryStatEntry* entry =
      member.buffs().temporary_stats().Get(aura.stat);
  const field::Field* field = member.field();
  if (entry == nullptr || entry->reason != aura.skill_id ||
      entry->extra[kZeroAuraModeExtra] != kZeroAuraMember) {
    return;
  }
  const user::User* caster =
      field == nullptr ? nullptr
                       : field->user_pool().Find(static_cast<uint32_t>(
                             entry->extra[kZeroAuraCasterIdExtra]));
  if (caster == nullptr || !IsInZeroAura(*caster, aura, skill, member)) {
    member.buffs().ResetTemporaryStat(aura.skill_id);
  }
}

void SyncZeroAura(user::User& user, const ZeroAura& aura,
                  const wz::SkillEntry& skill) {
  if (FindCasterAura(user, aura) != nullptr) {
    SyncZeroAuraMembers(user, aura, skill);
  } else {
    CheckZeroAuraCaster(user, aura, skill);
  }
}

// DoActiveSkill 0x154E859 sends CP 230 for the other aura before this CP 229
void CastZeroAura(user::User& user, const ZeroAura& aura,
                  const wz::SkillEntry& skill, const int32_t level) {
  const ZeroAura& other =
      aura.skill_id == kDivineForce ? kDivineSpeedAura : kDivineForceAura;
  if (FindCasterAura(user, other) != nullptr) {
    user.buffs().ResetTemporaryStat(other.skill_id);
  }
  ApplyZeroAura(user, aura, skill, level, kZeroAuraCaster, user.character_id());
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kZeroAuraSyncReadyValue,
      util::NowSteadyMillis() + kZeroAuraSyncInterval.count());
  SyncZeroAuraMembers(user, aura, skill);
}

void TickZeroAura(user::User& user, const ZeroAura& aura,
                  const wz::SkillEntry& skill) {
  if (!user.buffs().temporary_stats().IsSet(aura.stat)) {
    if (user.skills().skill_values().Has(skill.skill_id())) {
      user.skills().ClearSkillValues(skill.skill_id());
    }
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skills().skill_values().Get(skill.skill_id(),
                                                kZeroAuraSyncReadyValue)) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(skill.skill_id(), kZeroAuraSyncReadyValue,
                                  now_ms + kZeroAuraSyncInterval.count());
  SyncZeroAura(user, aura, skill);
}

// The caster's aura ended: every member copy of it ends with it
void EndZeroAuraCopies(const user::User& user, const ZeroAura& aura,
                       const SkillEventData::TemporaryStatEnded& ended) {
  const auto entry = std::ranges::find(ended.entries, aura.stat,
                                       &stat::TemporaryStatEntry::stat);
  const field::Field* field = user.field();
  if (entry == ended.entries.end() ||
      entry->extra[kZeroAuraModeExtra] == kZeroAuraMember || field == nullptr) {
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
        member->buffs().temporary_stats().Get(aura.stat);
    if (copy != nullptr && copy->reason == aura.skill_id &&
        copy->extra[kZeroAuraModeExtra] == kZeroAuraMember &&
        static_cast<uint32_t>(copy->extra[kZeroAuraCasterIdExtra]) ==
            user.character_id()) {
      member->buffs().ResetTemporaryStat(aura.skill_id);
    }
  }
}

// The form whose attack it is. A beginner attack belongs to the main form
[[nodiscard]] bool IsAlphaAttack(const user::User& user,
                                 const int32_t skill_id) {
  if (IsZeroAlphaSkill(skill_id)) {
    return true;
  }
  if (IsZeroBetaSkill(skill_id)) {
    return false;
  }
  return !IsZeroBetaMain(user);
}

[[nodiscard]] std::span<const wz::SkillEntry> ZeroSkillEntries() {
  const std::span<const wz::SkillEntry> skills = wz::SkillInfo::Get().skills();
  const auto first = std::ranges::lower_bound(skills, kFirstZeroSkillId, {},
                                              &wz::SkillEntry::skill_id);
  const auto end = std::ranges::lower_bound(skills, kZeroSkillIdEnd, {},
                                            &wz::SkillEntry::skill_id);
  return {first, end};
}

// Detect on an Alpha attack, Strength on a Beta one: one stack per new skill
void AddDoubletimeStack(user::User& user, const int32_t attack_skill_id) {
  const bool alpha = IsAlphaAttack(user, attack_skill_id);
  const CharacterTemporaryStat temporary_stat =
      alpha ? CharacterTemporaryStat::kTimeFastABuff
            : CharacterTemporaryStat::kTimeFastBBuff;
  const int32_t stack_skill_id =
      SkillIdValue(alpha ? SkillId::kZeroJrDoubletimeRecon
                         : SkillId::kZeroJrDoubletimeCombat);
  const wz::SkillEntry* stack_skill =
      wz::SkillInfo::Get().GetSkill(stack_skill_id);
  if (stack_skill == nullptr || stack_skill->max_level() <= 0) {
    return;
  }
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(temporary_stat);
  if (held != nullptr && held->reason != stack_skill_id) {
    held = nullptr;
  }
  if (held != nullptr &&
      user.skills().skill_values().Get(
          kDoubletime, kDoubletimeLastStackValue) == attack_skill_id) {
    return;
  }
  const int32_t stacks =
      held == nullptr ? 1 : std::min(held->value + 1, stack_skill->max_level());
  const stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(temporary_stat, stacks, *stack_skill, stacks,
                             stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
  const int64_t last_stack = attack_skill_id;
  std::ignore = user.skills().SetSkillValue(
      kDoubletime, kDoubletimeLastStackValue, last_stack);
}

// Every running Zero attack cooltime loses x ms, at most once per cooltime ms
void CutZeroAttackCooltimes(user::User& user, const wz::SkillLevelData& data) {
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t last =
      user.skills().skill_values().Get(kDoubletime, kDoubletimeLastCutValue);
  if (data.x() <= 0 || (last != 0 && now_ms - last < data.cooltime())) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(kDoubletime, kDoubletimeLastCutValue, now_ms);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  for (const wz::SkillEntry& entry : ZeroSkillEntries()) {
    const int32_t skill_id = entry.skill_id();
    if (!entry.Has(SkillField::kDamage) ||
        !user.skills().IsSkillCoolingDown(skill_id, now)) {
      continue;
    }
    const int64_t left = std::chrono::duration_cast<std::chrono::milliseconds>(
                             user.skills().SkillCooltimeLeft(skill_id, now))
                             .count();
    const int64_t cut = std::max<int64_t>(left - data.x(), 0);
    const int64_t seconds =
        (cut + util::kMillisPerSecond - 1) / util::kMillisPerSecond;
    if (seconds <
        (left + util::kMillisPerSecond - 1) / util::kMillisPerSecond) {
      user.skills().SetSkillCooltime(skill_id, static_cast<int32_t>(seconds),
                                     now);
    }
  }
}

// Its text: mobs inside lose buffs, take x% more, stun. The party is cured
void PulseTimeDistortion(field::Field& field, user::User& owner,
                         const field::AffectedArea& area,
                         const wz::SkillLevelData& data,
                         const std::chrono::steady_clock::time_point now) {
  const std::chrono::steady_clock::time_point expire =
      std::min(area.expires, now + std::chrono::seconds(data.sub_time()) +
                                 constants::kAreaTick);
  for (size_t index = 0; index < field.mob_pool().size(); ++index) {
    const mob::Mob& mob = field.mob_pool().mobs()[index];
    if (mob.dead() || !area.rect.ContainsMob(mob)) {
      continue;
    }
    const uint32_t mob_id = mob.object_id();
    const bool boss = mob.IsBossMob();
    std::ignore =
        field.ResetMobTemporaryStat(mob_id, GetMobBuffStats(mob), now);
    std::array<mob::MobTemporaryStatEntry, 2> stats{};
    size_t count = 0;
    if (data.x() > 0) {
      stats[count++] = {.stat = mob::MobStatFlag::kAddDamSkill2,
                        .value = data.x(),
                        .reason = area.skill_id,
                        .expire = expire};
    }
    if (!boss) {
      stats[count++] = {.stat = mob::MobStatFlag::kStun,
                        .value = kSkillMobStatusActive,
                        .reason = area.skill_id,
                        .expire = expire};
    }
    if (count != 0) {
      std::ignore =
          field.SetMobTemporaryStat(mob_id, std::span(stats).first(count), now);
    }
  }
  const auto cure = [&](user::User& target) {
    if (!target.dead() && target.field() == &field &&
        area.rect.Contains(field::FieldPoint{.x = target.position().x,
                                             .y = target.position().y})) {
      CureMobDiseases(target);
    }
  };
  cure(owner);
  if (owner.party().party_members().party_id == 0) {
    return;
  }
  for (const uint32_t member_id : owner.party().party_members().character_ids) {
    if (member_id == 0 || member_id == owner.character_id()) {
      continue;
    }
    if (user::User* member = field.user_pool().Find(member_id);
        member != nullptr &&
        member->party().party_members().FindSlot(owner.character_id())) {
      cure(*member);
    }
  }
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kZeroJrDivineForce) {
  CastZeroAura(user, kDivineForceAura, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kZeroJrDivineSpeed) {
  CastZeroAura(user, kDivineSpeedAura, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDivineForce, SkillEvent::kFieldTick) {
  TickZeroAura(user, kDivineForceAura, skill);
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDivineSpeed, SkillEvent::kFieldTick) {
  TickZeroAura(user, kDivineSpeedAura, skill);
}

// A copy that rode a migration ends here, a caster's aura reaches the field
LONEMS_SKILL_EVENT(SkillId::kZeroJrDivineForce, SkillEvent::kEnterField) {
  SyncZeroAura(user, kDivineForceAura, skill);
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDivineSpeed, SkillEvent::kEnterField) {
  SyncZeroAura(user, kDivineSpeedAura, skill);
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDivineForce,
                   SkillEvent::kTemporaryStatEnded) {
  EndZeroAuraCopies(user, kDivineForceAura, event.temporary_stat_ended);
}

LONEMS_SKILL_EVENT(SkillId::kZeroJrDivineSpeed,
                   SkillEvent::kTemporaryStatEnded) {
  EndZeroAuraCopies(user, kDivineSpeedAura, event.temporary_stat_ended);
}

// get_doublejump_skill_id 0xC6C848: the client jumps and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kZeroJrBurstJump) {}

// DoActiveSkill 0x154B2B0 runs it as TryRegisterTeleport, the move follows
LONEMS_SKILL_HANDLER(SkillId::kZeroJrBurstLeap) {}

// IndieStatR x for time, which UserSkills::ApplyPartySkill gives the members
LONEMS_SKILL_BUFF(SkillId::kZeroJrRhinneProtection,
                  {CharacterTemporaryStat::kIndieStatR, wz::SkillField::kX})

// Its text: x percent Weapon and Magic ATT for the caster and nearby members
LONEMS_SKILL_HANDLER(SkillId::kZeroJrFocusedTime) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePADR, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMADR, data.x(),
                             skill, level, now),
  };
  std::ignore = ApplyPartyBuff(
      user, skill, level,
      request.affected_member_bits.value_or(kAllPartyMemberBits),
      PartyBuff{.shared = entries, .caster_only = {}}, nullptr, nullptr);
}

LONEMS_ATTACK_HANDLER(SkillId::kZeroJrShadowRain) {
  SetHitMobStat(user, result, mob::MobStatFlag::kFreeze, kSkillMobStatusActive,
                request.skill_id, std::chrono::seconds(skill.time()),
                kSkillPropAlways, true);
}

// CUser::IsSacrosanctity 0x1410410 takes NotDamaged r 100001274
LONEMS_SKILL_HANDLER(SkillId::kZeroJrTimeHolding) {
  const stat::TemporaryStatEntry guard = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kNotDamaged, kNotDamagedActive, skill, level,
      stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&guard, 1));
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  size_t reset = 0;
  for (const wz::SkillEntry& entry : ZeroSkillEntries()) {
    const int32_t skill_id = entry.skill_id();
    if (skill_id == kTimeHolding ||
        skill_id == SkillIdValue(SkillId::kZeroJrDualCombat282) ||
        skill_id == SkillIdValue(SkillId::kZeroJrDualCombat1270) ||
        !user.skills().IsSkillCoolingDown(skill_id, now)) {
      continue;
    }
    user.skills().SetSkillCooltime(skill_id, 0, now);
    ++reset;
  }
  util::LogDebug("[Skill] {} Time Holding reset {} Zero cooltimes",
                 user.character_id(), reset);
}

// ReviveOnce until the KO it takes. No time, so the toggle term holds it
LONEMS_SKILL_HANDLER(SkillId::kZeroJrRewind) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kReviveOnce,
                             kReviveOnceActive, skill, level, now);
  HoldUntilToggledOff(entry, now);
  entry.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

// Its text: a KO uses the buff up instead and restores x percent of max HP
LONEMS_SKILL_EVENT(SkillId::kZeroJrRewind, SkillEvent::kHit) {
  if (!event.hit.lethal || event.hit.prevented ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kReviveOnce) != kRewind) {
    return;
  }
  event.hit.prevented = true;
  user.buffs().ResetTemporaryStat(kRewind);
  const int32_t percent = level > 0 && skill.GetLevelData(level).x() > 0
                              ? skill.GetLevelData(level).x()
                              : user::kReviveFullHpPercent;
  const int64_t target = std::max<int64_t>(
      int64_t{user.stat().basic_stat().mhp} * percent / util::kPercent32, 1);
  const int32_t hp = user.character_data().character_stat().hp;
  if (target > hp) {
    user.stat().IncHp(static_cast<int32_t>(target - hp));
  }
  user.socket().SendPacket(
      net::packets::user::UserEffectLocalSkillSpecial(kRewind));
  if (field::Field* field = user.field()) {
    field->user_pool().Broadcast(
        net::packets::user::UserEffectRemoteSkillSpecial(user.character_id(),
                                                         kRewind),
        &user);
  }
  util::LogInfo("[Skill] {} Rewind took a lethal hit of {}",
                user.character_id(), event.hit.damage);
}

// The area at the caster for time s. Its tick pulses every subTime s
LONEMS_SKILL_HANDLER(SkillId::kZeroJrTimeDistortion) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> oldest =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*oldest, false, field->user_pool());
  }
  const user::FieldPosition& from = user.position();
  const field::AffectedArea* area = pool.CreateSkillArea(
      user.character_id(), skill, level, {.x = from.x, .y = from.y},
      (from.move_action & 1) != 0, std::nullopt, now, field->user_pool());
  if (area == nullptr) {
    return;
  }
  const field::AffectedArea copy = *area;
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kTimeDistortionAreaValue, copy.id);
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kTimeDistortionPulseValue, 1);
  PulseTimeDistortion(*field, user, copy, skill.GetLevelData(level), now);
}

LONEMS_AFFECTED_AREA_TICK(SkillId::kZeroJrTimeDistortion) {
  user::User* owner = field.user_pool().Find(area.owner_id);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (owner == nullptr || owner->dead() || skill == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill->GetLevelData(area.level);
  if (data.sub_time() <= 0) {
    return;
  }
  const bool same_area =
      owner->skills().skill_values().Get(kTimeDistortion,
                                         kTimeDistortionAreaValue) == area.id;
  const int64_t pulses = same_area
                             ? owner->skills().skill_values().Get(
                                   kTimeDistortion, kTimeDistortionPulseValue)
                             : 0;
  const std::chrono::steady_clock::duration due =
      std::chrono::seconds(int64_t{data.sub_time()} * pulses);
  if (now - area.created < due) {
    return;
  }
  std::ignore = owner->skills().SetSkillValue(
      kTimeDistortion, kTimeDistortionAreaValue, area.id);
  std::ignore = owner->skills().SetSkillValue(
      kTimeDistortion, kTimeDistortionPulseValue, pulses + 1);
  PulseTimeDistortion(field, *owner, area, data, now);
}

// Detect or Strength by the attacking form, then the attack cooltime cut
LONEMS_SKILL_EVENT(SkillId::kZeroJrDoubletime, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const int32_t attack_skill_id = event.attack_resolved.skill_id;
  if (level <= 0 || result == nullptr || user.dead() ||
      !combat::IsZeroSkill(attack_skill_id) ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  AddDoubletimeStack(user, attack_skill_id);
  CutZeroAttackCooltimes(user, skill.GetLevelData(level));
}

}  // namespace lonems::game::skill
