#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string_view>
#include <variant>

#include "game/constants/boss/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kRanmaruNormalRoom = 807300110;
constexpr int32_t kRanmaruHardRoom = 807300210;
constexpr size_t kRanmaruMaxSummons = 3;
constexpr int32_t kRanmaruReactorIdle = 0;
constexpr int32_t kRanmaruReactorLoopStart = 1;
constexpr int32_t kRanmaruReactorLoopAct = 2;
constexpr int32_t kRanmaruFireReactorStop = 3;
constexpr int64_t kRanmaruMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kRanmaruMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kRanmaruMaxCoordinate = std::numeric_limits<int16_t>::max();

constexpr EncounterParamSpec kRanmaruStartNpcParam =
    RequiredParam("startNpc", 1, kRanmaruMaxTemplateId);
constexpr EncounterParamSpec kRanmaruFirstBodyParam =
    RequiredParam("firstBody", 1, kRanmaruMaxTemplateId);
constexpr EncounterParamSpec kRanmaruLastBodyParam =
    RequiredParam("lastBody", 1, kRanmaruMaxTemplateId);
constexpr EncounterParamSpec kRanmaruSummonXParam =
    RequiredParam("summonX", kRanmaruMinCoordinate, kRanmaruMaxCoordinate);
constexpr EncounterParamSpec kRanmaruSummonYParam =
    RequiredParam("summonY", kRanmaruMinCoordinate, kRanmaruMaxCoordinate);
constexpr EncounterParamSpec kRanmaruSummonReactorParam =
    RequiredParam("summonReactor", 1, kRanmaruMaxTemplateId);
constexpr EncounterParamSpec kRanmaruFireSummonParam =
    OptionalParam("fireSummon", 0, kRanmaruMaxTemplateId, 0);
constexpr EncounterParamSpec kRanmaruFireReactorParam =
    RequiredParam("fireReactor", 1, kRanmaruMaxTemplateId);
constexpr EncounterParamSpec kRanmaruFirePillarParam =
    RequiredParam("firePillar", 1, kRanmaruMaxTemplateId);
constexpr EncounterParamSpec kRanmaruFireFirstXParam =
    RequiredParam("fireFirstX", kRanmaruMinCoordinate, kRanmaruMaxCoordinate);
constexpr EncounterParamSpec kRanmaruFireLastXParam =
    RequiredParam("fireLastX", kRanmaruMinCoordinate, kRanmaruMaxCoordinate);
constexpr EncounterParamSpec kRanmaruFireStepParam =
    RequiredParam("fireStep", 1, kRanmaruMaxCoordinate);
constexpr EncounterParamSpec kRanmaruFireYParam =
    RequiredParam("fireY", kRanmaruMinCoordinate, kRanmaruMaxCoordinate);

struct RanmaruSummonParams {
  EncounterParamSpec template_id;
  EncounterParamSpec x;
  EncounterParamSpec y;
};

constexpr std::array<RanmaruSummonParams, kRanmaruMaxSummons>
    kRanmaruSummonParams{{
        {.template_id = OptionalParam("summon1", 0, kRanmaruMaxTemplateId, 0),
         .x = RequiredParam("summon1X", kRanmaruMinCoordinate,
                            kRanmaruMaxCoordinate),
         .y = RequiredParam("summon1Y", kRanmaruMinCoordinate,
                            kRanmaruMaxCoordinate)},
        {.template_id = OptionalParam("summon2", 0, kRanmaruMaxTemplateId, 0),
         .x = RequiredParam("summon2X", kRanmaruMinCoordinate,
                            kRanmaruMaxCoordinate),
         .y = RequiredParam("summon2Y", kRanmaruMinCoordinate,
                            kRanmaruMaxCoordinate)},
        {.template_id = OptionalParam("summon3", 0, kRanmaruMaxTemplateId, 0),
         .x = RequiredParam("summon3X", kRanmaruMinCoordinate,
                            kRanmaruMaxCoordinate),
         .y = RequiredParam("summon3Y", kRanmaruMinCoordinate,
                            kRanmaruMaxCoordinate)},
    }};

