#ifndef LONEMS_GAME_MOB_MOB_SKILL_H_
#define LONEMS_GAME_MOB_MOB_SKILL_H_

#include <array>
#include <bitset>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/mob/mob_stat_flag.h"
#include "game/mob/mob_stat_layout.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/function_ref.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

class Mob;
class MobBehaviorContext;

using MobStatClock = std::chrono::steady_clock;

// KMST MOBSKILL_*, the MobSkill.img ids
enum class MobSkillId : int32_t {
  kPowerUp = 100,
  kMagicUp = 101,
  kPGuardUp = 102,
  kMGuardUp = 103,
  kHaste = 104,
  kMobConsume = 105,
  kPowerUpM = 110,
  kMagicUpM = 111,
  kPGuardUpM = 112,
  kMGuardUpM = 113,
  kHealM = 114,
  kHasteM = 115,
  kSeal = 120,
  kDarkness = 121,
  kWeakness = 122,
  kStun = 123,
  kCurse = 124,
  kPoison = 125,
  kSlow = 126,
  kDispel = 127,
  kAttract = 128,
  kBanMap = 129,
  kAreaFire = 130,
  kAreaPoison = 131,
  kReverseInput = 132,
  kUndead = 133,
  kStopPortion = 134,
  kStopMotion = 135,
  kFear = 136,
  kFrozen = 137,
  kDispelItemOption = 138,
  kPhysicalImmune = 140,
  kMagicImmune = 141,
  kHardSkin = 142,
  kPCounter = 143,
  kMCounter = 144,
  kPMCounter = 145,
  kInvincible = 146,
  kPAD = 150,
  kMAD = 151,
  kPDR = 152,
  kMDR = 153,
  kACC = 154,
  kEVA = 155,
  kSpeed = 156,
  kSealSkill = 157,
  kBalrogCounter = 158,
  kUserSkillCall = 160,
  kRestraint = 162,
  kTeleport = 170,
  kUserBomb = 171,
  kUserMorph = 172,
  kDarkTornado = 173,
  kLapidification = 174,
  kDeathMark = 175,
  kDamage = 176,
  kVenomSnake = 177,
  kSlowAttack = 178,
  kPainMark = 179,
  kVampDeath = 180,
  kMagnet = 181,
  kGiveMeHeal = 182,
  kFireBomb = 183,
  kReturnTeleport = 184,
  kAreaForce = 186,
  kNearBuff = 187,
  kDazzle = 188,
  kCapDebuffRed = 189,
  kCapDebuffBlue = 190,
  kAreaTimeZone = 191,
  kSummon = 200,
  kSummon2 = 201,
  kSpaceTimeCollapse = 203,
  kCastingBar = 214,
  kCureFireBomb = 205,
  kDebuffArea = 211,
  kFixDamRBuff = 216,
  kBounceAttack = 217,
  kLaser = 223,
  kDelayedAreaLaunch = 226,
  kPullArea = 227,
  kLaserControl = 228,
  kUnknownMobSkill229 = 229,
  kSequencedAreaStrike = 230,
};

inline constexpr int32_t kBounceAttackSlipperLevelLow = 3;
inline constexpr int32_t kBounceAttackSlipperLevelHigh = 4;

[[nodiscard]] constexpr int32_t MobSkillIdValue(const MobSkillId skill) {
  return std::to_underlying(skill);
}

// CMob::ShowAffectedSkill 0xAD1AC0 reads a mob skill reason as skill, level
[[nodiscard]] constexpr int32_t MobSkillReason(const int32_t skill,
                                               const int32_t level) {
  return skill | (level << 16);
}

[[nodiscard]] constexpr int32_t MobSkillReasonLevel(const int32_t reason) {
  return reason >> 16;
}

[[nodiscard]] constexpr int32_t MobSkillReasonSkill(const int32_t reason) {
  return reason & 0xFFFF;
}

