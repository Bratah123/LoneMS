#ifndef LONEMS_GAME_FIELD_ENCOUNTER_DAZZLE_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_DAZZLE_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>

#include "game/constants/boss/boss_constants.h"
#include "game/field/object_slots.h"
#include "game/mob/mob_skill.h"
#include "game/stat/character_temporary_stat.h"

namespace lonems::user {
class User;
struct FieldPosition;
}  // namespace lonems::user

namespace lonems::game::mob {
class Mob;
}

namespace lonems::game::field {

class Field;
using FieldClock = std::chrono::steady_clock;

void SetEncounterStat(user::User& user, stat::CharacterTemporaryStat stat,
                      int32_t value, int32_t reason, int32_t seconds,
                      FieldClock::time_point now,
                      FieldClock::duration grace = {});

[[nodiscard]] bool BodyOverlaps(const user::FieldPosition& at,
                                const mob::MobRect& rect);

[[nodiscard]] int64_t DazzleHealAmount(int64_t max_hp, int32_t boss_heal);

struct DazzleDrain {
  ObjectId caster = 0;
  int32_t boss_heal = 0;
};

class DazzleCasts {
 public:
  bool Apply(user::User& user, const Field& field, const mob::Mob& caster,
             int32_t level, FieldClock::time_point now);
  [[nodiscard]] std::optional<DazzleDrain> Hit(user::User& user, Field& field,
                                               int32_t template_id,
                                               FieldClock::time_point now);
  [[nodiscard]] std::optional<ObjectId> CasterOf(uint32_t character_id) const;
  void Forget(uint32_t character_id);
  void Forget(user::User& user);
  void Clear();

 private:
  struct Cast {
    ObjectId caster = 0;
    uint32_t character_id = 0;
    int32_t field_id = 0;
    int32_t level = 0;
    FieldClock::time_point deadline;
    std::optional<mob::MobRect> local_body;
  };

  std::array<Cast, constants::kMaxDazzleCasts> casts_{};
};

}  // namespace lonems::game::field

#endif