struct RanmaruSummon {
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
};

struct RanmaruFireWall {
  int32_t summon = 0;
  int32_t reactor = 0;
  std::string_view reactor_name;
  int32_t pillar = 0;
  int32_t first_x = 0;
  int32_t last_x = 0;
  int32_t step = 0;
  int32_t y = 0;
};

struct RanmaruUnready {};
struct RanmaruWaiting {};
struct RanmaruFighting {
  size_t pillar_count = 0;
};
struct RanmaruCleared {};

using RanmaruStage = std::variant<RanmaruUnready, RanmaruWaiting,
                                  RanmaruFighting, RanmaruCleared>;

[[nodiscard]] const wz::FieldReactor* FindRanmaruReactor(
    const wz::FieldTemplate& room, const int32_t template_id) {
  const auto found =
      std::ranges::find(room.reactors(), template_id, &wz::FieldReactor::id);
  return found == room.reactors().end() || found->name.empty() ? nullptr
                                                               : &*found;
}

class RanmaruEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!ReadParams(context) || !PrepareRoom(context)) {
      return;
    }
    if (!context.SpawnNpc(room_, start_npc_, summon_x_, summon_y_)) {
      FailStart(context,
                std::format("the start NPC {} was not queued", start_npc_));
      return;
    }
    stage_ = RanmaruWaiting{};
    util::LogInfo(
        "[Instance {}] ranmaru: room {}, bodies {} to {}, {} summons on "
        "reactor {}, fire summon {} on reactor {}, start NPC {} waits at "
        "({}, {})",
        context.instance_id(), room_, first_body_, last_body_, summons_.size(),
        summon_reactor_, fire_.summon, fire_.reactor, start_npc_, summon_x_,
        summon_y_);
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (signal != constants::kRanmaruSummonSignal) {
      util::LogDebug("[Instance {}] ranmaru: unknown signal {}, ignored",
                     context.instance_id(), signal);
      return true;
    }
    if (!std::holds_alternative<RanmaruWaiting>(stage_)) {
      util::LogDebug(
          "[Instance {}] ranmaru: summon from {} while no start NPC waits, "
          "ignored",
          context.instance_id(), value);
      return true;
    }
    const std::optional<uint32_t> character_id =
        field_id == room_ ? SignalingUser(context, room_, value) : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] ranmaru: summon from field {} names {}, who is no "
          "living user in the room, ignored",
          context.instance_id(), field_id, value);
      return true;
    }
    if (!context.SpawnMob(room_, first_body_, summon_x_, summon_y_,
                          mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] ranmaru: first body {} not queued",
                    context.instance_id(), first_body_);
      return true;
    }
    context.RemoveNpc(room_, start_npc_);
    context.SetReactorState(room_, summon_reactor_name_,
                            kRanmaruReactorLoopStart);
    stage_ = RanmaruFighting{};
    util::LogInfo(
        "[Instance {}] ranmaru: {} started the fight, body {} at ({}, {})",
        context.instance_id(), *character_id, first_body_, summon_x_,
        summon_y_);
    return true;
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    RanmaruFighting* fighting = std::get_if<RanmaruFighting>(&stage_);
    if (fighting == nullptr || event.field_id != room_ ||
        event.state != kRanmaruReactorLoopAct ||
        event.old_state == event.state) {
      return;
    }
    if (event.template_id == summon_reactor_) {
      SummonMissing(context);
    } else if (fire_.summon != 0 && event.template_id == fire_.reactor) {
      GrowFireWall(context, *fighting);
    }
  }

  int64_t AdjustMobDamage(
      [[maybe_unused]] EncounterContext& context, const mob::Mob& mob,
      const int32_t field_id, [[maybe_unused]] const uint32_t attacker,
      const int64_t amount,
      [[maybe_unused]] const mob::MobDamageSource source) override {
    return field_id == room_ && fire_.summon != 0 &&
                   mob.template_id() == fire_.pillar
               ? 0
               : amount;
  }

  // Clear runs before the last body revives into its standing display mob
  bool AllowRevive([[maybe_unused]] EncounterContext& context,
                   [[maybe_unused]] const mob::Mob& mob,
                   [[maybe_unused]] const int32_t field_id,
                   [[maybe_unused]] const int32_t revive_id) override {
    return !std::holds_alternative<RanmaruUnready>(stage_);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!std::holds_alternative<RanmaruFighting>(stage_) || field_id != room_) {
      return;
    }
    if (fire_.summon != 0 && mob.template_id() == fire_.summon) {
      context.SetReactorState(room_, fire_.reactor_name,
                              kRanmaruFireReactorStop);
      return;
    }
    if (mob.template_id() != last_body_) {
      return;
    }
    util::LogInfo("[Instance {}] ranmaru: last body {} fell to {}, cleared",
                  context.instance_id(), last_body_, event.last_hitter);
    context.SetReactorState(room_, summon_reactor_name_, kRanmaruReactorIdle);
    util::FixedVector<EncounterLeftover, kRanmaruMaxSummons + 1> leftovers;
    for (const RanmaruSummon& summon : summons_) {
      leftovers.TryPush(EncounterLeftover{.field_id = room_,
                                          .template_id = summon.template_id,
                                          .leave = mob::MobLeaveType::kDie});
    }
    if (fire_.summon != 0) {
      context.SetReactorState(room_, fire_.reactor_name, kRanmaruReactorIdle);
      leftovers.TryPush(EncounterLeftover{.field_id = room_,
                                          .template_id = fire_.pillar,
                                          .leave = mob::MobLeaveType::kDie});
    }
    Clear(context, leftovers.span(), {});
    stage_ = RanmaruCleared{};
  }

 private:
  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    if (!ReadParam(context, kRanmaruStartNpcParam, start_npc_) ||
        !ReadParam(context, kRanmaruFirstBodyParam, first_body_) ||
        !ReadParam(context, kRanmaruLastBodyParam, last_body_) ||
        !ReadParam(context, kRanmaruSummonXParam, summon_x_) ||
        !ReadParam(context, kRanmaruSummonYParam, summon_y_) ||
        !ReadParam(context, kRanmaruSummonReactorParam, summon_reactor_) ||
        !ReadParam(context, kRanmaruFireSummonParam, fire_.summon)) {
      return false;
    }
    for (const RanmaruSummonParams& params : kRanmaruSummonParams) {
      RanmaruSummon summon;
      if (!ReadParam(context, params.template_id, summon.template_id)) {
        return false;
      }
      if (summon.template_id == 0) {
        continue;
      }
      if (!ReadParam(context, params.x, summon.x) ||
          !ReadParam(context, params.y, summon.y)) {
        return false;
      }
      summons_.TryPush(summon);
    }
    return fire_.summon == 0 ||
           (ReadParam(context, kRanmaruFireReactorParam, fire_.reactor) &&
            ReadParam(context, kRanmaruFirePillarParam, fire_.pillar) &&
            ReadParam(context, kRanmaruFireFirstXParam, fire_.first_x) &&
            ReadParam(context, kRanmaruFireLastXParam, fire_.last_x) &&
            ReadParam(context, kRanmaruFireStepParam, fire_.step) &&
            ReadParam(context, kRanmaruFireYParam, fire_.y));
  }

  [[nodiscard]] bool PrepareRoom(EncounterContext& context) {
    room_ = context.entry_field_id();
    const wz::FieldTemplate* room = wz::FieldInfo::Get().GetField(room_);
    if (room == nullptr || !IsInstanceField(context, room_)) {
      FailStart(
          context,
          std::format("the entry field {} is no listed Map.wz field", room_));
      return false;
    }
    if (wz::NpcInfo::Get().GetNpcTemplate(start_npc_) == nullptr) {
      FailStart(context, std::format("Npc.wz lacks start NPC {}", start_npc_));
      return false;
    }
    return PrepareMobs(context) && PrepareReactors(context, *room);
  }

  [[nodiscard]] bool PrepareMobs(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    if (mobs.GetMobTemplate(first_body_) == nullptr ||
        mobs.GetMobTemplate(last_body_) == nullptr) {
      FailStart(context, std::format("Mob.wz lacks body {} or {}", first_body_,
                                     last_body_));
      return false;
    }
    if (summons_.empty()) {
      FailStart(context, "the event lists no summon");
      return false;
    }
    for (const RanmaruSummon& summon : summons_) {
      if (mobs.GetMobTemplate(summon.template_id) == nullptr) {
        FailStart(context,
                  std::format("Mob.wz lacks summon {}", summon.template_id));
        return false;
      }
    }
    if (fire_.summon == 0) {
      return true;
    }
    if (!summons_.Contains(fire_.summon, &RanmaruSummon::template_id) ||
        mobs.GetMobTemplate(fire_.pillar) == nullptr ||
        fire_.last_x > fire_.first_x) {
      FailStart(
          context,
          std::format("fire summon {} is no listed summon, Mob.wz lacks "
                      "pillar {}, or the wall runs from {} to {}",
                      fire_.summon, fire_.pillar, fire_.first_x, fire_.last_x));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareReactors(EncounterContext& context,
                                     const wz::FieldTemplate& room) {
    const wz::FieldReactor* summon = FindRanmaruReactor(room, summon_reactor_);
    if (summon == nullptr) {
      FailStart(context, std::format("room {} has no named reactor {}", room_,
                                     summon_reactor_));
      return false;
    }
    summon_reactor_name_ = summon->name;
    if (fire_.summon == 0) {
      return true;
    }
    const wz::FieldReactor* fire = FindRanmaruReactor(room, fire_.reactor);
    if (fire == nullptr) {
      FailStart(context, std::format("room {} has no named reactor {}", room_,
                                     fire_.reactor));
      return false;
    }
    fire_.reactor_name = fire->name;
    return true;
  }

  void SummonMissing(EncounterContext& context) const {
    for (const RanmaruSummon& summon : summons_) {
      if (context.CountMobs(room_, summon.template_id) != 0) {
        continue;
      }
      if (!context.SpawnMob(room_, summon.template_id, summon.x, summon.y,
                            mob::MobAppearType::kNormal)) {
        util::LogWarn("[Instance {}] ranmaru: summon {} not queued",
                      context.instance_id(), summon.template_id);
        return;
      }
      if (summon.template_id == fire_.summon) {
        context.SetReactorState(room_, fire_.reactor_name,
                                kRanmaruReactorLoopStart);
      }
      util::LogDebug("[Instance {}] ranmaru: summoned {} at ({}, {})",
                     context.instance_id(), summon.template_id, summon.x,
                     summon.y);
      return;
    }
  }

  void GrowFireWall(EncounterContext& context,
                    RanmaruFighting& fighting) const {
    if (fighting.pillar_count >= constants::kRanmaruMaxFirePillars ||
        context.CountMobs(room_, fire_.summon) == 0) {
      return;
    }
    const int32_t x =
        fire_.first_x -
        (static_cast<int32_t>(fighting.pillar_count) * fire_.step);
    if (x < fire_.last_x) {
      return;
    }
    if (!context.SpawnMob(room_, fire_.pillar, x, fire_.y,
                          mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] ranmaru: pillar {} not queued",
                    context.instance_id(), fire_.pillar);
      return;
    }
    ++fighting.pillar_count;
    util::LogDebug("[Instance {}] ranmaru: pillar {} of the wall at x {}",
                   context.instance_id(), fighting.pillar_count, x);
  }

  RanmaruStage stage_;
  int32_t room_ = 0;
  int32_t start_npc_ = 0;
  int32_t first_body_ = 0;
  int32_t last_body_ = 0;
  int32_t summon_x_ = 0;
  int32_t summon_y_ = 0;
  int32_t summon_reactor_ = 0;
  std::string_view summon_reactor_name_;
  RanmaruFireWall fire_;
  util::FixedVector<RanmaruSummon, kRanmaruMaxSummons> summons_;
};

}  // namespace

LONEMS_ENCOUNTER(RanmaruEncounter, kRanmaruNormalRoom, kRanmaruHardRoom);

}  // namespace lonems::game::field