// How the server applies a mob skill. Unbuilt families are never commanded
enum class MobSkillFamily : uint8_t {
  kMobStat,
  kMobStatArea,
  kHeal,
  kCounter,
  kUserDisease,
  kDispel,
  kBanMap,
  kSummon,
  kTeleport,
  kAreaPoison,
  kMobConsume,
  kScreenDamage,
  kAreaForce,
  kScriptedOnly,
  kAreaTimeZone,
  kReturnTeleport,
  kCureFireBomb,
  kUserSkillCall,
  kLaser,
  kEncounterEffect,
  kUnsupported,
};

[[nodiscard]] MobSkillFamily GetMobSkillFamily(int32_t skill);
[[nodiscard]] std::string_view MobSkillFamilyName(MobSkillFamily family);
// The families that buff mobs, which MagicCrash stops
[[nodiscard]] constexpr bool IsMobBuffSkillFamily(const MobSkillFamily family) {
  return family == MobSkillFamily::kMobStat ||
         family == MobSkillFamily::kMobStatArea ||
         family == MobSkillFamily::kCounter;
}
// The MobStat a self or area buff sets, nullopt for any other skill
[[nodiscard]] std::optional<MobStatFlag> GetMobSkillStat(int32_t skill);
// A supported family whose level the server can apply
[[nodiscard]] bool IsMobSkillLevelUsable(int32_t skill,
                                         const wz::MobSkillLevelData& data);
[[nodiscard]] bool IsMobCallSkillApplicable(int32_t skill, int32_t level);
[[nodiscard]] bool IsFieldScriptMobSkillLevel(
    const wz::MobSkillLevelData& data);
// The level data of a Mob.wz skill entry the server may command, else null
[[nodiscard]] const wz::MobSkillLevelData* GetCommandableLevel(
    const wz::MobSkillInfo& entry, bool scripted = false);
[[nodiscard]] bool IsMobAreaForceLevelUsable(const wz::MobSkillLevelData& data);
[[nodiscard]] bool IsMobAreaForceAtTargetUser(
    const wz::MobSkillLevelData& data);
[[nodiscard]] std::optional<int32_t> GetFireBombCureStacks(int32_t skill,
                                                           int32_t level);
[[nodiscard]] uint32_t MakeMobAreaForce(const wz::MobSkillLevelData& data,
                                        int32_t target_x);

// The CTS a user disease skill sets, nullopt for one the server cannot apply
[[nodiscard]] std::optional<stat::CharacterTemporaryStat> GetMobDiseaseStat(
    int32_t skill);
// The level data of a disease the server applies, else null
[[nodiscard]] const wz::MobSkillLevelData* GetUsableDiseaseLevel(int32_t skill,
                                                                 int32_t level);
inline constexpr size_t kSlowLimitMoveSkillExtra = 0;
// The entry a disease puts on a user, given what the user holds now
[[nodiscard]] std::optional<stat::TemporaryStatEntry> MakeDiseaseStat(
    int32_t skill, int32_t level, const wz::MobSkillLevelData& data,
    const stat::TemporaryStats& current, MobStatClock::time_point now);
[[nodiscard]] bool IsCasterBoundDisease(int32_t skill);
[[nodiscard]] bool IsCapDebuffDisease(int32_t skill);
// A level only an encounter's ApplyUserDisease applies. Static init only
void RegisterEncounterDisease(MobSkillId skill, int32_t level);
[[nodiscard]] bool IsEncounterDisease(int32_t skill, int32_t level);
inline constexpr size_t kVampDeathStatCount = 2;
using VampDeathStats =
    std::array<stat::TemporaryStatEntry, kVampDeathStatCount>;
[[nodiscard]] VampDeathStats MakeVampDeathStats(
    int32_t level, const wz::MobSkillLevelData& data,
    MobStatClock::time_point now);
inline constexpr size_t kMagnetStatCount = 2;
using MagnetStats = std::array<stat::TemporaryStatEntry, kMagnetStatCount>;
[[nodiscard]] MagnetStats MakeMagnetStats(int32_t level,
                                          const wz::MobSkillLevelData& data,
                                          int32_t caster_x,
                                          MobStatClock::time_point now);
[[nodiscard]] int32_t PackReturnTeleportPoint(int16_t x, int16_t y);
[[nodiscard]] stat::TemporaryStatEntry MakeReturnTeleportStat(
    int32_t level, const wz::MobSkillLevelData& data, int16_t x, int16_t y,
    MobStatClock::time_point now);
