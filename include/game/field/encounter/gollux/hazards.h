#ifndef LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_HAZARDS_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_HAZARDS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

#include "game/field/object_slots.h"
#include "world/party/party.h"

namespace lonems::user {
class User;
}

namespace lonems::game::mob {
class Mob;
}

namespace lonems::game::field {

class Field;
using FieldClock = std::chrono::steady_clock;

[[nodiscard]] bool ValidateGiantBossHazards();

class GiantBossHazards {
 public:
  void Update(Field& field, ObjectId boss, uint8_t mask,
              FieldClock::time_point now);
  void EndStage(Field& field, bool keep_walkers, FieldClock::time_point now);
  void Leave(user::User& user);
  [[nodiscard]] static bool Marked(const user::User& user);
  [[nodiscard]] bool IsWalker(int32_t field_id, ObjectId oid) const;
  void CoreContact(Field& field, ObjectId reactor, ObjectId mob,
                   FieldClock::time_point now);
  bool Disease(user::User& user, ObjectId caster, int32_t skill, int32_t level,
               FieldClock::time_point now);
  void DazzleHit(user::User& user, int32_t template_id,
                 FieldClock::time_point now);
  void Catch(user::User& user, uint32_t argument, FieldClock::time_point now);
  [[nodiscard]] bool NativeAttack(int32_t field_id, const mob::Mob& boss,
                                  int32_t slot, int32_t attack_after,
                                  FieldClock::time_point now);

 private:
  struct Walker {
    ObjectId oid = 0;
    int16_t start_x = 0;
    int16_t speed_percent = 0;
    FieldClock::time_point born;
  };
  struct Catcher {
    uint32_t key = 0;
    size_t effect = 0;
    int16_t x = 0;
    int16_t y = 0;
    FieldClock::time_point impact;
    bool swept = false;
    bool applied = false;
    std::array<uint32_t, world::party::kMaxPartyMembers> exposed{};
  };
  struct Room {
    ObjectId boss = 0;
    ObjectId core = 0;
    // A pair spawns every 10 s and the slowest crosses the abdomen in 80 s
    std::array<Walker, 16> walkers{};
    FieldClock::time_point wave;
    FieldClock::time_point warning;
    // One per catcher profile
    std::array<FieldClock::time_point, 10> native_until{};
    size_t sequence = 0;
    Catcher site;
  };
  struct Cast {
    ObjectId caster = 0;
    uint32_t member = 0;
    int32_t field_id = 0;
    int32_t level = 0;
    FieldClock::time_point deadline;
  };

  void UpdateWalkers(Field& field, Room& room, FieldClock::time_point now);
  void Warn(Field& field, Room& room, uint8_t mask, FieldClock::time_point now);
  void UpdateBombs(Field& field, FieldClock::time_point now);
  void ExpireBomb(user::User& carrier, FieldClock::time_point now);
  std::array<Room, 4> rooms_{};
  std::array<Cast, world::party::kMaxPartyMembers> bombs_{};
  std::array<Cast, world::party::kMaxPartyMembers> pulls_{};
  uint32_t next_key_ = 0;
};

}  // namespace lonems::game::field

#endif
