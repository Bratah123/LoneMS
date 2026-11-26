#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "game/constants/boss/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_stat_flag.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kBlackBeanWaterPark = 555001400;
constexpr int64_t kBlackBeanMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kBlackBeanMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kBlackBeanMaxCoordinate = std::numeric_limits<int16_t>::max();
constexpr size_t kBlackBeanMaxBombTemplates = 4;

constexpr EncounterParamSpec kBlackBeanBossParam =
    RequiredParam("boss", 1, kBlackBeanMaxTemplateId);
constexpr EncounterParamSpec kBlackBeanSummonXParam =
    RequiredParam("summonX", kBlackBeanMinCoordinate, kBlackBeanMaxCoordinate);
constexpr EncounterParamSpec kBlackBeanSummonYParam =
    RequiredParam("summonY", kBlackBeanMinCoordinate, kBlackBeanMaxCoordinate);

constexpr std::string_view kBlackBeanExchangeKey = "timeLimitedExchange";
constexpr std::string_view kBlackBeanScreenMessageKey = "broadCastScreenMsg";

// w / x follows bombs all killed within `time` s, y / z bombs that outlive it
struct BlackBeanExchange {
  int32_t skill = 0;
  int32_t level = 0;
  std::chrono::seconds window{};
  int32_t won_skill = 0;
  int32_t won_level = 0;
  bool won_has_slot = false;
  std::string_view warning;
  std::string_view won;
  std::string_view lost;
  uint8_t lost_slot = 0;
  util::FixedVector<int32_t, kBlackBeanMaxBombTemplates> bombs;
};

struct BlackBeanUnready {};
struct BlackBeanAwaitingUser {};
struct BlackBeanFighting {};
struct BlackBeanBombsOut {
  FieldClock::time_point deadline;
};
struct BlackBeanCleared {};

using BlackBeanStage =
    std::variant<BlackBeanUnready, BlackBeanAwaitingUser, BlackBeanFighting,
                 BlackBeanBombsOut, BlackBeanCleared>;

[[nodiscard]] std::string_view BlackBeanScreenMessage(const int32_t skill,
                                                      const int32_t level) {
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(skill, level);
  return data != nullptr
             ? data->property[kBlackBeanScreenMessageKey].GetString()
             : std::string_view{};
}

[[nodiscard]] std::optional<uint8_t> FindBlackBeanSlot(
    const wz::MobTemplate& boss, const int32_t skill, const int32_t level) {
  const std::span<const wz::MobSkillInfo> skills = boss.skills();
  const auto found =
      std::ranges::find_if(skills, [&](const wz::MobSkillInfo& entry) {
        return entry.skill == skill && entry.level == level;
      });
  if (found == skills.end()) {
    return std::nullopt;
  }
  return static_cast<uint8_t>(std::distance(skills.begin(), found));
}

class BlackBeanEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!ReadParams(context) || !ReadExchange(context)) {
      return;
    }
    room_ = context.entry_field_id();
    stage_ = BlackBeanAwaitingUser{};
    if (context.CountLivingUsers(room_) > 0) {
      SpawnBoss(context);
    }
    util::LogInfo(
        "[Instance {}] black_bean: boss {} at ({}, {}), {} level {} sleeps "
        "behind {} bomb templates for {} s, else slot {}; {} level {} "
        "animation {}",
        context.instance_id(), boss_, summon_x_, summon_y_, exchange_.skill,
        exchange_.level, exchange_.bombs.size(), exchange_.window.count(),
        exchange_.lost_slot, exchange_.won_skill, exchange_.won_level,
        exchange_.won_has_slot ? "on a win" : "absent");
  }

  // The instance builds the Water Park only when its first user arrives
  void OnUserEnter(EncounterContext& context,
                   [[maybe_unused]] const uint32_t character_id,
                   const int32_t field_id) override {
    if (field_id == room_) {
      SpawnBoss(context);
    }
  }

  void OnMobSkillUsed(EncounterContext& context, const mob::Mob& mob,
                      const int32_t field_id, const int32_t skill,
                      const int32_t level) override {
    if (!std::holds_alternative<BlackBeanFighting>(stage_) ||
        field_id != room_ || mob.template_id() != boss_ ||
        skill != exchange_.skill || level != exchange_.level) {
      return;
    }
    boss_mob_id_ = mob.object_id();
    const FieldClock::time_point deadline = context.now() + exchange_.window;
    stage_ = BlackBeanBombsOut{.deadline = deadline};
    WakeAt(deadline);
    Announce(context, exchange_.warning);
  }

  void OnMobRemoved(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id) override {
    if (!std::holds_alternative<BlackBeanBombsOut>(stage_) ||
        field_id != room_ || !exchange_.bombs.Contains(mob.template_id())) {
      return;
    }
    const size_t removed_still_counted = mob.dead() ? 0 : 1;
    if (context.CountMobs(room_, exchange_.bombs.span()) >
        removed_still_counted) {
      return;
    }
    stage_ = BlackBeanFighting{};
    ClearWake();
    if (exchange_.won_has_slot &&
        !context.MobSkillAction(room_, boss_mob_id_, exchange_.won_skill,
                                exchange_.won_level)) {
      util::LogWarn("[Instance {}] black_bean: {} level {} action not queued",
                    context.instance_id(), exchange_.won_skill,
                    exchange_.won_level);
    }
    Announce(context, exchange_.won);
    util::LogInfo("[Instance {}] black_bean: every bomb fell in time",
                  context.instance_id());
  }

  void OnUpdate(EncounterContext& context) override {
    const auto* bombs_out = std::get_if<BlackBeanBombsOut>(&stage_);
    if (bombs_out == nullptr || context.now() < bombs_out->deadline) {
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(room_, boss_mob_id_);
    if (!boss || !boss->alive) {
      stage_ = BlackBeanFighting{};
      return;
    }
    if (boss->controller == 0) {
      WakeAt(context.now() + constants::kBlackBeanCommandRetry);
      return;
    }
    mob::MobStatFlags sleep;
    sleep.Set(mob::MobStatFlag::kExchangeAttack);
    if (!context.RunMobAction(
            room_, boss_mob_id_,
            mob::ResetMobStatsAction{.target = boss_mob_id_, .flags = sleep}) ||
        !context.RunMobAction(
            room_, boss_mob_id_,
            mob::CommandSkillAction{.slot = exchange_.lost_slot,
                                    .scripted = true})) {
      util::LogWarn("[Instance {}] black_bean: slot {} command not queued",
                    context.instance_id(), exchange_.lost_slot);
      WakeAt(context.now() + constants::kBlackBeanCommandRetry);
      return;
    }
    stage_ = BlackBeanFighting{};
    Announce(context, exchange_.lost);
    util::LogInfo(
        "[Instance {}] black_bean: bombs outlived the window, slot {} "
        "commanded on controller {}",
        context.instance_id(), exchange_.lost_slot, boss->controller);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                [[maybe_unused]] const mob::MobDeathEvent& event) override {
    if (field_id != room_ || mob.template_id() != boss_ ||
        std::holds_alternative<BlackBeanUnready>(stage_) ||
        std::holds_alternative<BlackBeanAwaitingUser>(stage_) ||
        std::holds_alternative<BlackBeanCleared>(stage_)) {
      return;
    }
    stage_ = BlackBeanCleared{};
    util::FixedVector<EncounterLeftover, kBlackBeanMaxBombTemplates> leftovers;
    for (const int32_t bomb : exchange_.bombs) {
      leftovers.TryPush(EncounterLeftover{.field_id = room_,
                                          .template_id = bomb,
                                          .leave = mob::MobLeaveType::kRemove});
    }
    Clear(context, leftovers.span(), std::span<const int32_t>{});
  }

 private:
  void SpawnBoss(EncounterContext& context) {
    if (!std::holds_alternative<BlackBeanAwaitingUser>(stage_)) {
      return;
    }
    if (!context.SpawnMob(room_, boss_, summon_x_, summon_y_,
                          mob::MobAppearType::kRegen)) {
      util::LogWarn("[Instance {}] black_bean: boss {} was not queued",
                    context.instance_id(), boss_);
      return;
    }
    stage_ = BlackBeanFighting{};
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    if (!ReadParam(context, kBlackBeanBossParam, boss_) ||
        !ReadParam(context, kBlackBeanSummonXParam, summon_x_) ||
        !ReadParam(context, kBlackBeanSummonYParam, summon_y_)) {
      return false;
    }
    if (wz::MobInfo::Get().GetMobTemplate(boss_) == nullptr) {
      FailStart(context, std::format("Mob.wz lacks boss {}", boss_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool ReadExchange(EncounterContext& context) {
    const wz::MobTemplate& boss = *wz::MobInfo::Get().GetMobTemplate(boss_);
    for (const wz::MobSkillInfo& entry : boss.skills()) {
      const wz::MobSkillLevelData* data =
          wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
      if (data == nullptr || data->exchange_attack == 0 || data->time <= 0 ||
          data->property[kBlackBeanExchangeKey].GetInt(0) == 0) {
        continue;
      }
      const std::optional<uint8_t> lost_slot =
          FindBlackBeanSlot(boss, data->y, data->z);
      if (!lost_slot) {
        FailStart(
            context,
            std::format("boss {} has no slot for {} level {}, the "
                        "skill after its {} level {} window",
                        boss_, data->y, data->z, entry.skill, entry.level));
        return false;
      }
      exchange_.skill = entry.skill;
      exchange_.level = entry.level;
      exchange_.window = std::chrono::seconds(data->time);
      exchange_.won_skill = data->w;
      exchange_.won_level = data->x;
      exchange_.won_has_slot =
          FindBlackBeanSlot(boss, data->w, data->x).has_value();
      exchange_.warning =
          data->property[kBlackBeanScreenMessageKey].GetString();
      exchange_.won = BlackBeanScreenMessage(data->w, data->x);
      exchange_.lost = BlackBeanScreenMessage(data->y, data->z);
      exchange_.lost_slot = *lost_slot;
      for (const int32_t bomb : data->summons) {
        if (!exchange_.bombs.Contains(bomb) &&
            exchange_.bombs.TryPush(bomb) == nullptr) {
          FailStart(context,
                    std::format("{} level {} summons more than {} templates",
                                entry.skill, entry.level,
                                kBlackBeanMaxBombTemplates));
          return false;
        }
      }
      return true;
    }
    FailStart(context,
              std::format("boss {} has no timeLimitedExchange summon", boss_));
    return false;
  }

  void Announce(EncounterContext& context, const std::string_view text) const {
    if (!text.empty() && !context.MobNotice(room_, text)) {
      util::LogWarn("[Instance {}] black_bean: notice not queued",
                    context.instance_id());
    }
  }

  BlackBeanStage stage_;
  BlackBeanExchange exchange_;
  int32_t room_ = 0;
  int32_t boss_ = 0;
  int32_t summon_x_ = 0;
  int32_t summon_y_ = 0;
  ObjectId boss_mob_id_ = 0;
};

}  // namespace

LONEMS_ENCOUNTER(BlackBeanEncounter, kBlackBeanWaterPark);

}  // namespace lonems::game::field