[[nodiscard]] int32_t GetMobSummonExceptRange(
    const wz::MobSkillLevelData& data);
// A mob skill reason of this skill (CMob::ShowAffectedSkill 0xAD1AC0)
[[nodiscard]] bool IsMobSkillReason(int32_t reason, MobSkillId skill);
// An entry a mob disease skill set on a user
[[nodiscard]] bool IsMobDiseaseEntry(const stat::TemporaryStatEntry& entry);
// Whether a disease still holds the client back, its LP 45 surely arrived
[[nodiscard]] bool IsMobDiseaseActive(const stat::TemporaryStats& temporary,
                                      stat::CharacterTemporaryStat stat,
                                      MobStatClock::time_point now);
[[nodiscard]] bool HoldsMobSkillDisease(const stat::TemporaryStats& temporary,
                                        stat::CharacterTemporaryStat stat,
                                        MobSkillId skill,
                                        MobStatClock::time_point now);
[[nodiscard]] bool IsMobSkillMorphed(const stat::TemporaryStats& temporary,
                                     MobStatClock::time_point now);
// CUser::IsRestrainedByMobSkill 0x14875C0: a Stun whose reason is skill 162
[[nodiscard]] bool IsRestrainedByMobSkill(
    const stat::TemporaryStats& temporary);
[[nodiscard]] bool IsInMobDarkTornado(const stat::TemporaryStats& temporary,
                                      MobStatClock::time_point now);
// Whether a level data's prop lands, kDefaultMobSkillProp when it has none
[[nodiscard]] bool RollMobSkillProp(const wz::MobSkillLevelData& data,
                                    util::Rng* rng);

struct MobPoisonOption {
  bool present = false;
  bool kill = false;
  bool fix_rate = false;
  int32_t damage_value = 0;
};

[[nodiscard]] MobPoisonOption GetMobPoisonOption(
    const wz::MobSkillLevelData& data);
[[nodiscard]] int32_t GetMobPoisonTickCap(int32_t poison_value,
                                          const MobPoisonOption& option,
                                          int32_t hp, int32_t max_hp);
void LogMobPoisonOptions();

// One Mob.wz info/skill entry. LP 766 and the CP 641 target word carry u8s
struct MobSkillSlot {
  uint8_t index = 0;
  uint8_t skill = 0;
  uint8_t level = 0;

  friend bool operator==(const MobSkillSlot&, const MobSkillSlot&) = default;
};

// The slot of Mob.wz entry index, nullopt when it cannot be commanded
[[nodiscard]] std::optional<MobSkillSlot> MakeMobSkillSlot(
    const wz::MobTemplate& mob_template, size_t index, bool scripted = false);

inline constexpr uint8_t kMobCallSkillSlotIndex = 0xFF;

[[nodiscard]] MobSkillSlot MakeMobCallSkillSlot(int32_t skill, int32_t level);

// A skill the server told the controller to cast
struct MobSkillCommand {
  MobSkillSlot slot;
  MobStatClock::time_point issued;
  // Commanded past the WZ gates by a behavior
  bool forced = false;
  uint32_t target_character = 0;
  int32_t consume_template = 0;
  // The ctrl SN of the first LP 766 that carried it, nullopt until then
  std::optional<uint16_t> sent_ctrl_sn = std::nullopt;
  bool scripted = false;
  bool sent_by_casting_bar = false;

  [[nodiscard]] bool sent() const { return sent_ctrl_sn.has_value(); }
};

// A commanded cast the controller reported in CP 641
struct MobSkillCast {
  MobSkillSlot slot;
  bool left = false;
  int16_t x = 0;
  int16_t y = 0;
  uint32_t target_character = 0;
  int32_t consume_template = 0;
};

// The CP 641 fields CMob::TryDoingSkill 0xABB960 sets for a cast
struct MobSkillCastReport {
  uint16_t ctrl_sn = 0;
  uint8_t action = 0;
  uint32_t target_info = 0;
};

