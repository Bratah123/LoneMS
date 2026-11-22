#include "game/skill/resistance/mechanic/mechanic.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/character/character_data.h"
#include "game/combat/combat.h"
#include "game/constants/job/mechanic_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kMechModeHumanoid = SkillIdValue(kHumanoidMechMode);
constexpr int32_t kMechModeTank = SkillIdValue(kTankMechMode);
constexpr int32_t kHiddenPeaceSkill =
    SkillIdValue(SkillId::kCitizenHiddenPeace);

// CheckConsumeForActiveSkill 0x14C1210 needs Mechanic n > 0 for the w cost
constexpr int32_t kTankMechanicValue = 1;
// SetMechanicHUE 0x579BC0 reads n >> 4 as the hue and n & 0xF as on
constexpr int32_t kMechanicHueShift = 4;
constexpr int32_t kMechanicHueOn = 1;
// The SkillValues slot that keeps Hidden Peace off after a CP 230
constexpr size_t kHiddenPeaceCancelledValue = 0;
constexpr int64_t kHiddenPeaceCancelled = 1;
// The most entries one mode cast sets
constexpr size_t kMechanicModeStats = 9;

constexpr auto kMechOnlySkills = std::to_array<SkillId>({
    SkillId::kMechanicMe07Drillhands,
    SkillId::kMechanicGatlingGun,
    SkillId::kMechanicRocketBooster,
    SkillId::kMechanic2HeavyGatlingGun,
    SkillId::kMechanic2RoboLauncherRm7,
    SkillId::kMechanic3RockNShock,
    SkillId::kMechanic3HeavySalvo,
    SkillId::kMechanic3ApSalvo,
    SkillId::kMechanic3SupportUnitHEx,
    SkillId::kMechanic3PunchLauncher,
    SkillId::kMechanic4EnhancedSupportUnit,
    SkillId::kMechanic4GiantRobotSg88,
    SkillId::kMechanic4BotsNTots,
    SkillId::kMechanic4HeavySalvoPlus,
    SkillId::kMechanic4ApSalvoPlus1016,
    SkillId::kMechanic4ApSalvoPlus1019,
    SkillId::kMechanic4DistortionBomb,
});

// StringPool 7631 refuses these outside the Tank mode
constexpr auto kTankOnlySkills = std::to_array<SkillId>({
    SkillId::kMechanic3ApSalvo,
    SkillId::kMechanic4ApSalvoPlus1016,
    SkillId::kMechanic4ApSalvoPlus1019,
});

// Effect.wz CharacterEff forceAtom/19 and /20 atom 1
constexpr int32_t kHomingBeaconInc = 1;
// Effect.wz forceAtom/19/info: the first and second impact ranges
constexpr int32_t kHomingBeaconImpactMin = 3;
constexpr int32_t kHomingBeaconImpactMax = 5;
// Effect.wz forceAtom/20/info: both impacts are 10
constexpr int32_t kAdvancedHomingBeaconImpact = 10;
// FORCE_ATOM_INFO nAngle, nStartDelay and ptStart, which no trace saw set
constexpr int32_t kUnknownHomingBeaconAngle = 0;
constexpr int32_t kUnknownHomingBeaconStartDelay = 0;
constexpr int32_t kUnknownHomingBeaconStartX = 0;
constexpr int32_t kUnknownHomingBeaconStartY = 0;
// CForceAtom+228, read only by the type 17 atom
constexpr int32_t kHomingBeaconMaxHitCount = 0;

[[nodiscard]] bool IsMechanicUser(const user::User& user) {
  return job::IsJobBranch(JobOf(user), job::Job::kMechanic);
}

[[nodiscard]] stat::TemporaryStatEntry MakeMechModeStat(
    const CharacterTemporaryStat temporary_stat, const int32_t value,
    const int32_t reason, const wz::SkillEntry& skill, const int32_t level,
    const stat::TemporaryStatClock::time_point now) {
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(temporary_stat, value, skill, level, now);
  entry.reason = reason;
  HoldUntilToggledOff(entry, now);
  return entry;
}

[[nodiscard]] std::optional<int32_t> GetMechanicHue(const user::User& user) {
  const character::CharacterData& character = user.character_data();
  if (!std::ranges::contains(character.quest_complete(),
                             constants::kMechanicHueQuest,
                             &character::QuestComplete::quest_id)) {
    return std::nullopt;
  }
  const std::optional<int32_t> hue = util::ParseInt32(character.GetQuestEx(
      constants::kMechanicHueQuest, constants::kMechanicHueKey));
  if (!hue || *hue < constants::kMechanicHueMin ||
      *hue > constants::kMechanicHueMax) {
    return std::nullopt;
  }
  return hue;
}

