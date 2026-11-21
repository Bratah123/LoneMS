#ifndef LONEMS_GAME_MOB_BEHAVIOR_THE_SEED_GUARDIANS_H_
#define LONEMS_GAME_MOB_BEHAVIOR_THE_SEED_GUARDIANS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::mob {

inline constexpr int32_t kTheSeedGiantSpider = 9309201;
inline constexpr int32_t kTheSeedSpiderlingCocoon = 9309209;
inline constexpr int32_t kTheSeedTinWoodman = 9309205;
inline constexpr int32_t kTheSeedCowardlyLion = 9309200;
inline constexpr int32_t kTheSeedScarecrow = 9309203;
inline constexpr int32_t kTheSeedScarecrowClone = 9309204;
inline constexpr int32_t kTheSeedDorothy = 9309207;
inline constexpr int32_t kTheSeedToto = 9309206;

// The Fear Amplifier NPC 2540007 signals the Cowardly Lion to lose his courage
inline constexpr int32_t kFearAmplifierSignal = 1;

// KMST MOBSKILL_CASTINGBAR, a family the server does not command
inline constexpr int32_t kCastingBarSkill = 214;
// KMST MOBSKILL_OBSTACLE_ATTACK, a family the server does not command
inline constexpr int32_t kObstacleAttackSkill = 215;

// One info/skill entry of skill 214 and the MobSkill.img level it names
struct CastingBar {
  MobStatClock::duration interval{};
  MobStatClock::duration casting{};
  // The HP percent at or below which it may start, 0 for always
  int32_t hp_below = 0;
  // succeed/skill and failed/skill: info/skill slots the server can command
  std::optional<uint8_t> succeed_slot;
  std::optional<uint8_t> failed_slot;
};

// The MobSkill.img level of the first info/skill entry of skill, else null
[[nodiscard]] const wz::MobSkillLevelData* FindOwnSkillLevel(
    const wz::MobTemplate& mob_template, int32_t skill);

// nullopt when info/skill has no (214, level) or its level lacks a time
[[nodiscard]] std::optional<CastingBar> FindCastingBar(
    const wz::MobTemplate& mob_template, int32_t level);

enum class CastingBarStep : uint8_t {
  kNone,
  kStarted,
  kSucceeded,
};

// The server's clock for a 214 cast: rests for interval, then casts
class CastingBarCycle {
 public:
  explicit CastingBarCycle(const CastingBar& bar) : bar_(bar) {}

  [[nodiscard]] const CastingBar& bar() const { return bar_; }
  [[nodiscard]] bool casting() const { return casting_; }
  [[nodiscard]] MobStatClock::time_point due() const { return due_; }

  void Rest(const MobStatClock::time_point now) {
    casting_ = false;
    due_ = now + bar_.interval;
  }
  void Begin(const MobStatClock::time_point now) {
    casting_ = true;
    cast_damage_ = 0;
    due_ = now + bar_.casting;
  }
  // A due rest starts a cast once the HP gate passes, a due cast succeeds
  CastingBarStep Advance(MobStatClock::time_point now, uint8_t hp_percent);
  // True when a cast was running: it failed and the cycle rests again
  bool Interrupt(MobStatClock::time_point now);
  // Interrupt once the cast has taken kCastingBarBreakPercent of max_hp
  bool TakeDamage(int64_t dealt, int64_t max_hp, MobStatClock::time_point now);
  // Interrupt when set holds one of kCastingBarBreakStats
  bool TakeStatus(const MobStatFlags& set, MobStatClock::time_point now);

 private:
  CastingBar bar_;
  bool casting_ = false;
  int64_t cast_damage_ = 0;
  MobStatClock::time_point due_ = MobStatClock::time_point::max();
};

inline constexpr std::array kCastingBarBreakStats{
    MobStatFlag::kStun, MobStatFlag::kFreeze, MobStatFlag::kRiseByToss};
// Most stuns skip bosses, so damage taken during the cast also breaks it
inline constexpr int64_t kCastingBarBreakPercent = 1;

inline constexpr size_t kMaxGuardianBuffTiers = 20;

// Mob.wz info/buff/<n> of the Lion and the Scarecrow, read by no client code
struct GuardianBuffTier {
  int32_t fixed_dam_r = 0;
  int64_t self_dot = 0;
  int32_t self_dot_time_ms = 0;
  int32_t add_rect_time_ms = 0;
  MobRect rect;
  bool has_rect = false;
};

using GuardianBuffTiers = std::array<GuardianBuffTier, kMaxGuardianBuffTiers>;

// Fills out up to the first missing row and returns how many rows it read
size_t ReadGuardianBuffTiers(const wz::MobTemplate& mob_template,
                             GuardianBuffTiers& out);

// CMob::ProcessAttack 0xAEADC1: FixDamRBuff n at CMob+0x604 sets every hit
[[nodiscard]] MobTemporaryStatEntry MakeGuardianFixDamR(int32_t percent);

// The Map.wz mobTeleport point of the field farthest from (x, y)
[[nodiscard]] std::optional<int32_t> FarthestMobTeleportPoint(int32_t field_id,
                                                              int32_t x,
                                                              int32_t y);
[[nodiscard]] std::span<const wz::MobTeleportPoint> MobTeleportPointsOf(
    int32_t field_id);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_BEHAVIOR_THE_SEED_GUARDIANS_H_
