#ifndef LONEMS_GAME_FIELD_MOB_ATTACK_GUARD_H_
#define LONEMS_GAME_FIELD_MOB_ATTACK_GUARD_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "game/field/object_slots.h"
#include "game/mob/mob_geometry.h"

namespace lonems::user {
class User;
}

namespace lonems::game::field {

class Field;
struct MobMoveRequest;

inline constexpr size_t kMaxMobAttackVictims = 32;
inline constexpr size_t kMaxMobAttackCells = 32;

// The area cell a controller's CP 654 warning names, or false
[[nodiscard]] bool IsMobAreaWarning(const Field& field, const mob::Mob& mob,
                                    int32_t slot, int32_t x, int32_t y,
                                    int32_t delay_ms);

// Holds mobs with a MobGeometry to their WZ attack timing and rects
class MobAttackGuard {
 public:
  using Clock = std::chrono::steady_clock;

  bool Start(mob::Mob& mob, int32_t slot, const MobMoveRequest& request,
             const Field& field, Clock::time_point now);
  // One hit per user and cell of the cast, inside its window and rect
  bool TakeHit(const mob::Mob& mob, int32_t slot, const user::User& user,
               const Field& field, Clock::time_point now);
  // An onlyFsm attack is refused unless a skill of its mob armed it
  void ArmFsmAttack(const mob::Mob& mob, Clock::time_point until);
  void VoidHits(ObjectId mob_id, int32_t slot);
  void Forget(ObjectId mob_id);

 private:
  struct Cast {
    Clock::time_point ready;
    Clock::time_point impact;
    struct Victim {
      uint32_t character_id = 0;
      uint32_t hits = 0;
    };
    std::array<Victim, kMaxMobAttackVictims> victims{};
    bool left = false;
  };
  struct Cell {
    int16_t x = 0;
    int16_t y = 0;
    int16_t delay = 0;
  };
  struct Body {
    ObjectId oid = 0;
    Clock::time_point last_attack;
    Clock::time_point next_attack;
    Clock::time_point fsm_until;
    std::array<Cast, mob::kMaxMobGeometryAttacks> casts{};
    std::array<Cell, kMaxMobAttackCells> cells{};
    size_t cell_count = 0;
  };

  [[nodiscard]] Body* Find(ObjectId mob_id);
  [[nodiscard]] Body& BodyFor(ObjectId mob_id);

  std::vector<Body> bodies_;
};

}  // namespace lonems::game::field

#endif