void ApplyHiddenPeace(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  if (level <= 0 || user.dead() || user.field() == nullptr ||
      !IsMechanicUser(user) ||
      user.skills().skill_values().Get(kHiddenPeaceSkill,
                                       kHiddenPeaceCancelledValue) != 0 ||
      user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kHiddenPieceOn)) {
    return;
  }
  const std::optional<int32_t> hue = GetMechanicHue(user);
  if (!hue) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeMechModeStat(CharacterTemporaryStat::kHiddenPieceOn,
                       (*hue << kMechanicHueShift) | kMechanicHueOn,
                       kHiddenPeaceSkill, skill, level, now),
      MakeMechModeStat(CharacterTemporaryStat::kIndieDamR, data.indie_dam_r(),
                       kHiddenPeaceSkill, skill, level, now),
      MakeMechModeStat(CharacterTemporaryStat::kIndieMHPR, data.indie_mhp_r(),
                       kHiddenPeaceSkill, skill, level, now),
      MakeMechModeStat(CharacterTemporaryStat::kIndieMMPR, data.indie_mmp_r(),
                       kHiddenPeaceSkill, skill, level, now)};
  user.buffs().SetTemporaryStat(entries);
}

[[nodiscard]] bool IsHomingBeaconTarget(const user::User& user,
                                        const wz::SkillLevelData& rect,
                                        const mob::Mob& mob) {
  const int64_t reach =
      int64_t{std::max(std::abs(rect.lt_x()), std::abs(rect.rb_x()))} +
      constants::kHomingBeaconTargetSlack;
  const int64_t dx = int64_t{mob.x()} - user.position().x;
  const int64_t dy = int64_t{mob.y()} - user.position().y;
  return !mob.dead() && std::abs(dx) <= reach &&
         dy >= int64_t{rect.lt_y()} - constants::kHomingBeaconTargetSlack &&
         dy <= int64_t{rect.rb_y()} + constants::kHomingBeaconTargetSlack;
}

[[nodiscard]] bool IsFullSpreadOn(const user::User& user) {
  return user.buffs().temporary_stats().GetValue(
             CharacterTemporaryStat::kBombTime) != 0;
}

// DoActiveSkill_ForceAtomCreate 0x15468D0 caps at the count plus 35120017's
[[nodiscard]] size_t GetHomingBeaconTargetCap(const user::User& user,
                                              const wz::SkillLevelData& data) {
  const int32_t count =
      std::max(data.mob_count(), 1) +
      LearnedValue(user, SkillId::kMechanic4HomingBeaconResearch,
                   &wz::SkillLevelData::mob_count);
  return std::min(static_cast<size_t>(count),
                  constants::kMaxHomingBeaconTargets);
}

[[nodiscard]] combat::ForceAtomInfo MakeHomingBeaconAtom(util::Rng& rng,
                                                         const bool advanced) {
  const int32_t first =
      advanced ? kAdvancedHomingBeaconImpact
               : rng.NextInt(kHomingBeaconImpactMin, kHomingBeaconImpactMax);
  const int32_t second =
      advanced ? kAdvancedHomingBeaconImpact
               : rng.NextInt(kHomingBeaconImpactMin, kHomingBeaconImpactMax);
  return combat::ForceAtomInfo{.key = 0,
                               .inc = kHomingBeaconInc,
                               .first_impact = first,
                               .second_impact = second,
                               .angle = kUnknownHomingBeaconAngle,
                               .start_delay = kUnknownHomingBeaconStartDelay,
                               .start_x = kUnknownHomingBeaconStartX,
                               .start_y = kUnknownHomingBeaconStartY,
                               .create_time = 0,
                               .max_hit_count = kHomingBeaconMaxHitCount};
}

[[nodiscard]] bool IsMechanicDashJob(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kMechanic);
}

}  // namespace

int32_t GetMechanicMode(const user::User& user) {
  const stat::TemporaryStatEntry* entry =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kMechanic);
  return entry != nullptr && entry->value > 0 ? entry->reason : 0;
}

bool IsTankMechMode(const user::User& user) {
  return GetMechanicMode(user) == kMechModeTank && IsRidingMechanic(user);
}

bool IsRidingMechanic(const user::User& user) {
  return stat::IsMechanicVehicle(user.buffs().temporary_stats());
}

bool IsMechanicMetalarmorSkill(const int32_t skill_id) {
  return skill_id == kMechModeHumanoid || skill_id == kMechModeTank;
}

