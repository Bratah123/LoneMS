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

#include "game/constants/mob_skill_constants.h"
#include "game/mob/mob_stat_flag.h"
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
  kFixDamRBuff = 216,
};

[[nodiscard]] constexpr int32_t MobSkillIdValue(const MobSkillId skill) {
  return static_cast<int32_t>(skill);
}

// CMob::ShowAffectedSkill 0xAD1AC0 reads a mob skill reason as skill, level
[[nodiscard]] constexpr int32_t MobSkillReason(const int32_t skill,
                                               const int32_t level) {
  return skill | (level << 16);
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
  kUnsupported,
};

[[nodiscard]] MobSkillFamily GetMobSkillFamily(int32_t skill);
[[nodiscard]] std::string_view MobSkillFamilyName(MobSkillFamily family);
// The MobStat a self or area buff sets, nullopt for any other skill
[[nodiscard]] std::optional<MobStatFlag> GetMobSkillStat(int32_t skill);
// A supported family whose level the server can apply
[[nodiscard]] bool IsMobSkillLevelUsable(int32_t skill,
                                         const wz::MobSkillLevelData& data);
// The level data of a Mob.wz skill entry the server may command, else null
[[nodiscard]] const wz::MobSkillLevelData* GetCommandableLevel(
    const wz::MobSkillInfo& entry);

// One Mob.wz info/skill entry. LP 766 and the CP 641 target word carry u8s
struct MobSkillSlot {
  uint8_t index = 0;
  uint8_t skill = 0;
  uint8_t level = 0;

  friend bool operator==(const MobSkillSlot&, const MobSkillSlot&) = default;
};

// The slot of Mob.wz entry index, nullopt when it cannot be commanded
[[nodiscard]] std::optional<MobSkillSlot> MakeMobSkillSlot(
    const wz::MobTemplate& mob_template, size_t index);

// A skill the server told the controller to cast
struct MobSkillCommand {
  MobSkillSlot slot;
  MobStatClock::time_point issued;
  // Commanded past the WZ gates by a behavior
  bool forced = false;
  // Set by the first LP 766 that carried it, with that ack's ctrl SN
  bool sent = false;
  uint16_t sent_ctrl_sn = 0;
};

// A commanded cast the controller reported in CP 641
struct MobSkillCast {
  MobSkillSlot slot;
  bool left = false;
  int16_t x = 0;
  int16_t y = 0;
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
  [[nodiscard]] bool summoned_once(const size_t slot) const {
    return summoned_once_.test(slot);
  }
  [[nodiscard]] bool threshold_passed(const size_t index) const {
    return thresholds_passed_.test(index);
  }
  void set_threshold_passed(const size_t index) {
    thresholds_passed_.set(index);
  }

  // The stamp of an accepted cast: cooldown, forbid, after delay, use count
  void OnCast(const MobSkillSlot& slot, const wz::MobSkillInfo& entry,
              const wz::MobSkillLevelData& data, MobStatClock::time_point now);

 private:
  std::array<MobStatClock::time_point, constants::kMaxMobSkillSlots>
      next_use_{};
  std::array<uint16_t, constants::kMaxMobSkillSlots> uses_{};
  std::optional<MobSkillCommand> pending_;
  MobStatClock::time_point after_delay_until_;
  MobStatClock::time_point forbid_until_;
  MobSkillSlotMask summoned_once_;
  std::bitset<constants::kMaxMobHpThresholds> thresholds_passed_;
};

// The WZ default every mob without a behavior runs on a next-attack request
[[nodiscard]] std::optional<MobSkillCommand> WzPickNextSkill(
    const Mob& mob, MobBehaviorContext& context,
    const MobSkillPickContext& pick);

// Whether CP 641 reported the pending command, from a mob able to cast
[[nodiscard]] std::expected<MobSkillCast, MobSkillCastRefusal>
AcceptMobSkillCast(const Mob& mob, const MobSkillCastReport& report);

// What the Field found in a cast's rect
struct MobSkillTargetMob {
  uint32_t mob_id = 0;
  bool caster = false;
};

struct MobSkillTargets {
  std::array<MobSkillTargetMob, constants::kMaxMobSkillMobTargets> mobs{};
  size_t mob_count = 0;

  [[nodiscard]] std::span<const MobSkillTargetMob> mob_list() const {
    return std::span(mobs).first(mob_count);
  }
};

// The MobStat a buff skill gives each target mob
struct MobSkillStatEffect {
  MobStatFlag stat = MobStatFlag::kPAD;
  int32_t value = 0;
  int32_t reason = 0;
  std::chrono::milliseconds duration{};
};

struct MobSkillPlanTarget {
  uint32_t mob_id = 0;
  int64_t heal = 0;
};

// What Field::OnMobSkill applies, decided without touching any object
struct MobSkillPlan {
  MobSkillFamily family = MobSkillFamily::kUnsupported;
  std::optional<MobSkillStatEffect> stat;
  std::array<MobSkillPlanTarget, constants::kMaxMobSkillMobTargets> mobs{};
  size_t mob_count = 0;

  [[nodiscard]] std::span<const MobSkillPlanTarget> mob_list() const {
    return std::span(mobs).first(mob_count);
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
