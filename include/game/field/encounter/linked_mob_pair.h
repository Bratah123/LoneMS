#ifndef LONEMS_GAME_FIELD_ENCOUNTER_LINKED_MOB_PAIR_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_LINKED_MOB_PAIR_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/constants/boss/boss_constants.h"

namespace lonems::game::field {

class EncounterContext;
class MobFormCycle;
using FieldClock = std::chrono::steady_clock;

enum class LinkDeath : uint8_t {
  kNotLinked,
  kRevivePending,
  kStaysDead,
  kBothDead,
};

struct LinkRevive {
  size_t body = 0;
  int32_t template_id = 0;
  int64_t hp = 0;
  int32_t partner_template = 0;
};

class LinkedMobPair {
 public:
  void Reset();
  [[nodiscard]] LinkDeath OnDie(const EncounterContext& context,
                                const MobFormCycle& forms, size_t body,
                                int32_t dead_template,
                                FieldClock::time_point now);
  [[nodiscard]] std::optional<LinkRevive> Step(EncounterContext& context,
                                               MobFormCycle& forms,
                                               FieldClock::time_point now);
  static void OnBodyLeft(EncounterContext& context, const MobFormCycle& forms,
                         size_t body);
  [[nodiscard]] bool RevivePending(size_t body) const;
  [[nodiscard]] FieldClock::time_point NextWake() const;

 private:
  struct LinkSlot {
    FieldClock::time_point revive_at = FieldClock::time_point::max();
    bool pending = false;
    bool gone = false;
  };

  std::array<LinkSlot, constants::kMaxFormBodies> slots_{};
};

}

#endif