enum class MobSkillCastRefusal : uint8_t {
  kNoCommand,
  kNotSent,
  kStaleCtrlSn,
  kNoSlot,
  kWrongAction,
  kWrongSkill,
  kWrongLevel,
  kDead,
  kDisabled,
};
[[nodiscard]] std::string_view MobSkillCastRefusalName(
    MobSkillCastRefusal refusal);

// CMob::OnMove 0xAE8840 plays a skill for move actions 30-46
[[nodiscard]] bool IsMobSkillMoveAction(uint8_t action);
// CMob::TryDoingSkill 0xABB960: the move action of a Mob.wz entry action
[[nodiscard]] uint8_t GetMobSkillMoveAction(const wz::MobSkillInfo& entry);
[[nodiscard]] int32_t GetMobSkillEntryAction(const wz::MobSkillInfo& entry);

// A rect in field coordinates, both edges included
struct MobRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;

  [[nodiscard]] bool Contains(const int32_t x, const int32_t y) const {
    return x >= left && x <= right && y >= top && y <= bottom;
  }
};

// A rect relative to a mob at (x, y), mirrored in x when it faces right
[[nodiscard]] MobRect MakeMobRect(const MobRect& relative, int32_t x, int32_t y,
                                  bool left);
// The level data lt / rb around the caster, as the attack reach mirrors it
[[nodiscard]] MobRect MakeMobSkillRect(const wz::MobSkillLevelData& data,
                                       int32_t x, int32_t y, bool left);
[[nodiscard]] MobRect MobSkillTargetRect(int32_t skill,
                                         const wz::MobSkillLevelData& data);

enum class MobSkillPickReason : uint8_t {
  kNextAttack,
  kAfterDead,
};

using MobSkillSlotMask = std::bitset<constants::kMaxMobSkillSlots>;

struct MobSkillPickContext {
  MobStatClock::time_point now;
  MobSkillPickReason reason = MobSkillPickReason::kNextAttack;
  // A behavior narrows the slots the WZ picker may choose
  MobSkillSlotMask allowed = MobSkillSlotMask().set();
  // The non-boss command chance roll is skipped
  bool skip_command_chance = false;
  bool field_has_teleport_points = false;
  size_t field_teleport_point_count = 0;
  bool field_runs_encounter = false;
  bool scripted = false;
};

inline constexpr uint8_t kFullMobSkillHpWindow = 100;

struct MobSkillHpWindow {
  uint8_t above_percent = 0;
  uint8_t at_most_percent = kFullMobSkillHpWindow;

  [[nodiscard]] bool unbounded() const {
    return above_percent == 0 && at_most_percent == kFullMobSkillHpWindow;
  }
  [[nodiscard]] bool valid() const {
    return above_percent < at_most_percent &&
           at_most_percent <= kFullMobSkillHpWindow;
  }
  [[nodiscard]] bool Holds(int64_t hp, int64_t max_hp) const;
};

// One mob's skill bookkeeping, which ends with the mob
class MobSkillState {
 public:
  [[nodiscard]] const std::optional<MobSkillCommand>& pending() const {
    return pending_;
  }
  // A pending command younger than the command timeout
  [[nodiscard]] bool HasLivePending(MobStatClock::time_point now) const;
  // When the pending command expires, max() with none
  [[nodiscard]] MobStatClock::time_point pending_deadline() const;
  void SetPending(const MobSkillCommand& command) { pending_ = command; }
  void ClearPending() { pending_.reset(); }
  void KeepCastingBarPendingOnly();
  // Only the first LP 766 that carries the pending command marks it
  void MarkSent(uint16_t ctrl_sn);
  // Drops a pending command past the timeout. True when one was dropped
  bool ExpirePending(MobStatClock::time_point now);

