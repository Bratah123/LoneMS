#ifndef LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_REWARD_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_REWARD_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/field/object_slots.h"

namespace lonems::user {
class User;
}

namespace lonems::util {
class Rng;
}

namespace lonems::wz {
class GameData;
}

namespace lonems::game::field {

class Field;
class FieldInstance;
struct EncounterReactorEvent;
using FieldClock = std::chrono::steady_clock;

[[nodiscard]] bool ValidateGiantBossReward(const wz::GameData& data);
[[nodiscard]] bool IsGiantBossHeart(int32_t field_id, int32_t template_id);

class GiantBossReward {
 public:
  void Begin(FieldInstance& instance, uint8_t rank, FieldClock::time_point now);
  void Tick(FieldInstance& instance, FieldClock::time_point now);
  [[nodiscard]] bool CanClick(const FieldInstance& instance,
                              const user::User& user, ObjectId object_id,
                              FieldClock::time_point now) const;
  void OnReactorChanged(FieldInstance& instance,
                        const EncounterReactorEvent& event, util::Rng& rng,
                        FieldClock::time_point now);

 private:
  enum class Claim : uint8_t { kUnselected, kSelected, kArmed, kIssued };

  struct Prize {
    int32_t item_id = 0;
    int32_t count = 0;
  };

  void Publish(Field& field, FieldClock::time_point now);
  void PrepareBatch(util::Rng& rng);

  Claim claim_ = Claim::kUnselected;
  size_t profile_index_ = 0;
  ObjectId reactor_id_ = 0;
  int16_t x_ = 0;
  int16_t y_ = 0;
  std::array<Prize, 10> batch_{};
  size_t batch_size_ = 0;
  size_t next_prize_ = 0;
};

}  // namespace lonems::game::field

#endif
