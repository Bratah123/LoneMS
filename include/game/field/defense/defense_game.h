#ifndef LONEMS_GAME_FIELD_DEFENSE_DEFENSE_GAME_H_
#define LONEMS_GAME_FIELD_DEFENSE_DEFENSE_GAME_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/instance/defense_constants.h"
#include "game/field/object_slots.h"
#include "wz/monster_defense_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class MobTemplate;
}  // namespace lonems::wz

namespace lonems::game::field {

class Field;
using FieldClock = std::chrono::steady_clock;

enum class DefensePhase : uint8_t {
  // Built with the field, until the event script starts it
  kWaiting,
  kBreak,
  kWave,
  kResult,
};

struct DefenseScore {
  uint32_t character_id = 0;
  int32_t points = 0;
  int32_t kills = 0;
  FieldClock::time_point last_buy;
};

struct DefenseOutcome {
  bool cleared = false;
  int32_t waves_cleared = 0;
  int32_t life = 0;
};

// Client CField_Defense: the monsterDefense waves, Obelisk life and Eyes
class DefenseGame {
 public:
  DefenseGame(Field& field, const wz::MonsterDefense& schedule);

  // False when it already started
  bool Start(FieldClock::time_point now);
  void Update(FieldClock::time_point now);
  void OnUserEnter(const user::User& user);
  // Any death of a mob of the field. The killer is 0 for an unrewarded death
  void OnMobDie(ObjectId mob_id, const wz::MobTemplate& mob_template,
                uint32_t killer);
  // Every report on a lane reactor gets its unchanged state back
  void OnReactorRectInMob(const user::User& user, ObjectId reactor_id,
                          ObjectId mob_id, FieldClock::time_point now);
  // Every refusal is answered, a buy inside the rate limit is dropped
  void OnBuy(user::User& user, int32_t item_id, FieldClock::time_point now);

  // !defense: jumps to the break before wave, 1-based
  bool SetWave(int32_t wave, FieldClock::time_point now);
  bool SetLife(int32_t life, FieldClock::time_point now);
  bool SetPoints(const user::User& user, int32_t points);

  [[nodiscard]] DefensePhase phase() const { return phase_; }
  [[nodiscard]] int32_t wave() const { return wave_; }
  [[nodiscard]] int32_t life() const { return life_; }
  [[nodiscard]] const std::optional<DefenseOutcome>& outcome() const {
    return outcome_;
  }

 private:
  [[nodiscard]] int32_t wave_count() const;
  [[nodiscard]] DefenseScore* FindScore(uint32_t character_id);
  [[nodiscard]] DefenseScore* ScoreOf(uint32_t character_id);
  [[nodiscard]] bool IsLive(ObjectId mob_id) const;
  bool TakeLive(ObjectId mob_id);
  [[nodiscard]] std::span<const ObjectId> live() const {
    return std::span(live_).first(live_count_);
  }
  void StartBreak(FieldClock::duration length, FieldClock::time_point now);
  void StartWave(FieldClock::time_point now);
  void SpawnDue(FieldClock::time_point now);
  void SweepLeaks(FieldClock::time_point now);
  void Leak(ObjectId mob_id, FieldClock::time_point now);
  void SetLifeAndObelisk(int32_t life);
  void SendPoints(const DefenseScore& score) const;
  void End(bool cleared, FieldClock::time_point now);
  void RewardMembers(const DefenseOutcome& outcome);
  void ApplyEye(user::User& user, int32_t item_id, int32_t skill_id,
                FieldClock::time_point now);
  void ApplyRaEye(user::User& user, int32_t skill_id,
                  FieldClock::time_point now);
  [[nodiscard]] bool RollBossEye() const;

  Field* field_;
  const wz::MonsterDefense* schedule_;
  DefensePhase phase_ = DefensePhase::kWaiting;
  // The wave running or the one the break leads to, 0 before wave 1
  int32_t wave_ = 0;
  int32_t waves_cleared_ = 0;
  int32_t life_ = constants::kDefenseObeliskLife;
  FieldClock::time_point phase_start_;
  FieldClock::time_point break_end_;
  std::optional<FieldClock::time_point> countdown_at_;
  FieldClock::time_point next_sweep_;
  // The next spawn of the wave's slice
  size_t cursor_ = 0;
  std::array<ObjectId, constants::kMaxDefenseLiveMobs> live_{};
  size_t live_count_ = 0;
  std::array<DefenseScore, constants::kMaxDefenseScores> scores_{};
  size_t score_count_ = 0;
  std::optional<DefenseOutcome> outcome_;
};

[[nodiscard]] int64_t PyramidBaseExp(int32_t level);
// Percent times 10,000 of the base EXP a result earns
[[nodiscard]] int64_t PyramidExpRatio(const DefenseOutcome& outcome);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_DEFENSE_DEFENSE_GAME_H_
