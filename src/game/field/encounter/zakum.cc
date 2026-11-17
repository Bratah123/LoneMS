#include "game/mob/behavior/zakum.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packets/field/field_packet.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kZakumAltar = 0;
constexpr size_t kMaxSuspendedZakumBodies = 1;
constexpr EncounterNotice kZakumTimerNotice{
    EncounterClosingNotice{.build = &net::packets::field::ZakumTimer}};

constexpr std::string_view kZakumFirstBodyParam = "firstBody";
constexpr std::string_view kZakumSecondBodyParam = "secondBody";
constexpr std::string_view kZakumLastBodyParam = "lastBody";
constexpr std::string_view kZakumFirstArmParam = "firstArm";
constexpr std::string_view kZakumArmCountParam = "armCount";

[[nodiscard]] std::optional<int32_t> ZakumTemplateParam(
    const EncounterContext& context, const std::string_view key) {
  const std::optional<int64_t> value = context.Param(key);
  if (!value || *value <= 0 || *value > std::numeric_limits<int32_t>::max() ||
      wz::MobInfo::Get().GetMobTemplate(static_cast<int32_t>(*value)) ==
          nullptr) {
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

[[nodiscard]] const wz::FieldReactor* FindZakumAltarReactor(
    const int32_t altar_field) {
  for (const std::string_view name : constants::kZakumAltarReactorNames) {
    if (const wz::FieldReactor* reactor = FindFieldReactor(altar_field, name)) {
      return reactor;
    }
  }
  return nullptr;
}

class ZakumEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!ReadParams(context)) {
      return;
    }
    context.ShowTimeLeft(kZakumAltar, kZakumTimerNotice,
                         net::packets::field::ClosingNoticeKind::kUntilSummon);
  }

  void OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id,
                [[maybe_unused]] const int32_t field_id, const int32_t signal,
                [[maybe_unused]] const int64_t value) override {
    if (!ready_ || signal != constants::kZakumSummonSignal || summoned_) {
      return;
    }
    summoned_ = true;
    context.SpawnMob(kZakumAltar, first_body_, summon_x_, summon_y_,
                     mob::kZakumBodyAppear);
    for (const int32_t arm : arms()) {
      context.SpawnMob(kZakumAltar, arm, summon_x_, summon_y_,
                       mob::MobAppearType::kRegen);
    }
    context.ShowTimeLeft(kZakumAltar, kZakumTimerNotice);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                [[maybe_unused]] const mob::MobDeathEvent& event) override {
    if (!ready_) {
      return;
    }
    if (std::ranges::contains(arms(), mob.template_id())) {
      OnArmDie(context, mob, field_id);
      return;
    }
    if (mob.template_id() != last_body_) {
      return;
    }
    std::array<EncounterLeftover, mob::kZakumArmCount> leftovers{};
    for (size_t index = 0; index < arm_count_; ++index) {
      leftovers[index] = EncounterLeftover{.field_id = field_id,
                                           .template_id = arms_[index],
                                           .leave = mob::MobLeaveType::kRemove};
    }
    const std::array clocks{field_id};
    Clear(context, std::span(leftovers).first(arm_count_), clocks);
  }

 private:
  [[nodiscard]] std::span<const int32_t> arms() const {
    return std::span(arms_).first(arm_count_);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    const std::optional<int32_t> first_body =
        ZakumTemplateParam(context, kZakumFirstBodyParam);
    const std::optional<int32_t> second_body =
        ZakumTemplateParam(context, kZakumSecondBodyParam);
    const std::optional<int32_t> last_body =
        ZakumTemplateParam(context, kZakumLastBodyParam);
    const std::optional<int32_t> first_arm =
        ZakumTemplateParam(context, kZakumFirstArmParam);
    const std::optional<int64_t> arm_count = context.Param(kZakumArmCountParam);
    if (!first_body || !second_body || !last_body || !first_arm ||
        !arm_count || *arm_count <= 0 ||
        std::cmp_greater(*arm_count, mob::kZakumArmCount)) {
      FailStart(context, std::format("the event lacks valid {}, {}, {}, {} or "
                                     "{} (1 to {}) params",
                                     kZakumFirstBodyParam,
                                     kZakumSecondBodyParam, kZakumLastBodyParam,
                                     kZakumFirstArmParam, kZakumArmCountParam,
                                     mob::kZakumArmCount));
      return false;
    }
    const wz::FieldReactor* altar_reactor =
        FindZakumAltarReactor(context.entry_field_id());
    if (altar_reactor == nullptr) {
      FailStart(context, std::format("altar {} has no summon reactor",
                                     context.entry_field_id()));
      return false;
    }
    summon_x_ = altar_reactor->x;
    summon_y_ = altar_reactor->y;
    arm_count_ = static_cast<size_t>(*arm_count);
    for (size_t index = 0; index < arm_count_; ++index) {
      const int32_t arm = *first_arm + static_cast<int32_t>(index);
      if (wz::MobInfo::Get().GetMobTemplate(arm) == nullptr) {
        FailStart(context, std::format("Mob.wz lacks arm {}", arm));
        return false;
      }
      arms_[index] = arm;
    }
    first_body_ = *first_body;
    last_body_ = *last_body;
    ready_ = true;
    return true;
  }

  void OnArmDie(EncounterContext& context, const mob::Mob& arm,
                const int32_t field_id) const {
    const size_t dying_arm_still_counted = arm.dead() ? 0 : 1;
    if (context.CountMobs(field_id, arms()) > dying_arm_still_counted) {
      return;
    }
    std::array<ObjectId, kMaxSuspendedZakumBodies> bodies{};
    const size_t found = context.FindMobs(field_id, first_body_, bodies);
    for (const ObjectId body : std::span(bodies).first(found)) {
      context.RunMobAction(field_id, body, mob::ResetSuspendAction{});
    }
  }

  bool ready_ = false;
  bool summoned_ = false;
  int32_t first_body_ = 0;
  int32_t summon_x_ = 0;
  int32_t summon_y_ = 0;
  int32_t last_body_ = 0;
  std::array<int32_t, mob::kZakumArmCount> arms_{};
  size_t arm_count_ = 0;
};

}

LONEMS_ENCOUNTER(ZakumEncounter, mob::kEasyZakum.altar_field,
                 mob::kNormalZakum.altar_field, mob::kChaosZakum.altar_field);

}
