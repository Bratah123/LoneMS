#ifndef LONEMS_GAME_FIELD_ENCOUNTER_FSM_SKILL_DRIVER_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_FSM_SKILL_DRIVER_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>

#include "game/constants/boss/boss_constants.h"
#include "game/mob/mob_behavior.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

using FsmClock = std::chrono::steady_clock;

struct FsmSkillSlot {
  uint8_t slot = 0;
  int32_t skill = 0;
  int32_t level = 0;
  std::chrono::milliseconds interval{};
  int32_t hp_below = 0;
  int32_t use_limit = 0;
  std::chrono::milliseconds forbid{};
};

struct FsmSkillGate {
  int32_t skill = 0;
  int32_t level = 0;
  std::optional<std::chrono::milliseconds> interval;
};

class FsmSkillDriver {
 public:
  [[nodiscard]] static std::expected<FsmSkillDriver, std::string> Build(
      const wz::MobTemplate& mob_template);

  [[nodiscard]] std::span<const FsmSkillSlot> slots() const;
  [[nodiscard]] std::optional<FsmSkillSlot> Find(int32_t skill,
                                                 int32_t level) const;
  [[nodiscard]] std::optional<FsmSkillSlot> Due(const FsmSkillGate& gate,
                                                const mob::MobView& mob,
                                                FsmClock::time_point now) const;
  void MarkCast(uint8_t slot, FsmClock::time_point now);

 private:
  struct SlotState {
    std::optional<FsmClock::time_point> last_cast;
    int32_t uses = 0;
  };

  std::array<FsmSkillSlot, constants::kMaxFsmSkillSlots> slots_{};
  std::array<SlotState, constants::kMaxFsmSkillSlots> states_{};
  size_t count_ = 0;
  std::optional<FsmClock::time_point> last_driver_cast_;
  std::chrono::milliseconds last_forbid_{};
};

}  // namespace lonems::game::field

#endif
