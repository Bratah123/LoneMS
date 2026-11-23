#include "game/field/encounter/fsm_skill_driver.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

[[nodiscard]] int32_t FsmSlotUseLimit(const wz::MobSkillInfo& entry,
                                      const wz::MobSkillLevelData& level) {
  const int32_t limit = entry.use_limit != 0 ? entry.use_limit : level.limit;
  return limit > 0 ? limit : 0;
}

[[nodiscard]] std::chrono::milliseconds FsmSlotInterval(
    const wz::MobSkillLevelData& level) {
  const int32_t seconds = level.GetInterval();
  return std::chrono::seconds(seconds > 0 ? seconds : 0);
}

[[nodiscard]] std::chrono::milliseconds FsmSlotForbid(
    const wz::MobSkillInfo& entry) {
  return std::chrono::milliseconds(entry.skill_forbid > 0 ? entry.skill_forbid
                                                          : 0);
}

}  // namespace

std::expected<FsmSkillDriver, std::string> FsmSkillDriver::Build(
    const wz::MobTemplate& mob_template) {
  FsmSkillDriver driver;
  const std::span<const wz::MobSkillInfo> entries = mob_template.skills();
  for (size_t index = 0; index < entries.size(); ++index) {
    const wz::MobSkillInfo& entry = entries[index];
    if (entry.only_fsm == 0) {
      continue;
    }
    const wz::MobSkillLevelData* level =
        wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
    if (level == nullptr || mob::GetMobSkillFamily(entry.skill) ==
                                mob::MobSkillFamily::kUnsupported) {
      continue;
    }
    const std::optional<mob::MobSkillSlot> slot =
        mob::MakeMobSkillSlot(mob_template, index, true);
    if (!slot.has_value()) {
      continue;
    }
    if (driver.count_ == driver.slots_.size()) {
      return std::unexpected(std::format("mob {} has over {} onlyFsm skills",
                                         mob_template.template_id(),
                                         driver.slots_.size()));
    }
    driver.slots_[driver.count_++] =
        FsmSkillSlot{.slot = slot->index,
                     .skill = entry.skill,
                     .level = entry.level,
                     .interval = FsmSlotInterval(*level),
                     .hp_below = level->GetHpBelow(),
                     .use_limit = FsmSlotUseLimit(entry, *level),
                     .forbid = FsmSlotForbid(entry)};
  }
  return driver;
}

std::span<const FsmSkillSlot> FsmSkillDriver::slots() const {
  return std::span(slots_).first(count_);
}

std::optional<FsmSkillSlot> FsmSkillDriver::Find(const int32_t skill,
                                                 const int32_t level) const {
  for (const FsmSkillSlot& slot : slots()) {
    if (slot.skill == skill && slot.level == level) {
      return slot;
    }
  }
  return std::nullopt;
}

std::optional<FsmSkillSlot> FsmSkillDriver::Due(
    const FsmSkillGate& gate, const mob::MobView& mob,
    const FsmClock::time_point now) const {
  if (!mob.alive || mob.cast_disabled || mob.skill_pending) {
    return std::nullopt;
  }
  if (last_driver_cast_.has_value() &&
      now < *last_driver_cast_ + last_forbid_) {
    return std::nullopt;
  }
  for (size_t index = 0; index < count_; ++index) {
    const FsmSkillSlot& slot = slots_[index];
    if (slot.skill != gate.skill || slot.level != gate.level) {
      continue;
    }
    const SlotState& state = states_[index];
    const std::chrono::milliseconds interval =
        gate.interval.value_or(slot.interval);
    if (state.last_cast.has_value() && now - *state.last_cast < interval) {
      return std::nullopt;
    }
    if (slot.hp_below != 0 && std::cmp_greater(mob.hp_percent, slot.hp_below)) {
      return std::nullopt;
    }
    if (slot.use_limit > 0 && state.uses >= slot.use_limit) {
      return std::nullopt;
    }
    return slot;
  }
  return std::nullopt;
}

void FsmSkillDriver::MarkCast(const uint8_t slot,
                              const FsmClock::time_point now) {
  for (size_t index = 0; index < count_; ++index) {
    if (slots_[index].slot != slot) {
      continue;
    }
    SlotState& state = states_[index];
    state.last_cast = now;
    ++state.uses;
    last_driver_cast_ = now;
    last_forbid_ = slots_[index].forbid;
    return;
  }
}

}  // namespace lonems::game::field
