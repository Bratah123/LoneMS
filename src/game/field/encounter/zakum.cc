#include "game/mob/behavior/zakum.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kAltar = 0;
constexpr size_t kMaxSuspendedZakumBodies = 1;

class ZakumEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    variant_ = mob::FindZakumByAltar(context.entry_field_id());
    if (variant_ == nullptr) {
      context.End(EncounterResult::kFailed);
      return;
    }
    context.ShowTimeLeft(kAltar, EncounterNotice::kZakumTimer,
                         net::packets::field::ClosingNoticeKind::kUntilSummon);
  }

  void OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id,
                [[maybe_unused]] const int32_t field_id, const int32_t signal,
                [[maybe_unused]] const int64_t value) override {
    if (variant_ == nullptr || signal != constants::kZakumSummonSignal ||
        summoned_) {
      return;
    }
    summoned_ = true;
    context.SpawnMob(kAltar, variant_->first_body, constants::kZakumSpawnX,
                     constants::kZakumSpawnY, mob::kZakumBodyAppear);
    for (const int32_t arm : variant_->arms) {
      context.SpawnMob(kAltar, arm, constants::kZakumSpawnX,
                       constants::kZakumSpawnY, mob::MobAppearType::kRegen);
    }
    context.ShowTimeLeft(kAltar, EncounterNotice::kZakumTimer);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                [[maybe_unused]] const mob::MobDeathEvent& event) override {
    if (variant_ == nullptr) {
      return;
    }
    if (std::ranges::contains(variant_->arms, mob.template_id())) {
      OnArmDie(context, mob, field_id);
      return;
    }
    if (mob.template_id() != variant_->last_body) {
      return;
    }
    for (const int32_t arm : variant_->arms) {
      context.RemoveMobs(field_id, arm, mob::MobLeaveType::kRemove);
    }
    context.DestroyClock(field_id);
    context.End(EncounterResult::kCleared);
  }

 private:
  void OnArmDie(EncounterContext& context, const mob::Mob& arm,
                const int32_t field_id) const {
    const size_t dying_arm_still_counted = arm.dead() ? 0 : 1;
    if (context.CountMobs(field_id, variant_->arms) > dying_arm_still_counted) {
      return;
    }
    std::array<ObjectId, kMaxSuspendedZakumBodies> bodies{};
    const size_t found =
        context.FindMobs(field_id, variant_->first_body, bodies);
    for (const ObjectId body : std::span(bodies).first(found)) {
      context.RunMobAction(field_id, body, mob::ResetSuspendAction{});
    }
  }

  const mob::ZakumVariant* variant_ = nullptr;
  bool summoned_ = false;
};

}  // namespace

LONEMS_ENCOUNTER(ZakumEncounter, mob::kEasyZakum.altar_field,
                 mob::kNormalZakum.altar_field, mob::kChaosZakum.altar_field);

}  // namespace lonems::game::field
