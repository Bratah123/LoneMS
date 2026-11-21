#include "game/field/the_seed/the_seed.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/instance_lives.h"
#include "game/field/party_quest/party_quest.h"
#include "game/mob/behavior/the_seed_guardians.h"
#include "user/user.h"
#include "util/log.h"
#include "world/tower_rank/tower_rank.h"

namespace lonems::game::field {

namespace {

// The rules of one stretch of the Tower of Oz, scripts/event/the_seed_N
template <int32_t Stretch>
class TheSeedRules final : public PartyQuestRules {
 public:
  void Configure(const PartyQuestStart& start) override {
    charge_budget_ = start.charge_daily;
    practice_ = start.practice;
  }

  [[nodiscard]] std::optional<std::string> CheckMember(
      const user::User& member) const override {
    return CheckTheSeedMember(member, Stretch > 1);
  }

  void OnAdmitted(const FieldInstance& instance, user::User& user) override {
    Admit(instance, user);
    if (std::optional<TheSeedRun>& run = user.mutable_the_seed();
        !charge_budget_ && run.has_value()) {
      run->charge_budget = false;
    }
  }

  void OnUserEntered(const FieldInstance& instance, user::User& user,
                     const int32_t field_id) override {
    const int32_t floor = TheSeedFloorOf(field_id);
    if (floor < 1) {
      return;
    }
    EnterTheSeedFloor(user, floor, std::chrono::steady_clock::now());
    const InstanceLives* lives = instance.lives();
    if (IsTheSeedBossFloor(floor) && lives != nullptr &&
        lives->IsLivesField(field_id)) {
      lives->SendDisplay(user);
    }
  }

  void OnStageCleared(FieldInstance& instance, const int32_t stage) override {
    const PartyQuestRun* run = instance.party_quest();
    if (run == nullptr || stage < 0 ||
        std::cmp_greater_equal(stage, run->definition().stages.size())) {
      return;
    }
    const int32_t floor = TheSeedFloorOf(
        run->definition().stages[static_cast<size_t>(stage)].field_id);
    if (floor < 1) {
      return;
    }
    const std::chrono::steady_clock::time_point now =
        std::chrono::steady_clock::now();
    for (user::User* member : instance.users()) {
      const Field* field = member->field();
      if (field == nullptr || TheSeedFloorOf(field->field_id()) != floor) {
        continue;
      }
      ClearTheSeedFloor(*member, floor, now);
      if (GetTheSeedPhase(*member) == TheSeedPhase::kPractice) {
        static_cast<void>(
            EndTheSeedRun(*member, TheSeedEndReason::kCleared, now, true));
        continue;
      }
      // The top floor's clear finishes the instance, which warps to the lobby
      if (floor == constants::kTheSeedTopFloor) {
        static_cast<void>(
            EndTheSeedRun(*member, TheSeedEndReason::kCleared, now, false));
      }
    }
  }

  void OnLeavesExit(FieldInstance& instance, user::User& user,
                    const StageExit& exit) override {
    const int32_t floor = TheSeedFloorOf(exit.to);
    if (!IsTheSeedRestFloor(floor)) {
      util::LogWarn(
          "[Instance {}] {}: exit '{}' leaves for {}, not a rest "
          "floor",
          instance.id(), instance.name(), exit.portal, exit.to);
      return;
    }
    RestTheSeedRun(user, floor, std::chrono::steady_clock::now());
  }

  void OnMemberLeaving(user::User& user) override {
    const TheSeedPhase phase = GetTheSeedPhase(user);
    if (phase != TheSeedPhase::kClimbing && phase != TheSeedPhase::kPractice) {
      return;
    }
    const bool died = user.the_seed().has_value() && user.the_seed()->died;
    EndTheSeedRun(
        user, died ? TheSeedEndReason::kDied : TheSeedEndReason::kDisconnected,
        std::chrono::steady_clock::now(), false);
  }

  [[nodiscard]] int64_t ExpGain(const user::User& user,
                                const int64_t exp) const override {
    return GetTheSeedPhase(user) == TheSeedPhase::kPractice ? 0 : exp;
  }

  void OnMobDied(FieldInstance& instance, const InstanceMobDied& mob) override {
    if (!mob.rewarded || mob.killer == 0) {
      return;
    }
    if (user::User* killer = instance.FindUser(mob.killer)) {
      CountTheSeedKill(*killer);
      if (mob.template_id == mob::kTheSeedDorothy &&
          GetTheSeedPhase(*killer) == TheSeedPhase::kClimbing) {
        static_cast<void>(world::tower_rank::ReportTowerWorldFirst(
            *killer, world::tower_rank::TowerWorldFirst::kDorothyKill));
      }
    }
  }

 private:
  void Admit(const FieldInstance& instance, user::User& user) const {
    const std::chrono::steady_clock::time_point now =
        std::chrono::steady_clock::now();
    const TheSeedPhase phase = GetTheSeedPhase(user);
    if (practice_ && phase == TheSeedPhase::kNone) {
      BeginTheSeedRun(user, TheSeedPhase::kPractice, now);
      return;
    }
    switch (phase) {
      case TheSeedPhase::kResting:
        ResumeTheSeedRun(user, now);
        return;
      case TheSeedPhase::kClimbing:
        return;
      case TheSeedPhase::kPractice:
      case TheSeedPhase::kSettling:
        util::LogWarn(
            "[Instance {}] {}: character {} enters with an unsettled run, "
            "which a new one replaces",
            instance.id(), instance.name(), user.character_id());
        break;
      case TheSeedPhase::kNone:
        break;
    }
    BeginTheSeedRun(user, TheSeedPhase::kClimbing, now);
  }

  // PartyQuestStart::charge_daily, false for a run !oz enter starts
  bool charge_budget_ = true;
  bool practice_ = false;
};

}  // namespace

LONEMS_PARTY_QUEST_RULES(TheSeedRules<1>, "the_seed_1");
LONEMS_PARTY_QUEST_RULES(TheSeedRules<2>, "the_seed_2");
LONEMS_PARTY_QUEST_RULES(TheSeedRules<3>, "the_seed_3");
LONEMS_PARTY_QUEST_RULES(TheSeedRules<4>, "the_seed_4");
LONEMS_PARTY_QUEST_RULES(TheSeedRules<5>, "the_seed_5");
LONEMS_PARTY_QUEST_RULES(TheSeedRules<6>, "the_seed_6");

}  // namespace lonems::game::field