bool IsMechanicRocketSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kMechanic2HomingBeacon) ||
         skill_id == SkillIdValue(SkillId::kMechanic3AdvancedHomingBeacon);
}

bool IsMechOnlySkill(const int32_t skill_id) {
  return std::ranges::contains(kMechOnlySkills, static_cast<SkillId>(skill_id));
}

bool IsTankOnlySkill(const int32_t skill_id) {
  return std::ranges::contains(kTankOnlySkills, static_cast<SkillId>(skill_id));
}

int32_t GetSkillForMechanic(const int32_t mode, const int32_t skill_id) {
  if (mode != kMechModeTank) {
    return skill_id;
  }
  if (skill_id == SkillIdValue(SkillId::kMechanic3HeavySalvo)) {
    return SkillIdValue(SkillId::kMechanic3ApSalvo);
  }
  if (skill_id == SkillIdValue(SkillId::kMechanic4HeavySalvoPlus)) {
    return SkillIdValue(SkillId::kMechanic4ApSalvoPlus1016);
  }
  return skill_id;
}

std::optional<std::string_view> CheckMechanicModeCast(const user::User& user) {
  if (!IsMechanicUser(user)) {
    return std::string_view("not a Mechanic");
  }
  if (GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) !=
      item::WeaponType::kGun) {
    return std::string_view("no gun worn");
  }
  const stat::TemporaryStats& temporary = user.buffs().temporary_stats();
  if (temporary.GetValue(CharacterTemporaryStat::kMorph) != 0) {
    return std::string_view("morphed");
  }
  if (temporary.GetValue(CharacterTemporaryStat::kRideVehicle) != 0 &&
      !IsRidingMechanic(user)) {
    return std::string_view("riding another vehicle");
  }
  return std::nullopt;
}

void SetMechanicMode(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const int32_t mode = skill.skill_id();
  const wz::SkillLevelData extreme =
      GetLearnedData(user, SkillId::kMechanic4ExtremeMech);
  const wz::SkillLevelData source =
      extreme.valid() ? extreme : skill.GetLevelData(level);
  const wz::SkillLevelData humanoid =
      GetLearnedData(user, SkillId::kMechanicHumanoidMech);
  std::array<stat::TemporaryStatEntry, kMechanicModeStats> entries{};
  size_t count = 0;
  const auto add = [&](const CharacterTemporaryStat temporary_stat,
                       const int32_t value, const int32_t reason) {
    if (value != 0) {
      entries[count++] =
          MakeMechModeStat(temporary_stat, value, reason, skill, level, now);
    }
  };
  add(CharacterTemporaryStat::kMechanic,
      mode == kMechModeTank ? kTankMechanicValue : level, mode);
  add(CharacterTemporaryStat::kEMHP, source.emhp(), mode);
  add(CharacterTemporaryStat::kEMMP, source.emmp(), mode);
  add(CharacterTemporaryStat::kEPAD, source.epad(), mode);
  add(CharacterTemporaryStat::kEPDD, source.epdd(), mode);
  add(CharacterTemporaryStat::kEMDD, source.emdd(), mode);
  add(CharacterTemporaryStat::kIndieSpeed, humanoid.indie_speed(),
      kMechModeHumanoid);
  add(CharacterTemporaryStat::kIndieMHPR,
      extreme.valid() ? extreme.indie_mhp_r() : 0, kMechModeHumanoid);
  entries[count++] = stat::MakeTwoStateTemporaryStat(
      CharacterTemporaryStat::kRideVehicle, stat::kMechanicVehicle, mode,
      kRideVehicleNoExpire, now);
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
}

void DismountMechanic(user::User& user) {
  std::ignore = ToggleOffBuff(user, kMechModeTank);
  std::ignore = ToggleOffBuff(user, kMechModeHumanoid);
}

std::optional<std::string_view> CheckHomingBeaconCast(
    const user::User& user, const wz::SkillEntry& skill, const int32_t level,
    const SkillUseRequest& request) {
  const field::Field* field = user.field();
  const std::span<const uint32_t> targets = request.target_mobs.list();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || targets.empty() ||
      targets.size() > GetHomingBeaconTargetCap(user, data)) {
    return std::string_view("a Homing Beacon mob list out of range");
  }
  const wz::SkillLevelData full_spread =
      GetLearnedData(user, SkillId::kMechanic4FullSpread);
  const wz::SkillLevelData rect =
      IsFullSpreadOn(user) && full_spread.valid() ? full_spread : data;
  for (size_t index = 0; index < targets.size(); ++index) {
    const mob::Mob* mob = field->mob_pool().Find(targets[index]);
    if (mob == nullptr || !IsHomingBeaconTarget(user, rect, *mob) ||
        std::ranges::contains(targets.first(index), targets[index])) {
      return std::string_view("a Homing Beacon target not in its rect");
    }
  }
  return std::nullopt;
}