  [[nodiscard]] MobStatClock::time_point next_use(const size_t slot) const {
    return next_use_[slot];
  }
  [[nodiscard]] uint16_t uses(const size_t slot) const { return uses_[slot]; }
  [[nodiscard]] MobStatClock::time_point after_delay_until() const {
    return after_delay_until_;
  }
  [[nodiscard]] MobStatClock::time_point forbid_until() const {
    return forbid_until_;
  }
  [[nodiscard]] bool used_once(const size_t slot) const {
    return used_once_.test(slot);
  }
  void DelaySlot(size_t slot, MobStatClock::time_point until);
  [[nodiscard]] const MobSkillHpWindow& hp_window(const size_t slot) const {
    return hp_windows_[slot];
  }
  void SetHpWindow(size_t slot, MobSkillHpWindow window);
  [[nodiscard]] bool threshold_passed(const size_t index) const {
    return thresholds_passed_.test(index);
  }
  void set_threshold_passed(const size_t index) {
    thresholds_passed_.set(index);
  }
  [[nodiscard]] int32_t summon_limit(const size_t slot) const {
    return summon_limits_[slot];
  }
  void SetSummonLimit(const size_t slot, const int32_t limit) {
    summon_limits_[slot] = limit;
  }
  [[nodiscard]] std::chrono::milliseconds skill_gap() const {
    return skill_gap_;
  }
  void SetSkillGap(const std::chrono::milliseconds gap) { skill_gap_ = gap; }
  [[nodiscard]] MobStatClock::time_point next_command_at() const {
    return next_command_at_;
  }

  // The stamp of an accepted cast: cooldown, forbid, after delay, use count
  void OnCast(const MobSkillSlot& slot, const wz::MobSkillInfo& entry,
              const wz::MobSkillLevelData& data, MobStatClock::time_point now);
  void StartSpawnCooldowns(std::span<const wz::MobSkillInfo> skills,
                           MobStatClock::time_point spawned);

 private:
  std::array<MobStatClock::time_point, constants::kMaxMobSkillSlots>
      next_use_{};
  std::array<uint16_t, constants::kMaxMobSkillSlots> uses_{};
  std::optional<MobSkillCommand> pending_;
  MobStatClock::time_point after_delay_until_;
  MobStatClock::time_point forbid_until_;
  std::array<MobSkillHpWindow, constants::kMaxMobSkillSlots> hp_windows_{};
  MobSkillSlotMask used_once_;
  std::bitset<constants::kMaxMobHpThresholds> thresholds_passed_;
  std::array<int32_t, constants::kMaxMobSkillSlots> summon_limits_{};
  std::chrono::milliseconds skill_gap_{};
  MobStatClock::time_point next_command_at_;
};

// The WZ default every mob without a behavior runs on a next-attack request
[[nodiscard]] std::optional<MobSkillCommand> WzPickNextSkill(
    const Mob& mob, MobBehaviorContext& context,
    const MobSkillPickContext& pick);

// Whether CP 641 reported the pending command, from a mob able to cast
[[nodiscard]] std::expected<MobSkillCast, MobSkillCastRefusal>
AcceptMobSkillCast(const Mob& mob, const MobSkillCastReport& report);
[[nodiscard]] bool IsMobSkillCastDisabled(const Mob& mob);

// What the Field found in a cast's rect
struct MobSkillTargetMob {
  uint32_t mob_id = 0;
  bool caster = false;
};

struct MobSkillTargetUser {
  uint32_t character_id = 0;
  // Squared, from the caster
  int64_t distance = 0;
};

struct MobSkillTargets {
  std::array<MobSkillTargetMob, constants::kMaxMobSkillMobTargets> mobs{};
  size_t mob_count = 0;
  std::array<MobSkillTargetUser, constants::kMaxMobSkillUserTargets> users{};
  size_t user_count = 0;
  // The caster's live summons, which its summon limit counts
  size_t summoned_alive = 0;

  [[nodiscard]] std::span<const MobSkillTargetMob> mob_list() const {
    return std::span(mobs).first(mob_count);
  }
  [[nodiscard]] std::span<const MobSkillTargetUser> user_list() const {
    return std::span(users).first(user_count);
  }
};

using MobSkillUserIds =
    std::array<uint32_t, constants::kMaxMobSkillUserTargets>;

size_t SelectMobSkillUsers(std::span<const MobSkillTargetUser> users,
                           size_t limit, bool random, util::Rng* rng,
                           MobSkillUserIds& out, uint32_t aggro_first = 0);