void LaunchHomingBeacon(user::User& user, const wz::SkillEntry& skill,
                        const SkillUseRequest& request) {
  const field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  const std::span<const uint32_t> mobs = request.target_mobs.list();
  if (rng == nullptr || mobs.empty()) {
    return;
  }
  const bool advanced =
      skill.skill_id() == SkillIdValue(SkillId::kMechanic3AdvancedHomingBeacon);
  const size_t per_target =
      IsFullSpreadOn(user)
          ? static_cast<size_t>(
                std::max(LearnedX(user, SkillId::kMechanic4FullSpread), 1))
          : 1;
  std::array<uint32_t, constants::kMaxHomingBeaconAtoms> targets{};
  std::array<combat::ForceAtomInfo, constants::kMaxHomingBeaconAtoms> atoms{};
  size_t count = 0;
  for (const uint32_t mob : mobs) {
    for (size_t copy = 0; copy < per_target && count < atoms.size(); ++copy) {
      targets[count] = mob;
      atoms[count] = MakeHomingBeaconAtom(*rng, advanced);
      ++count;
    }
  }
  user.force_atom().IssueForceAtomAttacks(
      skill.skill_id(),
      advanced ? combat::ForceAtomType::kAdvancedHomingBeacon
               : combat::ForceAtomType::kHomingBeacon,
      std::span(targets).first(count), std::span(atoms).first(count),
      std::chrono::steady_clock::now());
}

// The mech-only, Tank-only and salvo rules of CUserLocal::DoActiveSkill
LONEMS_JOB_SKILL_GATE(JobScope::Branch(job::Job::kMechanic)) {
  const bool riding = IsRidingMechanic(user);
  if (skill_id == SkillIdValue(SkillId::kMechanic4GiantRobotSg88) &&
      user.summoned().FindSummoned(skill_id) != nullptr) {
    return std::nullopt;
  }
  if (IsMechOnlySkill(skill_id) && !riding) {
    return "a mech skill while not riding the mech";
  }
  const int32_t mode = GetMechanicMode(user);
  const bool tank = riding && mode == kMechModeTank;
  if (IsTankOnlySkill(skill_id) && !tank) {
    return "a Tank skill outside the Tank mode";
  }
  if (tank && GetSkillForMechanic(mode, skill_id) != skill_id) {
    return "a Humanoid salvo in the Tank mode";
  }
  return std::nullopt;
}

LONEMS_JOB_EVENT(JobScope::Predicate(&IsMechanicDashJob),
                 JobEvent::kJobChanged) {
  const int32_t dash = SkillIdValue(SkillId::kCitizenMechanicDash);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(dash);
  if (entry != nullptr && !user.skills().GetLearnedSkill(dash).learned()) {
    std::ignore =
        user.skills().TeachSkill(dash, entry->max_level(), std::nullopt);
  }
}

// A Magnum given before the server wore it, which the client never can
LONEMS_JOB_EVENT(JobScope::Branch(job::Job::kMechanic), JobEvent::kEnterField) {
  const std::optional<int32_t> magnum =
      inventory::FindBaggedUnchangeableShield(user.character_data());
  if (magnum && !user.inventory().WearEquip(*magnum)) {
    util::LogWarn("[Mechanic] {} could not wear {}", user.character_id(),
                  *magnum);
  }
}

// A Tank dismount leaves the IndieSpeed the Humanoid reason carries
LONEMS_SKILL_EVENT(kTankMechMode, SkillEvent::kTemporaryStatEnded) {
  if (!IsRidingMechanic(user)) {
    std::ignore = ToggleOffBuff(user, kMechModeHumanoid);
  }
}

LONEMS_SKILL_EVENT(SkillId::kCitizenHiddenPeace, SkillEvent::kEnterField) {
  ApplyHiddenPeace(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kCitizenHiddenPeace, SkillEvent::kFieldTick) {
  ApplyHiddenPeace(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kCitizenHiddenPeace,
                   SkillEvent::kTemporaryStatEnded) {
  if (event.temporary_stat_ended.reason == TemporaryStatEndReason::kCancelled) {
    std::ignore = user.skills().SetSkillValue(
        kHiddenPeaceSkill, kHiddenPeaceCancelledValue, kHiddenPeaceCancelled);
  }
}

LONEMS_MIGRATED_SKILL_VALUES(SkillId::kCitizenHiddenPeace);

}  // namespace lonems::game::skill