// PCounter / MCounter extra 0 is w, the spread GetCounterDamage 0xD08860 rolls
inline constexpr size_t kCounterSpreadExtra = 0;
// Speed extra 0 is MobStat +0xA8 mSpeed_, the ice count MDamageForPvM reads
inline constexpr size_t kIceCountExtra = 0;
inline constexpr size_t kAddBuffStatPadExtra = 0;
inline constexpr size_t kAddBuffStatMadExtra = 1;
inline constexpr size_t kAddBuffStatPdrExtra = 2;
inline constexpr size_t kAddBuffStatMdrExtra = 3;

// The MobStat a buff skill gives each target mob
struct MobSkillStatEffect {
  MobStatFlag stat = MobStatFlag::kPAD;
  int32_t value = 0;
  int32_t reason = 0;
  std::chrono::milliseconds duration{};
  // The stat's trailer reads (a counter's w), in layout::kTrailerSteps order
  std::array<int32_t, layout::kMaxMobStatExtras> extra{};
};

struct MobSkillPlanTarget {
  uint32_t mob_id = 0;
  int64_t heal = 0;
};

// One mob a summon cast spawns, at a point the Field drops onto a foothold
struct MobSkillPlanSummon {
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t fallback_x = 0;
  int32_t fallback_y = 0;
  bool fixed_position = false;
  bool fixed_facing = false;
  bool fixed_facing_left = false;
};

// MobSkill.img summonEffect when the level has none: the mob regens in
inline constexpr int32_t kNoSummonEffect = -1;

// The live summons a summon level allows its caster, from limit
[[nodiscard]] int32_t GetMobSummonLimit(const wz::MobSkillLevelData& data);
[[nodiscard]] size_t CountMobSkillLevelSummons(
    const wz::MobSkillLevelData& data,
    util::FunctionRef<size_t(std::span<const int32_t>)> count_templates);
// MobSkill.img summonEffect, kNoSummonEffect when the level has none
[[nodiscard]] int32_t GetMobSummonEffect(const wz::MobSkillLevelData& data);
[[nodiscard]] bool GetMobSkillTargetAggro(const wz::MobSkillLevelData& data);

inline constexpr int32_t kUnknownMobConsumeY = 10;
inline constexpr size_t kMaxMobConsumeTargets = 32;
[[nodiscard]] size_t GetMobConsumeLimit(const wz::MobSkillLevelData& data);

// What Field::OnMobSkill applies, decided without touching any object
struct MobSkillPlan {
  MobSkillFamily family = MobSkillFamily::kUnsupported;
  std::array<MobSkillStatEffect, constants::kMaxMobSkillPlanStats> stats{};
  size_t stat_count = 0;
  std::array<MobSkillPlanTarget, constants::kMaxMobSkillMobTargets> mobs{};
  size_t mob_count = 0;
  // The users a disease, dispel or ban reaches, a disease's rolls still to go
  MobSkillUserIds users{};
  size_t user_count = 0;
  // The mobs a summon spawns, capped by the caster's limit
  std::array<MobSkillPlanSummon, constants::kMaxMobSkillPlanSummons> summons{};
  size_t summon_count = 0;
  int32_t summon_effect = kNoSummonEffect;
  // 201 linkHP: each summon passes its damage to the caster
  bool link_hp = false;
  bool exchange_attack = false;
  uint32_t stat_target = 0;

  [[nodiscard]] std::span<const MobSkillPlanSummon> summon_list() const {
    return std::span(summons).first(summon_count);
  }

  [[nodiscard]] std::span<const MobSkillStatEffect> stat_list() const {
    return std::span(stats).first(stat_count);
  }
  [[nodiscard]] std::span<const MobSkillPlanTarget> mob_list() const {
    return std::span(mobs).first(mob_count);
  }
  [[nodiscard]] std::span<const uint32_t> user_list() const {
    return std::span(users).first(user_count);
  }
};

[[nodiscard]] MobSkillPlan PlanMobSkill(const Mob& caster,
                                        const MobSkillCast& cast,
                                        const MobSkillTargets& targets,
                                        util::Rng* rng);

// Startup: the templates that lose a slot to an unbuilt family or bad data
void LogMobSkillCoverage(const wz::MobInfo& mobs);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_MOB_SKILL_H_
