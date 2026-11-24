#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/reactor_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kVonBonNormalGarden = 105200100;
constexpr int32_t kVonBonChaosGarden = 105200500;
constexpr size_t kVonBonMaxCracks = 9;
constexpr size_t kMaxVonBonZones = 8;
constexpr int64_t kVonBonMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kVonBonMaxMobSkillLevel = std::numeric_limits<uint8_t>::max();
constexpr int64_t kVonBonMinClockSeconds = 60;
constexpr int64_t kVonBonMaxClockSeconds = 3600;
constexpr int64_t kVonBonMaxPhaseMs = 600'000;
constexpr int64_t kVonBonMaxZoneDistance = 4000;
constexpr int64_t kVonBonMinWeatherMs = 1000;
constexpr int64_t kVonBonMaxWeatherMs = 60'000;
constexpr int64_t kVonBonMinTickMs = 100;
constexpr int64_t kVonBonMaxTickMs = 5000;
constexpr int64_t kVonBonDefaultCollapseLevel = 1;
constexpr int64_t kVonBonDefaultTickMs = 500;
constexpr int64_t kVonBonFromWz = 0;
constexpr int64_t kVonBonMaxZoneStepSeconds = 600;
constexpr int64_t kVonBonMinZoneStepMs = 100;
constexpr int64_t kVonBonMaxZoneStepMs = 60'000;
constexpr int64_t kVonBonDefaultZoneStepMs = 1000;
constexpr int32_t kVonBonNoScriptedTeleport = 0;
constexpr int64_t kVonBonNoHpFloor = 0;
constexpr int64_t kVonBonFullHp = mob::kFullMobSkillHpWindow;
constexpr int32_t kVonBonNoCollapse = 0;
constexpr int32_t kVonBonTornadoTeleportLevel = 11;
constexpr int32_t kVonBonReturnTeleportLevel = 1;
constexpr int32_t kVonBonAddTimeZoneLevel = 1;
constexpr int32_t kVonBonRemoveTimeZoneLevel = 2;
constexpr size_t kVonBonWindowedSkills = 4;
constexpr int32_t kVonBonCrackShownState = 0;
constexpr uint8_t kVonBonCollapseDeathEffect = 1;
constexpr int32_t kVonBonCollapseStunValue = 1;
constexpr std::chrono::milliseconds kVonBonRetryDelay{1000};
constexpr std::chrono::milliseconds kVonBonZoneNoticeGap{3000};
constexpr std::chrono::milliseconds kVonBonCommandWait =
    constants::kMobSkillCommandTimeout + std::chrono::seconds(1);

constexpr std::string_view kVonBonStartPortalName = "sp";
constexpr std::string_view kVonBonCastAfterActionPrefix = "skillAfter";
constexpr std::string_view kVonBonSkillFailAction = "skillFail";
constexpr std::string_view kVonBonRepeatFrameTimeKey = "repeatFrameTime";
constexpr std::string_view kVonBonRangeGapKey = "rangeGap";
constexpr std::string_view kVonBonScreenMessageKey = "broadCastScreenMsg";
constexpr std::string_view kVonBonLayerObjects = "obj";
constexpr std::string_view kVonBonObjectName = "name";
constexpr std::string_view kVonBonSummonText =
    "Summon Von Bon in the Dimensional Schism.";

constexpr std::array<std::string_view, kVonBonMaxCracks> kVonBonCrackGates = {
    "Pt01gate", "Pt02gate", "Pt03gate", "Pt04gate", "Pt05gate",
    "Pt06gate", "Pt07gate", "Pt08gate", "Pt09gate"};
constexpr std::array<std::string_view, kVonBonMaxCracks> kVonBonCrackPortals =
    {"Pt01", "Pt02", "Pt03", "Pt04", "Pt05", "Pt06", "Pt07", "Pt08", "Pt09"};

constexpr EncounterParamSpec MakeVonBonTemplateParam(
    const std::string_view key) {
  return RequiredParam(key, 1, kVonBonMaxTemplateId);
}

constexpr EncounterParamSpec MakeVonBonPhaseParam(const std::string_view key,
                                                  const int64_t fallback) {
  return OptionalParam(key, 0, kVonBonMaxPhaseMs, fallback);
}

constexpr EncounterParamSpec kVonBonGardenParam =
    MakeVonBonTemplateParam("garden");
constexpr EncounterParamSpec kVonBonCrevasseParam =
    MakeVonBonTemplateParam("crevasse");
constexpr EncounterParamSpec kVonBonRealmParam =
    MakeVonBonTemplateParam("realm");
constexpr EncounterParamSpec kVonBonBossParam = MakeVonBonTemplateParam("boss");
constexpr EncounterParamSpec kVonBonSpiritParam =
    MakeVonBonTemplateParam("spirit");
constexpr EncounterParamSpec kVonBonReactorParam =
    MakeVonBonTemplateParam("reactor");
constexpr EncounterParamSpec kVonBonWeatherItemParam =
    MakeVonBonTemplateParam("weatherItem");
constexpr EncounterParamSpec kVonBonClockSecondsParam = RequiredParam(
    "clockSeconds", kVonBonMinClockSeconds, kVonBonMaxClockSeconds);
constexpr EncounterParamSpec kVonBonWeatherMsParam =
    RequiredParam("weatherMs", kVonBonMinWeatherMs, kVonBonMaxWeatherMs);
constexpr EncounterParamSpec kVonBonCollapseLevelParam =
    OptionalParam("collapseLevel", 1, kVonBonMaxMobSkillLevel,
                  kVonBonDefaultCollapseLevel);
constexpr EncounterParamSpec kVonBonCollapseMsParam =
    MakeVonBonPhaseParam("collapseMs", kVonBonFromWz);
constexpr EncounterParamSpec kVonBonFailStunMsParam =
    MakeVonBonPhaseParam("failStunMs", kVonBonFromWz);
constexpr EncounterParamSpec kVonBonFirstCollapseParam =
    MakeVonBonPhaseParam("collapseFirstDelayMs", kVonBonFromWz);
constexpr EncounterParamSpec kVonBonCrackCountParam =
    OptionalParam("crackCount", 1, static_cast<int64_t>(kVonBonMaxCracks),
                  static_cast<int64_t>(kVonBonMaxCracks));
constexpr EncounterParamSpec kVonBonZoneMinDistanceParam = OptionalParam(
    "zoneMinDistance", 0, kVonBonMaxZoneDistance, kVonBonFromWz);
constexpr EncounterParamSpec kVonBonZoneStepSecondsParam = OptionalParam(
    "zoneStepSeconds", 0, kVonBonMaxZoneStepSeconds, kVonBonFromWz);
constexpr EncounterParamSpec kVonBonZoneStepMsParam =
    OptionalParam("zoneStepMs", kVonBonMinZoneStepMs, kVonBonMaxZoneStepMs,
                  kVonBonDefaultZoneStepMs);
constexpr EncounterParamSpec kVonBonScriptedTeleportParam =
    OptionalParam("scriptedTeleportLevel", 0, kVonBonMaxMobSkillLevel,
                  kVonBonNoScriptedTeleport);
constexpr EncounterParamSpec MakeVonBonHpFloorParam(
    const std::string_view key) {
  return OptionalParam(key, kVonBonNoHpFloor, kVonBonFullHp - 1,
                       kVonBonNoHpFloor);
}

constexpr EncounterParamSpec MakeVonBonHpCeilingParam(
    const std::string_view key, const int64_t low) {
  return OptionalParam(key, low, kVonBonFullHp, kVonBonFullHp);
}

constexpr EncounterParamSpec kVonBonTornadoTeleportMaxHpParam =
    MakeVonBonHpCeilingParam("tornadoTeleportMaxHp", 1);
constexpr EncounterParamSpec kVonBonReturnTeleportMinHpParam =
    MakeVonBonHpFloorParam("returnTeleportMinHp");
constexpr EncounterParamSpec kVonBonReturnTeleportMaxHpParam =
    MakeVonBonHpCeilingParam("returnTeleportMaxHp", 1);
constexpr EncounterParamSpec kVonBonZoneMinHpParam =
    MakeVonBonHpFloorParam("zoneMinHp");
constexpr EncounterParamSpec kVonBonCollapseMinHpParam =
    MakeVonBonHpFloorParam("collapseMinHp");
constexpr EncounterParamSpec kVonBonCollapseMaxHpParam =
    MakeVonBonHpCeilingParam("collapseMaxHp", kVonBonNoCollapse);
constexpr EncounterParamSpec kVonBonScriptedTeleportMinHpParam =
    MakeVonBonHpFloorParam("scriptedTeleportMinHp");
constexpr EncounterParamSpec kVonBonTickParam = OptionalParam(
    "tickMs", kVonBonMinTickMs, kVonBonMaxTickMs, kVonBonDefaultTickMs);

enum class VonBonPhase : uint8_t {
  kWaiting,
  kSummoning,
  kFighting,
  kCasting,
  kStunned,
};

[[nodiscard]] std::string_view VonBonPhaseName(const VonBonPhase phase) {
  switch (phase) {
    case VonBonPhase::kWaiting:
      return "waiting";
    case VonBonPhase::kSummoning:
      return "summoning";
    case VonBonPhase::kFighting:
      return "fighting";
    case VonBonPhase::kCasting:
      return "casting";
    case VonBonPhase::kStunned:
      return "stunned";
  }
  return "unknown";
}

[[nodiscard]] const wz::FieldReactor* FindVonBonStatuePlacement(
    const wz::FieldTemplate& crevasse, const int32_t reactor) {
  const std::span<const wz::FieldReactor> reactors = crevasse.reactors();
  const auto found =
      std::ranges::find(reactors, reactor, &wz::FieldReactor::id);
  return found != reactors.end() ? &*found : nullptr;
}

[[nodiscard]] bool VonBonFieldHasObject(const wz::FieldTemplate& field,
                                        const std::string_view name) {
  for (const wz::WzProperty layer : field.property()) {
    const wz::WzProperty objects = layer[kVonBonLayerObjects];
    if (!objects) {
      continue;
    }
    for (const wz::WzProperty object : objects) {
      if (object[kVonBonObjectName].GetString() == name) {
        return true;
      }
    }
  }
  return false;
}

[[nodiscard]] std::optional<uint8_t> FindVonBonSkillSlot(
    const wz::MobTemplate& mob, const int32_t skill, const int32_t level) {
  const std::span<const wz::MobSkillInfo> skills = mob.skills();
  const auto entry = std::ranges::find_if(
      skills, [skill, level](const wz::MobSkillInfo& info) {
        return info.skill == skill && info.level == level;
      });
  if (entry == skills.end()) {
    return std::nullopt;
  }
  const auto slot = static_cast<size_t>(entry - skills.begin());
  if (slot >= constants::kMaxMobSkillSlots || !std::in_range<uint8_t>(slot)) {
    return std::nullopt;
  }
  return static_cast<uint8_t>(slot);
}

[[nodiscard]] int32_t VonBonActionRepeatMs(const wz::MobTemplate& mob,
                                           const std::string_view action) {
  return mob.property()[action].GetInt(kVonBonRepeatFrameTimeKey, 0);
}

[[nodiscard]] bool VonBonAreaHolds(const EncounterAreaView& zone,
                                   const int32_t x, const int32_t y) {
  return x >= zone.left && x <= zone.right && y >= zone.top &&
         y <= zone.bottom;
}

[[nodiscard]] bool VonBonZoneIsDrawn(const EncounterAreaView& zone,
                                     const FieldClock::time_point now) {
  return now >= zone.starts && now < zone.expires;
}

[[nodiscard]] FieldClock::time_point NextVonBonZoneStep(
    const FieldClock::time_point last_due,
    const FieldClock::duration period, const FieldClock::time_point now) {
  return last_due + period > now ? last_due + period : now + period;
}

enum class VonBonZoneSpot : uint8_t {
  kFreeClearOfBoss,
  kFreeOverBoss,
  kOverlapClearOfBoss,
  kOverlapOverBoss,
  kTaken,
};

[[nodiscard]] VonBonZoneSpot RateVonBonZoneSpot(
    const std::span<const EncounterAreaView> live, const FieldPoint point,
    const bool covers_boss) {
  bool overlaps = false;
  for (const EncounterAreaView& zone : live) {
    if (zone.x == point.x && zone.y == point.y) {
      return VonBonZoneSpot::kTaken;
    }
    overlaps = overlaps || VonBonAreaHolds(zone, point.x, point.y);
  }
  if (overlaps) {
    return covers_boss ? VonBonZoneSpot::kOverlapOverBoss
                       : VonBonZoneSpot::kOverlapClearOfBoss;
  }
  return covers_boss ? VonBonZoneSpot::kFreeOverBoss
                     : VonBonZoneSpot::kFreeClearOfBoss;
}

[[nodiscard]] int64_t VonBonDistanceSquared(const int32_t from_x,
                                            const int32_t from_y,
                                            const int32_t to_x,
                                            const int32_t to_y) {
  const int64_t dx = int64_t{to_x} - from_x;
  const int64_t dy = int64_t{to_y} - from_y;
  return (dx * dx) + (dy * dy);
}

[[nodiscard]] bool VonBonZoneRectHolds(const wz::MobSkillLevelData& level,
                                       const wz::MobTeleportPoint& point,
                                       const int32_t x, const int32_t y) {
  return x >= point.x + level.lt.x && x <= point.x + level.rb.x &&
         y >= point.y + level.lt.y && y <= point.y + level.rb.y;
}

[[nodiscard]] const wz::MobSkillLevelData* FindVonBonTimeZoneLevel(
    const int32_t level) {
  return wz::SkillInfo::Get().GetMobSkillLevelData(
      mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone), level);
}

[[nodiscard]] mob::MobSkillHpWindow MakeVonBonHpWindow(const int32_t above,
                                                     const int32_t at_most) {
  return mob::MobSkillHpWindow{
      .above_percent = static_cast<uint8_t>(above),
      .at_most_percent = static_cast<uint8_t>(at_most)};
}

[[nodiscard]] bool VonBonHpWindowHolds(const mob::MobSkillHpWindow& window,
                                       const mob::MobView& boss) {
  return window.Holds(boss.hp, boss.max_hp);
}

struct VonBonSkillHpWindow {
  int32_t skill_id = 0;
  int32_t level = 0;
  mob::MobSkillHpWindow window;
};

struct VonBonZoneStep {
  ObjectId zone_id = 0;
  FieldClock::time_point next_step;
};

class VonBonEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    util::LogInfo(
        "[Instance {}] von_bon: garden {}, crevasse {}, realm {}, boss {} "
        "rises at ({}, {}) from statue {}, spirit {} at ({}, {}), clock cap {} "
        "s, collapse {}/{} slot {} every {} ms (window {} ms, stun {} ms, "
        "first after {} ms), one of {} cracks, zone gap {}, zone step {} every "
        "{} ms, scripted teleport {}",
        context.instance_id(), garden_, crevasse_, realm_, boss_template_,
        statue_x_, statue_floor_y_, reactor_, spirit_template_, spirit_x_,
        spirit_y_, clock_seconds_,
        mob::MobSkillIdValue(mob::MobSkillId::kSpaceTimeCollapse),
        collapse_level_, collapse_slot_, collapse_interval_.count(),
        collapse_window_.count(), fail_stun_.count(),
        first_collapse_delay_.count(), crack_count_,
        zone_min_distance_ != 0 ? std::to_string(zone_min_distance_)
                                : std::string("rangeGap"),
        zone_step_seconds_ != 0 ? std::format("{} s", zone_step_seconds_)
                                : std::string("WZ x"),
        zone_step_period_.count(),
        teleport_level_ != kVonBonNoScriptedTeleport
            ? std::format("{}/{} slot {} every {} ms",
                          mob::MobSkillIdValue(mob::MobSkillId::kTeleport),
                          teleport_level_, teleport_slot_,
                          teleport_interval_.count())
            : std::string("off"));
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running()) {
      return;
    }
    const FieldClock::time_point now = context.now();
    switch (phase_) {
      case VonBonPhase::kWaiting:
        break;
      case VonBonPhase::kSummoning:
        if (now >= summon_retry_at_) {
          Summon(context, now);
        }
        break;
      case VonBonPhase::kFighting:
        UpdateFighting(context, now);
        break;
      case VonBonPhase::kCasting:
        if (now >= window_end_) {
          FailCollapse(context);
        }
        break;
      case VonBonPhase::kStunned:
        if (now >= stun_end_) {
          phase_ = VonBonPhase::kFighting;
          util::LogInfo("[Instance {}] von_bon: the stun ended, next collapse "
                        "in {} ms",
                        context.instance_id(),
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            next_collapse_ - now)
                            .count());
        }
        break;
    }
    if (running()) {
      CheckTimeZones(context, now);
      SendOwedZoneNotice(context, now);
    }
    ScheduleWake(now);
  }

  void OnUserEnter(EncounterContext& context, const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || !running()) {
      return;
    }
    if (field_id == crevasse_) {
      SendSummonWeather(context);
      return;
    }
    if (field_id != realm_) {
      return;
    }
    if (phase_ == VonBonPhase::kCasting) {
      SpawnSpirit(context);
      return;
    }
    if (!context.WarpUsers(character_id, crevasse_, crevasse_portal_, true,
                           true)) {
      util::LogWarn("[Instance {}] von_bon: return of {} from the closed realm "
                    "{} not queued",
                    context.instance_id(), character_id, realm_);
      return;
    }
    util::LogInfo("[Instance {}] von_bon: {} reached realm {} while {}, sent "
                  "back to crevasse {}",
                  context.instance_id(), character_id, realm_,
                  VonBonPhaseName(phase_), crevasse_);
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running()) {
      return;
    }
    if (field_id == crevasse_ && mob.template_id() == boss_template_ &&
        boss_mob_id_ == 0 && phase_ != VonBonPhase::kWaiting) {
      boss_mob_id_ = mob.object_id();
      WindowBossSkills(context);
      util::LogInfo("[Instance {}] von_bon: boss {} is object {} in crevasse "
                    "{}",
                    context.instance_id(), boss_template_, boss_mob_id_,
                    crevasse_);
      return;
    }
    if (field_id == realm_ && mob.template_id() == spirit_template_ &&
        phase_ == VonBonPhase::kCasting && spirit_mob_id_ == 0) {
      spirit_mob_id_ = mob.object_id();
      util::LogInfo("[Instance {}] von_bon: spirit {} is object {} in realm "
                    "{}",
                    context.instance_id(), spirit_template_, spirit_mob_id_,
                    realm_);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (IsLiveBoss(mob, field_id)) {
      ClearCrevasse(context, event);
      return;
    }
    if (IsCastingSpirit(mob, field_id)) {
      SucceedCollapse(context, event);
    }
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (signal == constants::kVonBonSummonSignal) {
      if (ready_ && running()) {
        OnSummonRequest(context, field_id, value);
      }
      return true;
    }
    if (signal == constants::kVonBonEnterRealmSignal) {
      return ready_ && running() &&
             OnEnterRealmRequest(context, field_id, value);
    }
    util::LogDebug("[Instance {}] von_bon: unknown signal {}, refused",
                   context.instance_id(), signal);
    return false;
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (!ready_ || !running() || phase_ != VonBonPhase::kWaiting ||
        event.field_id != crevasse_ || event.template_id != reactor_ ||
        !event.destroyed || event.character_id == 0) {
      return;
    }
    OnSummonRequest(context, crevasse_, event.character_id);
  }

  void OnMobSkillUsed(EncounterContext& context, const mob::Mob& caster,
                      const int32_t field_id, const int32_t skill,
                      const int32_t level) override {
    if (!IsLiveBoss(caster, field_id)) {
      return;
    }
    if (skill == mob::MobSkillIdValue(mob::MobSkillId::kSpaceTimeCollapse) &&
        level == collapse_level_) {
      OpenCollapse(context);
    } else if (skill == mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone)) {
      AnnounceTimeZone(context, level);
    } else if (teleport_level_ != kVonBonNoScriptedTeleport &&
               skill == mob::MobSkillIdValue(mob::MobSkillId::kTeleport)) {
      ShareTeleportTimer(context, level);
    }
  }

  std::optional<FieldPoint> PlaceTimeZone(EncounterContext& context,
                                          const mob::Mob& caster,
                                          const int32_t field_id,
                                          const int32_t level) override {
    if (!IsLiveBoss(caster, field_id)) {
      return std::nullopt;
    }
    const wz::MobSkillLevelData* data = FindVonBonTimeZoneLevel(level);
    if (data == nullptr) {
      return std::nullopt;
    }
    const int32_t gap =
        std::max(data->property.GetInt(kVonBonRangeGapKey, 0), 0);
    const int32_t min_distance =
        zone_min_distance_ != 0 ? zone_min_distance_ : gap;
    const int32_t boss_x = caster.x();
    const int32_t boss_y = caster.y();
    std::array<EncounterAreaView, kMaxVonBonZones> zones{};
    const size_t zone_count = context.FindAffectedAreas(
        crevasse_, mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone), zones);
    const std::span<const EncounterAreaView> live =
        std::span<const EncounterAreaView>(zones).first(zone_count);
    std::array<FieldPoint, wz::kMaxMobTeleportPoints> best{};
    size_t best_count = 0;
    VonBonZoneSpot best_spot = VonBonZoneSpot::kTaken;
    for (const wz::MobTeleportPoint& point :
         crevasse_template_->mob_teleport_points()) {
      if (std::abs(point.x - boss_x) < min_distance) {
        continue;
      }
      const FieldPoint candidate{.x = point.x, .y = point.y};
      const VonBonZoneSpot spot = RateVonBonZoneSpot(
          live, candidate, VonBonZoneRectHolds(*data, point, boss_x, boss_y));
      if (spot == VonBonZoneSpot::kTaken || spot > best_spot) {
        continue;
      }
      if (spot < best_spot) {
        best_spot = spot;
        best_count = 0;
      }
      if (best_count < best.size()) {
        best[best_count++] = candidate;
      }
    }
    if (best_count != 0) {
      const FieldPoint picked = PickZonePoint(
          context, std::span<const FieldPoint>(best).first(best_count));
      util::LogDebug("[Instance {}] von_bon: clock {}/{} placed at ({}, {}), "
                     "boss at ({}, {}), {} live clocks",
                     context.instance_id(),
                     mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone),
                     level, picked.x, picked.y, boss_x, boss_y, live.size());
      return picked;
    }
    const std::optional<FieldBounds> bounds = context.GetFieldBounds(crevasse_);
    const int32_t centre =
        bounds ? bounds->left + ((bounds->right - bounds->left) / 2) : boss_x;
    const int32_t toward_centre = boss_x < centre ? gap : -gap;
    const auto inside_field = [&bounds](const int32_t x) {
      return bounds ? std::clamp(x, bounds->left, bounds->right) : x;
    };
    const std::array<FieldPoint, 2> offsets = {
        FieldPoint{.x = inside_field(boss_x + toward_centre), .y = boss_y},
        FieldPoint{.x = inside_field(boss_x - toward_centre), .y = boss_y}};
    for (const FieldPoint offset : offsets) {
      if (RateVonBonZoneSpot(live, offset, false) != VonBonZoneSpot::kTaken) {
        util::LogDebug("[Instance {}] von_bon: no free mobTeleport point {} "
                       "px from the boss at ({}, {}), clock {}/{} offset to "
                       "({}, {})",
                       context.instance_id(), min_distance, boss_x, boss_y,
                       mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone),
                       level, offset.x, offset.y);
        return offset;
      }
    }
    util::LogDebug("[Instance {}] von_bon: every spot for clock {}/{} holds a "
                   "live clock, cast at the boss",
                   context.instance_id(),
                   mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone), level);
    return std::nullopt;
  }

  void OnTimerGaugeTimeout(EncounterContext& context,
                           const uint32_t character_id,
                           const int32_t field_id) override {
    util::LogDebug("[Instance {}] von_bon: {} saw the collapse gauge run out "
                   "in field {} while {}",
                   context.instance_id(), character_id, field_id,
                   VonBonPhaseName(phase_));
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    ClearWake();
    if (!ready_) {
      return;
    }
    if (phase_ == VonBonPhase::kCasting) {
      CloseCollapseGauges(context);
    }
    if (context.CountMobs(realm_, spirit_template_) != 0) {
      context.RemoveMobs(realm_, spirit_template_, mob::MobLeaveType::kRemove);
    }
    ForgetCracks(context);
    RecallRealmUsers(context);
    util::LogInfo("[Instance {}] von_bon: the run ended uncleared while {}",
                  context.instance_id(), VonBonPhaseName(phase_));
  }

 private:
  [[nodiscard]] bool IsLiveBoss(const mob::Mob& mob,
                                const int32_t field_id) const {
    return ready_ && running() && field_id == crevasse_ && boss_mob_id_ != 0 &&
           mob.object_id() == boss_mob_id_;
  }

  [[nodiscard]] bool IsCastingSpirit(const mob::Mob& mob,
                                     const int32_t field_id) const {
    return ready_ && running() && phase_ == VonBonPhase::kCasting &&
           field_id == realm_ && mob.template_id() == spirit_template_ &&
           (spirit_mob_id_ == 0 || mob.object_id() == spirit_mob_id_);
  }

  [[nodiscard]] static FieldPoint PickZonePoint(
      const EncounterContext& context,
      const std::span<const FieldPoint> candidates) {
    util::Rng* rng = context.rng();
    if (rng == nullptr || candidates.size() == 1) {
      return candidates.front();
    }
    const int32_t index =
        rng->NextInt(0, static_cast<int32_t>(candidates.size()) - 1);
    return candidates[static_cast<size_t>(index)];
  }

  void ScheduleWake(const FieldClock::time_point now) {
    if (!running()) {
      ClearWake();
      return;
    }
    if (phase_ == VonBonPhase::kWaiting) {
      return;
    }
    if (phase_ == VonBonPhase::kSummoning) {
      WakeAt(summon_retry_at_);
      return;
    }
    WakeAt(now + tick_);
    if (phase_ == VonBonPhase::kCasting) {
      WakeAt(window_end_);
    } else if (phase_ == VonBonPhase::kStunned) {
      WakeAt(stun_end_);
    } else if (collapses_ && next_collapse_ > now) {
      WakeAt(next_collapse_);
    }
  }

  void SendSummonWeather(EncounterContext& context) {
    if (phase_ != VonBonPhase::kWaiting || summon_weather_sent_) {
      return;
    }
    if (!context.BlowWeather(crevasse_, weather_item_, kVonBonSummonText,
                             weather_ms_)) {
      util::LogWarn("[Instance {}] von_bon: summon line not queued",
                    context.instance_id());
      return;
    }
    summon_weather_sent_ = true;
  }

  void OnSummonRequest(EncounterContext& context, const int32_t field_id,
                       const int64_t value) {
    const std::optional<uint32_t> character_id =
        field_id == crevasse_ ? SignalingUser(context, crevasse_, value)
                              : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] von_bon: summon from field {} names {}, who is no "
          "living user in the crevasse, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (phase_ != VonBonPhase::kWaiting) {
      util::LogDebug("[Instance {}] von_bon: {} woke the statue again while "
                     "{}, ignored",
                     context.instance_id(), *character_id,
                     VonBonPhaseName(phase_));
      return;
    }
    util::LogInfo("[Instance {}] von_bon: {} woke statue {} in crevasse {}",
                  context.instance_id(), *character_id, reactor_, crevasse_);
    Summon(context, context.now());
  }

  void Summon(EncounterContext& context, const FieldClock::time_point now) {
    if (!context.SpawnMob(crevasse_, boss_template_, statue_x_,
                          statue_floor_y_, mob::MobAppearType::kRegen)) {
      phase_ = VonBonPhase::kSummoning;
      summon_retry_at_ = now + kVonBonRetryDelay;
      WakeAt(summon_retry_at_);
      util::LogWarn("[Instance {}] von_bon: boss {} not queued, retried",
                    context.instance_id(), boss_template_);
      return;
    }
    phase_ = VonBonPhase::kFighting;
    next_collapse_ = now + first_collapse_delay_;
    next_teleport_ = now + teleport_interval_;
    WakeAt(now + tick_);
    util::LogInfo("[Instance {}] von_bon: boss {} rises at ({}, {}), clock "
                  "cap {} s, first collapse in {} ms",
                  context.instance_id(), boss_template_, statue_x_,
                  statue_floor_y_, clock_seconds_,
                  first_collapse_delay_.count());
  }

  [[nodiscard]] bool OnEnterRealmRequest(EncounterContext& context,
                                         const int32_t field_id,
                                         const int64_t value) {
    const int64_t crack_number =
        value > 0 ? value / constants::kEncounterSignalDetailUnit : 0;
    const std::optional<uint32_t> character_id =
        field_id == crevasse_ && value > 0
            ? SignalingUser(context, crevasse_,
                            value % constants::kEncounterSignalDetailUnit)
            : std::nullopt;
    if (!character_id || phase_ != VonBonPhase::kCasting) {
      util::LogDebug("[Instance {}] von_bon: realm entry from field {} by {} "
                     "refused while {}",
                     context.instance_id(), field_id, value,
                     VonBonPhaseName(phase_));
      return false;
    }
    if (!open_crack_ ||
        crack_number != static_cast<int64_t>(*open_crack_) + 1) {
      util::LogDebug("[Instance {}] von_bon: {} used crack {}, not the open "
                     "crack {}",
                     context.instance_id(), *character_id, crack_number,
                     open_crack_ ? kVonBonCrackPortals[*open_crack_]
                                 : std::string_view("none"));
      return false;
    }
    if (!context.WarpUsers(*character_id, realm_, realm_portal_, true, true)) {
      util::LogWarn("[Instance {}] von_bon: realm entry of {} not queued",
                    context.instance_id(), *character_id);
      return false;
    }
    util::LogInfo("[Instance {}] von_bon: {} enters realm {} through crack {}",
                  context.instance_id(), *character_id, realm_,
                  kVonBonCrackPortals[*open_crack_]);
    return true;
  }

  void UpdateFighting(EncounterContext& context,
                      const FieldClock::time_point now) {
    if (boss_mob_id_ == 0) {
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(crevasse_, boss_mob_id_);
    if (!boss || !boss->alive) {
      return;
    }
    if (collapses_ && now >= next_collapse_ &&
        VonBonHpWindowHolds(collapse_hp_, *boss)) {
      CommandCollapse(context, *boss, now);
      return;
    }
    if (teleport_level_ != kVonBonNoScriptedTeleport &&
        now >= next_teleport_ &&
        VonBonHpWindowHolds(scripted_teleport_hp_, *boss)) {
      CommandScriptedTeleport(context, *boss, now);
    }
  }

  [[nodiscard]] static bool MayCommand(const mob::MobView& boss) {
    return !boss.skill_pending && boss.controller != 0 && !boss.cast_disabled;
  }

  void CommandCollapse(EncounterContext& context, const mob::MobView& boss,
                       const FieldClock::time_point now) {
    if (!MayCommand(boss)) {
      next_collapse_ = now + kVonBonRetryDelay;
      return;
    }
    const mob::CommandSkillAction command{.slot = collapse_slot_,
                                          .scripted = true};
    if (!context.RunMobAction(crevasse_, boss_mob_id_, command)) {
      util::LogWarn("[Instance {}] von_bon: collapse command not queued",
                    context.instance_id());
      next_collapse_ = now + kVonBonRetryDelay;
      return;
    }
    next_collapse_ = now + std::min(kVonBonCommandWait, collapse_interval_);
    util::LogInfo("[Instance {}] von_bon: collapse {}/{} commanded on "
                  "controller {} at {}% HP",
                  context.instance_id(),
                  mob::MobSkillIdValue(mob::MobSkillId::kSpaceTimeCollapse),
                  collapse_level_, boss.controller, boss.hp_percent);
  }

  void CommandScriptedTeleport(EncounterContext& context,
                               const mob::MobView& boss,
                               const FieldClock::time_point now) {
    if (!MayCommand(boss)) {
      next_teleport_ = now + kVonBonRetryDelay;
      return;
    }
    const mob::CommandSkillAction command{.slot = teleport_slot_,
                                          .scripted = true};
    if (!context.RunMobAction(crevasse_, boss_mob_id_, command)) {
      util::LogWarn("[Instance {}] von_bon: scripted teleport command not "
                    "queued",
                    context.instance_id());
      next_teleport_ = now + kVonBonRetryDelay;
      return;
    }
    next_teleport_ = now + teleport_interval_;
    util::LogDebug("[Instance {}] von_bon: scripted teleport {}/{} commanded "
                   "on controller {}",
                   context.instance_id(),
                   mob::MobSkillIdValue(mob::MobSkillId::kTeleport),
                   teleport_level_, boss.controller);
  }

  void OpenCollapse(EncounterContext& context) {
    const FieldClock::time_point now = context.now();
    if (phase_ != VonBonPhase::kFighting) {
      util::LogDebug("[Instance {}] von_bon: collapse cast while {}, ignored",
                     context.instance_id(), VonBonPhaseName(phase_));
      return;
    }
    phase_ = VonBonPhase::kCasting;
    window_end_ = now + collapse_window_;
    next_collapse_ = now + collapse_interval_;
    spirit_requested_ = false;
    spirit_mob_id_ = 0;
    OpenCollapseGauges(context);
    SetBanbanCasting(context, true);
    OpenCracks(context);
    WakeAt(window_end_);
    util::LogInfo("[Instance {}] von_bon: collapse cast, the window closes in "
                  "{} ms, next collapse in {} ms",
                  context.instance_id(), collapse_window_.count(),
                  collapse_interval_.count());
    if (context.CountLivingUsers(realm_) != 0) {
      SpawnSpirit(context);
    }
  }

  void SetBanbanCasting(EncounterContext& context, const bool casting) const {
    const mob::SetBanbanCastingAction flag{.casting = casting};
    if (!context.RunMobAction(crevasse_, boss_mob_id_, flag)) {
      util::LogWarn("[Instance {}] von_bon: casting flag {} not queued",
                    context.instance_id(), casting);
    }
  }

  [[nodiscard]] std::optional<UserPosition> PickCrackAnchor(
      EncounterContext& context) const {
    std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
    const size_t count = context.FindLivingUsers(crevasse_, users);
    if (count != 0) {
      util::Rng* rng = context.rng();
      const size_t picked =
          rng == nullptr || count == 1
              ? 0
              : static_cast<size_t>(
                    rng->NextInt(0, static_cast<int32_t>(count) - 1));
      return UserPosition{.x = users[picked].x, .y = users[picked].y};
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(crevasse_, boss_mob_id_);
    if (!boss) {
      return std::nullopt;
    }
    return UserPosition{.x = boss->x, .y = boss->y};
  }

  [[nodiscard]] size_t FindCrackNearest(const UserPosition anchor) const {
    size_t nearest = 0;
    int64_t nearest_distance = std::numeric_limits<int64_t>::max();
    for (size_t index = 0; index < crack_count_; ++index) {
      const wz::Portal* portal =
          crevasse_template_->GetPortalByName(kVonBonCrackPortals[index]);
      if (portal == nullptr) {
        continue;
      }
      const int64_t distance =
          VonBonDistanceSquared(anchor.x, anchor.y, portal->x, portal->y);
      if (distance < nearest_distance) {
        nearest = index;
        nearest_distance = distance;
      }
    }
    return nearest;
  }

  void OpenCracks(EncounterContext& context) {
    const std::optional<UserPosition> anchor = PickCrackAnchor(context);
    const size_t crack = anchor ? FindCrackNearest(*anchor) : 0;
    open_crack_ = crack;
    if (!context.SetObjectState(crevasse_, kVonBonCrackGates[crack],
                                kVonBonCrackShownState)) {
      util::LogWarn("[Instance {}] von_bon: crack {} not queued",
                    context.instance_id(), kVonBonCrackGates[crack]);
      return;
    }
    util::LogInfo("[Instance {}] von_bon: crack {} opens near ({}, {})",
                  context.instance_id(), kVonBonCrackPortals[crack],
                  anchor ? anchor->x : 0, anchor ? anchor->y : 0);
  }

  void ForgetCracks(EncounterContext& context) {
    open_crack_.reset();
    if (!context.ForgetObjectStates(crevasse_)) {
      util::LogWarn("[Instance {}] von_bon: forgetting the cracks not queued",
                    context.instance_id());
    }
  }

  void OpenCollapseGauges(EncounterContext& context) const {
    const auto total_ms = static_cast<int32_t>(collapse_window_.count());
    for (const int32_t field_id : {crevasse_, realm_}) {
      if (!context.OpenTimerGauge(field_id, total_ms)) {
        util::LogWarn("[Instance {}] von_bon: collapse gauge in {} not queued",
                      context.instance_id(), field_id);
      }
    }
  }

  void CloseCollapseGauges(EncounterContext& context) const {
    for (const int32_t field_id : {crevasse_, realm_}) {
      if (!context.CloseTimerGauge(field_id)) {
        util::LogWarn("[Instance {}] von_bon: collapse gauge close in {} not "
                      "queued",
                      context.instance_id(), field_id);
      }
    }
  }

  void CloseCollapse(EncounterContext& context) {
    CloseCollapseGauges(context);
    SetBanbanCasting(context, false);
    ForgetCracks(context);
    spirit_requested_ = false;
    spirit_mob_id_ = 0;
  }

  void WindowBossSkills(EncounterContext& context) const {
    for (const VonBonSkillHpWindow& skill : natural_hp_windows_) {
      if (skill.window.unbounded()) {
        continue;
      }
      const mob::SetSkillHpWindowAction window{.skill_id = skill.skill_id,
                                               .level = skill.level,
                                               .window = skill.window};
      if (!context.RunMobAction(crevasse_, boss_mob_id_, window)) {
        util::LogWarn("[Instance {}] von_bon: the hp window of {}/{} not "
                      "queued",
                      context.instance_id(), skill.skill_id, skill.level);
      }
    }
  }

  void ShareTeleportTimer(EncounterContext& context, const int32_t level) {
    next_teleport_ = context.now() + teleport_interval_;
    if (level != teleport_level_) {
      util::LogDebug("[Instance {}] von_bon: teleport {}/{} cast, scripted "
                     "teleport in {} ms",
                     context.instance_id(),
                     mob::MobSkillIdValue(mob::MobSkillId::kTeleport), level,
                     teleport_interval_.count());
      return;
    }
    for (const uint8_t slot :
         std::span(natural_teleport_slots_).first(natural_teleport_count_)) {
      const mob::DelaySkillSlotAction delay{.slot = slot,
                                            .delay = teleport_interval_};
      if (!context.RunMobAction(crevasse_, boss_mob_id_, delay)) {
        util::LogWarn("[Instance {}] von_bon: teleport slot {} delay not "
                      "queued",
                      context.instance_id(), slot);
      }
    }
    util::LogDebug("[Instance {}] von_bon: scripted teleport {}/{} cast, every "
                   "teleport waits {} ms",
                   context.instance_id(),
                   mob::MobSkillIdValue(mob::MobSkillId::kTeleport), level,
                   teleport_interval_.count());
  }

  void SpawnSpirit(EncounterContext& context) {
    if (spirit_requested_ ||
        context.CountMobs(realm_, spirit_template_) != 0) {
      return;
    }
    if (!context.SpawnMob(realm_, spirit_template_, spirit_x_, spirit_y_,
                          mob::MobAppearType::kRegen)) {
      util::LogWarn("[Instance {}] von_bon: spirit {} not queued",
                    context.instance_id(), spirit_template_);
      return;
    }
    spirit_requested_ = true;
    util::LogInfo("[Instance {}] von_bon: spirit {} appears at ({}, {}) in "
                  "realm {}",
                  context.instance_id(), spirit_template_, spirit_x_,
                  spirit_y_, realm_);
  }

  void RecallRealmUsers(EncounterContext& context) {
    if (!context.WarpUsers(0, crevasse_, crevasse_portal_, true, true,
                           realm_)) {
      util::LogWarn("[Instance {}] von_bon: recall from realm {} not queued",
                    context.instance_id(), realm_);
    }
  }

  void SucceedCollapse(EncounterContext& context,
                       const mob::MobDeathEvent& event) {
    const FieldClock::time_point now = context.now();
    mob::SetMobStatsAction stun{.target = boss_mob_id_};
    stun.entries[0] = mob::MobTemporaryStatEntry{
        .stat = mob::MobStatFlag::kStun,
        .value = kVonBonCollapseStunValue,
        .reason = mob::MobSkillIdValue(mob::MobSkillId::kSpaceTimeCollapse),
        .expire = now + fail_stun_};
    stun.count = 1;
    CloseCollapse(context);
    if (!context.RunMobAction(crevasse_, boss_mob_id_, stun)) {
      util::LogWarn("[Instance {}] von_bon: the boss stun was not queued",
                    context.instance_id());
    }
    RecallRealmUsers(context);
    phase_ = VonBonPhase::kStunned;
    stun_end_ = now + fail_stun_;
    WakeAt(stun_end_);
    util::LogInfo("[Instance {}] von_bon: {} felled the spirit, collapse "
                  "broken, boss stunned for {} ms",
                  context.instance_id(), event.last_hitter, fail_stun_.count());
  }

  void FailCollapse(EncounterContext& context) {
    const size_t victims = context.CountLivingUsers(crevasse_) +
                           context.CountLivingUsers(realm_);
    if (!context.BreakDownTimeZoneTimeOut(crevasse_, boss_mob_id_)) {
      util::LogWarn("[Instance {}] von_bon: the collapse pose was not queued",
                    context.instance_id());
    }
    const std::array<int32_t, 2> rooms = {crevasse_, realm_};
    if (!context.ForceUserDeaths(rooms, kVonBonCollapseDeathEffect)) {
      util::LogWarn("[Instance {}] von_bon: the collapse deaths were not "
                    "queued",
                    context.instance_id());
    }
    if (context.CountMobs(realm_, spirit_template_) != 0) {
      context.RemoveMobs(realm_, spirit_template_, mob::MobLeaveType::kRemove);
    }
    CloseCollapse(context);
    phase_ = VonBonPhase::kFighting;
    util::LogInfo("[Instance {}] von_bon: the spirit survived, collapse kills "
                  "{} living users, next collapse in {} ms",
                  context.instance_id(), victims,
                  std::chrono::duration_cast<std::chrono::milliseconds>(
                      next_collapse_ - context.now())
                      .count());
  }

  void AnnounceTimeZone(EncounterContext& context, const int32_t level) {
    const wz::MobSkillLevelData* data = FindVonBonTimeZoneLevel(level);
    const std::string_view text =
        data != nullptr ? data->property[kVonBonScreenMessageKey].GetString()
                        : std::string_view{};
    if (text.empty()) {
      return;
    }
    zone_notice_text_ = text;
    if (zone_notices_owed_ < kMaxVonBonZones) {
      ++zone_notices_owed_;
    }
    SendOwedZoneNotice(context, context.now());
  }

  void SendOwedZoneNotice(EncounterContext& context,
                          const FieldClock::time_point now) {
    if (zone_notices_owed_ == 0 || now < next_zone_notice_at_) {
      return;
    }
    --zone_notices_owed_;
    next_zone_notice_at_ = now + kVonBonZoneNoticeGap;
    if (zone_notices_owed_ != 0) {
      WakeAt(next_zone_notice_at_);
    }
    const EncounterProgressNotice notice{.text = zone_notice_text_};
    if (!context.FieldNotice(crevasse_, notice)) {
      util::LogWarn("[Instance {}] von_bon: clock notice not queued",
                    context.instance_id());
    }
  }

  void CheckTimeZones(EncounterContext& context,
                      const FieldClock::time_point now) {
    if (boss_mob_id_ == 0) {
      return;
    }
    std::array<EncounterAreaView, kMaxVonBonZones> zones{};
    const size_t count = context.FindAffectedAreas(
        crevasse_, mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone),
        zones);
    const std::span<const EncounterAreaView> live =
        std::span<const EncounterAreaView>(zones).first(count);
    ForgetGoneZones(live);
    if (live.empty()) {
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(crevasse_, boss_mob_id_);
    if (!boss || !boss->alive) {
      return;
    }
    for (const EncounterAreaView& zone : live) {
      if (!VonBonZoneIsDrawn(zone, now) ||
          !VonBonAreaHolds(zone, boss->x, boss->y)) {
        continue;
      }
      FieldClock::time_point* next_step = FindZoneStep(zone.id);
      if (next_step == nullptr || now < *next_step) {
        continue;
      }
      *next_step = NextVonBonZoneStep(*next_step, zone_step_period_, now);
      StepTimeZone(context, zone, *boss);
    }
  }

  [[nodiscard]] FieldClock::time_point* FindZoneStep(const ObjectId zone_id) {
    const std::span<VonBonZoneStep> steps =
        std::span(zone_steps_).first(zone_step_count_);
    const auto found =
        std::ranges::find(steps, zone_id, &VonBonZoneStep::zone_id);
    if (found != steps.end()) {
      return &found->next_step;
    }
    if (zone_step_count_ == zone_steps_.size()) {
      return nullptr;
    }
    zone_steps_[zone_step_count_] =
        VonBonZoneStep{.zone_id = zone_id, .next_step = {}};
    return &zone_steps_[zone_step_count_++].next_step;
  }

  void ForgetGoneZones(const std::span<const EncounterAreaView> live) {
    size_t kept = 0;
    for (const VonBonZoneStep& step :
         std::span(zone_steps_).first(zone_step_count_)) {
      if (std::ranges::contains(live, step.zone_id, &EncounterAreaView::id)) {
        zone_steps_[kept++] = step;
      }
    }
    zone_step_count_ = kept;
  }

  void StepTimeZone(EncounterContext& context, const EncounterAreaView& zone,
                    const mob::MobView& boss) {
    const wz::MobSkillLevelData* data = FindVonBonTimeZoneLevel(zone.level);
    if (data == nullptr || data->x == 0) {
      util::LogDebug("[Instance {}] von_bon: clock {} level {} moves no time",
                     context.instance_id(), zone.id, zone.level);
      return;
    }
    const int32_t step =
        zone_step_seconds_ != 0 ? zone_step_seconds_ : std::abs(data->x);
    const bool clock_runs_faster = data->x > 0;
    const int32_t delta = clock_runs_faster ? -step : step;
    if (!context.AdjustTimeLimit(delta, clock_seconds_)) {
      util::LogWarn("[Instance {}] von_bon: clock {} change {:+} s not queued",
                    context.instance_id(), zone.id, delta);
      return;
    }
    util::LogDebug("[Instance {}] von_bon: the boss stands in clock {} (level "
                   "{}) at ({}, {}), time limit {:+} s, capped at {} s",
                   context.instance_id(), zone.id, zone.level, boss.x, boss.y,
                   delta, clock_seconds_);
  }

  void ClearCrevasse(EncounterContext& context,
                     const mob::MobDeathEvent& event) {
    if (phase_ == VonBonPhase::kCasting) {
      CloseCollapseGauges(context);
    }
    ForgetCracks(context);
    RecallRealmUsers(context);
    const std::array leftovers = {
        EncounterLeftover{.field_id = realm_,
                          .template_id = spirit_template_,
                          .leave = mob::MobLeaveType::kDie}};
    const VonBonPhase cleared_while = phase_;
    const size_t leftover_count =
        context.CountMobs(realm_, spirit_template_) != 0 ? leftovers.size() : 0;
    Clear(context, std::span(leftovers).first(leftover_count), {});
    ClearWake();
    util::LogInfo("[Instance {}] von_bon: boss {} fell to {} while {}, "
                  "cleared",
                  context.instance_id(), boss_template_, event.last_hitter,
                  VonBonPhaseName(cleared_while));
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareFields(context) &&
           PrepareMobs(context) && PrepareStatue(context) &&
           PrepareCollapse(context) && PrepareScriptedTeleport(context) &&
           PrepareHpWindows(context) && PreparePortals(context) &&
           PrepareCracks(context) && PrepareWeather(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    int64_t crack_count = 0;
    if (!ReadParam(context, kVonBonGardenParam, garden_) ||
        !ReadParam(context, kVonBonCrevasseParam, crevasse_) ||
        !ReadParam(context, kVonBonRealmParam, realm_) ||
        !ReadParam(context, kVonBonBossParam, boss_template_) ||
        !ReadParam(context, kVonBonSpiritParam, spirit_template_) ||
        !ReadParam(context, kVonBonReactorParam, reactor_) ||
        !ReadParam(context, kVonBonClockSecondsParam, clock_seconds_) ||
        !ReadParam(context, kVonBonCollapseLevelParam, collapse_level_) ||
        !ReadParam(context, kVonBonCollapseMsParam, collapse_window_) ||
        !ReadParam(context, kVonBonFailStunMsParam, fail_stun_) ||
        !ReadParam(context, kVonBonFirstCollapseParam,
                   first_collapse_delay_) ||
        !ReadParam(context, kVonBonCrackCountParam, crack_count) ||
        !ReadParam(context, kVonBonZoneMinDistanceParam, zone_min_distance_) ||
        !ReadParam(context, kVonBonZoneStepSecondsParam, zone_step_seconds_) ||
        !ReadParam(context, kVonBonZoneStepMsParam, zone_step_period_) ||
        !ReadParam(context, kVonBonScriptedTeleportParam, teleport_level_) ||
        !ReadParam(context, kVonBonTornadoTeleportMaxHpParam,
                   tornado_teleport_max_hp_) ||
        !ReadParam(context, kVonBonReturnTeleportMinHpParam,
                   return_teleport_min_hp_) ||
        !ReadParam(context, kVonBonReturnTeleportMaxHpParam,
                   return_teleport_max_hp_) ||
        !ReadParam(context, kVonBonZoneMinHpParam, zone_min_hp_) ||
        !ReadParam(context, kVonBonCollapseMinHpParam, collapse_min_hp_) ||
        !ReadParam(context, kVonBonCollapseMaxHpParam, collapse_max_hp_) ||
        !ReadParam(context, kVonBonScriptedTeleportMinHpParam,
                   scripted_teleport_min_hp_) ||
        !ReadParam(context, kVonBonWeatherItemParam, weather_item_) ||
        !ReadParam(context, kVonBonWeatherMsParam, weather_ms_) ||
        !ReadParam(context, kVonBonTickParam, tick_)) {
      return false;
    }
    crack_count_ = static_cast<size_t>(crack_count);
    return true;
  }

  [[nodiscard]] bool PrepareFields(EncounterContext& context) {
    const wz::FieldInfo& fields = wz::FieldInfo::Get();
    if (garden_ != context.entry_field_id() ||
        fields.GetField(garden_) == nullptr) {
      FailStart(context, std::format("the garden {} is not the entry field {}",
                                     garden_, context.entry_field_id()));
      return false;
    }
    crevasse_template_ = fields.GetField(crevasse_);
    if (crevasse_template_ == nullptr || crevasse_ == garden_ ||
        !IsInstanceField(context, crevasse_)) {
      FailStart(context, std::format("the crevasse {} is no listed Map.wz "
                                     "field beside the garden",
                                     crevasse_));
      return false;
    }
    realm_template_ = fields.GetField(realm_);
    if (realm_template_ == nullptr || realm_ == garden_ ||
        realm_ == crevasse_ || !IsInstanceField(context, realm_)) {
      FailStart(context, std::format("the realm {} is no listed Map.wz field "
                                     "beside the garden and the crevasse",
                                     realm_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareMobs(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    boss_ = mobs.GetMobTemplate(boss_template_);
    if (boss_ == nullptr) {
      FailStart(context, std::format("the boss {} is no Mob.wz template",
                                     boss_template_));
      return false;
    }
    if (spirit_template_ == boss_template_ ||
        mobs.GetMobTemplate(spirit_template_) == nullptr) {
      FailStart(context, std::format("the spirit {} is no Mob.wz template "
                                     "apart from the boss",
                                     spirit_template_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareStatue(EncounterContext& context) {
    if (wz::ReactorInfo::Get().GetReactorTemplate(reactor_) == nullptr) {
      FailStart(context, std::format("the statue {} is no Reactor.wz template",
                                     reactor_));
      return false;
    }
    const wz::FieldReactor* placement =
        FindVonBonStatuePlacement(*crevasse_template_, reactor_);
    if (placement == nullptr) {
      FailStart(context, std::format("the crevasse {} places no statue {}",
                                     crevasse_, reactor_));
      return false;
    }
    const std::optional<FootholdPoint> floor =
        GetSpawnFloor(*crevasse_template_, placement->x, placement->y);
    if (!floor) {
      FailStart(context, std::format("the crevasse {} has no floor under the "
                                     "statue at ({}, {})",
                                     crevasse_, placement->x, placement->y));
      return false;
    }
    statue_x_ = placement->x;
    statue_floor_y_ = floor->y;
    return true;
  }

  [[nodiscard]] bool PrepareCollapse(EncounterContext& context) {
    const int32_t skill =
        mob::MobSkillIdValue(mob::MobSkillId::kSpaceTimeCollapse);
    const std::optional<uint8_t> slot =
        FindVonBonSkillSlot(*boss_, skill, collapse_level_);
    if (!slot) {
      FailStart(context, std::format("the boss {} has no skill slot {}/{}",
                                     boss_template_, skill, collapse_level_));
      return false;
    }
    const wz::MobSkillLevelData* level =
        wz::SkillInfo::Get().GetMobSkillLevelData(skill, collapse_level_);
    if (level == nullptr || level->GetInterval() <= 0) {
      FailStart(context, std::format("MobSkill {}/{} has no interval", skill,
                                     collapse_level_));
      return false;
    }
    collapse_slot_ = *slot;
    collapse_interval_ = std::chrono::seconds(level->GetInterval());
    if (first_collapse_delay_.count() == kVonBonFromWz) {
      first_collapse_delay_ = collapse_interval_;
    }
    const std::string cast_after = std::format(
        "{}{}", kVonBonCastAfterActionPrefix, boss_->skills()[*slot].action);
    if (collapse_window_.count() == kVonBonFromWz) {
      collapse_window_ = std::chrono::milliseconds(
          VonBonActionRepeatMs(*boss_, cast_after));
    }
    if (fail_stun_.count() == kVonBonFromWz) {
      fail_stun_ = std::chrono::milliseconds(
          VonBonActionRepeatMs(*boss_, kVonBonSkillFailAction));
    }
    if (collapse_window_.count() <= 0 || fail_stun_.count() <= 0) {
      FailStart(context, std::format("the boss {} gives no collapse window "
                                     "({} ms, {} {}) or stun ({} ms, {} {})",
                                     boss_template_, collapse_window_.count(),
                                     cast_after, kVonBonRepeatFrameTimeKey,
                                     fail_stun_.count(), kVonBonSkillFailAction,
                                     kVonBonRepeatFrameTimeKey));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareScriptedTeleport(EncounterContext& context) {
    if (teleport_level_ == kVonBonNoScriptedTeleport) {
      return true;
    }
    const int32_t skill = mob::MobSkillIdValue(mob::MobSkillId::kTeleport);
    const std::optional<uint8_t> slot =
        FindVonBonSkillSlot(*boss_, skill, teleport_level_);
    const wz::MobSkillLevelData* level =
        wz::SkillInfo::Get().GetMobSkillLevelData(skill, teleport_level_);
    if (!slot || level == nullptr || level->GetInterval() <= 0) {
      FailStart(context, std::format("the boss {} has no skill slot {}/{} "
                                     "with an interval",
                                     boss_template_, skill, teleport_level_));
      return false;
    }
    teleport_slot_ = *slot;
    teleport_interval_ = std::chrono::seconds(level->GetInterval());
    const std::span<const wz::MobSkillInfo> skills = boss_->skills();
    const size_t slots = std::min(skills.size(), constants::kMaxMobSkillSlots);
    for (size_t index = 0; index < slots; ++index) {
      if (skills[index].skill == skill && index != teleport_slot_ &&
          natural_teleport_count_ < natural_teleport_slots_.size()) {
        natural_teleport_slots_[natural_teleport_count_++] =
            static_cast<uint8_t>(index);
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareHpWindows(EncounterContext& context) {
    collapses_ = collapse_max_hp_ != kVonBonNoCollapse;
    collapse_hp_ = MakeVonBonHpWindow(
        collapse_min_hp_,
        collapses_ ? collapse_max_hp_ : static_cast<int32_t>(kVonBonFullHp));
    scripted_teleport_hp_ = MakeVonBonHpWindow(
        scripted_teleport_min_hp_, static_cast<int32_t>(kVonBonFullHp));
    const mob::MobSkillHpWindow zone_hp = MakeVonBonHpWindow(
        zone_min_hp_, static_cast<int32_t>(kVonBonFullHp));
    const int32_t time_zone =
        mob::MobSkillIdValue(mob::MobSkillId::kAreaTimeZone);
    natural_hp_windows_ = {
        VonBonSkillHpWindow{
            .skill_id = mob::MobSkillIdValue(mob::MobSkillId::kTeleport),
            .level = kVonBonTornadoTeleportLevel,
            .window = MakeVonBonHpWindow(static_cast<int32_t>(kVonBonNoHpFloor),
                                         tornado_teleport_max_hp_)},
        VonBonSkillHpWindow{
            .skill_id = mob::MobSkillIdValue(mob::MobSkillId::kReturnTeleport),
            .level = kVonBonReturnTeleportLevel,
            .window = MakeVonBonHpWindow(return_teleport_min_hp_,
                                         return_teleport_max_hp_)},
        VonBonSkillHpWindow{.skill_id = time_zone,
                            .level = kVonBonAddTimeZoneLevel,
                            .window = zone_hp},
        VonBonSkillHpWindow{.skill_id = time_zone,
                            .level = kVonBonRemoveTimeZoneLevel,
                            .window = zone_hp}};
    if (!collapse_hp_.valid() || !scripted_teleport_hp_.valid()) {
      FailStart(context, std::format("the collapse hp window ({}%, {}%] or "
                                     "the scripted teleport floor {}% is "
                                     "empty",
                                     collapse_min_hp_, collapse_max_hp_,
                                     scripted_teleport_min_hp_));
      return false;
    }
    for (const VonBonSkillHpWindow& skill : natural_hp_windows_) {
      if (skill.window.unbounded()) {
        continue;
      }
      if (!skill.window.valid() ||
          !FindVonBonSkillSlot(*boss_, skill.skill_id, skill.level)) {
        FailStart(context,
                  std::format("the hp window ({}%, {}%] of {}/{} is empty or "
                              "the boss {} has no such slot",
                              int32_t{skill.window.above_percent},
                              int32_t{skill.window.at_most_percent},
                              skill.skill_id, skill.level, boss_template_));
        return false;
      }
    }
    util::LogInfo("[Instance {}] von_bon: hp windows: teleport {}/{} <= {}%, "
                  "return teleport ({}%, {}%], clocks > {}%, collapse {}, "
                  "scripted teleport > {}%",
                  context.instance_id(),
                  mob::MobSkillIdValue(mob::MobSkillId::kTeleport),
                  kVonBonTornadoTeleportLevel, tornado_teleport_max_hp_,
                  return_teleport_min_hp_, return_teleport_max_hp_,
                  zone_min_hp_,
                  collapses_ ? std::format("({}%, {}%]", collapse_min_hp_,
                                           collapse_max_hp_)
                             : std::string("never"),
                  scripted_teleport_min_hp_);
    return true;
  }

  [[nodiscard]] bool PreparePortals(EncounterContext& context) {
    const wz::Portal* crevasse_start =
        crevasse_template_->GetPortalByName(kVonBonStartPortalName);
    const wz::Portal* realm_start =
        realm_template_->GetPortalByName(kVonBonStartPortalName);
    if (crevasse_start == nullptr || realm_start == nullptr ||
        !std::in_range<uint8_t>(crevasse_start->sn) ||
        !std::in_range<uint8_t>(realm_start->sn)) {
      FailStart(context, std::format("the crevasse {} or the realm {} has no "
                                     "{} portal",
                                     crevasse_, realm_,
                                     kVonBonStartPortalName));
      return false;
    }
    const std::optional<FootholdPoint> floor =
        GetSpawnFloor(*realm_template_, realm_start->x, realm_start->y);
    if (!floor) {
      FailStart(context, std::format("the realm {} has no floor under its {} "
                                     "at ({}, {})",
                                     realm_, kVonBonStartPortalName,
                                     realm_start->x, realm_start->y));
      return false;
    }
    crevasse_portal_ = static_cast<uint8_t>(crevasse_start->sn);
    realm_portal_ = static_cast<uint8_t>(realm_start->sn);
    spirit_x_ = realm_start->x;
    spirit_y_ = floor->y;
    return true;
  }

  [[nodiscard]] bool PrepareCracks(EncounterContext& context) {
    for (size_t index = 0; index < crack_count_; ++index) {
      if (crevasse_template_->GetPortalByName(kVonBonCrackPortals[index]) ==
              nullptr ||
          !VonBonFieldHasObject(*crevasse_template_,
                                kVonBonCrackGates[index])) {
        FailStart(context, std::format("the crevasse {} lacks the crack "
                                       "portal {} or its object {}",
                                       crevasse_, kVonBonCrackPortals[index],
                                       kVonBonCrackGates[index]));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareWeather(EncounterContext& context) {
    if (!IsBlowWeatherItem(weather_item_)) {
      FailStart(context,
                std::format("the {} {} is no 512 weather item with a path",
                            kVonBonWeatherItemParam.key, weather_item_));
      return false;
    }
    return true;
  }

  bool ready_ = false;
  VonBonPhase phase_ = VonBonPhase::kWaiting;
  int32_t garden_ = 0;
  int32_t crevasse_ = 0;
  int32_t realm_ = 0;
  const wz::FieldTemplate* crevasse_template_ = nullptr;
  const wz::FieldTemplate* realm_template_ = nullptr;
  int32_t boss_template_ = 0;
  const wz::MobTemplate* boss_ = nullptr;
  int32_t spirit_template_ = 0;
  int32_t reactor_ = 0;
  int32_t statue_x_ = 0;
  int32_t statue_floor_y_ = 0;
  int32_t spirit_x_ = 0;
  int32_t spirit_y_ = 0;
  uint8_t crevasse_portal_ = 0;
  uint8_t realm_portal_ = 0;
  int32_t clock_seconds_ = 0;
  int32_t collapse_level_ = 0;
  uint8_t collapse_slot_ = 0;
  std::chrono::milliseconds collapse_interval_{};
  std::chrono::milliseconds collapse_window_{};
  std::chrono::milliseconds fail_stun_{};
  std::chrono::milliseconds first_collapse_delay_{};
  std::chrono::milliseconds tick_{};
  size_t crack_count_ = 0;
  int32_t zone_min_distance_ = 0;
  int32_t zone_step_seconds_ = 0;
  std::chrono::milliseconds zone_step_period_{};
  int32_t teleport_level_ = kVonBonNoScriptedTeleport;
  int32_t tornado_teleport_max_hp_ = static_cast<int32_t>(kVonBonFullHp);
  int32_t return_teleport_min_hp_ = static_cast<int32_t>(kVonBonNoHpFloor);
  int32_t return_teleport_max_hp_ = static_cast<int32_t>(kVonBonFullHp);
  int32_t zone_min_hp_ = static_cast<int32_t>(kVonBonNoHpFloor);
  int32_t collapse_min_hp_ = static_cast<int32_t>(kVonBonNoHpFloor);
  int32_t collapse_max_hp_ = static_cast<int32_t>(kVonBonFullHp);
  int32_t scripted_teleport_min_hp_ = static_cast<int32_t>(kVonBonNoHpFloor);
  bool collapses_ = true;
  mob::MobSkillHpWindow collapse_hp_;
  mob::MobSkillHpWindow scripted_teleport_hp_;
  std::array<VonBonSkillHpWindow, kVonBonWindowedSkills> natural_hp_windows_{};
  uint8_t teleport_slot_ = 0;
  std::chrono::milliseconds teleport_interval_{};
  std::array<uint8_t, constants::kMaxMobSkillSlots> natural_teleport_slots_{};
  size_t natural_teleport_count_ = 0;
  std::optional<size_t> open_crack_;
  std::string_view zone_notice_text_;
  size_t zone_notices_owed_ = 0;
  FieldClock::time_point next_zone_notice_at_;
  int32_t weather_item_ = 0;
  int32_t weather_ms_ = 0;
  bool summon_weather_sent_ = false;
  bool spirit_requested_ = false;
  ObjectId boss_mob_id_ = 0;
  ObjectId spirit_mob_id_ = 0;
  std::array<VonBonZoneStep, kMaxVonBonZones> zone_steps_{};
  size_t zone_step_count_ = 0;
  FieldClock::time_point summon_retry_at_ = FieldClock::time_point::max();
  FieldClock::time_point next_collapse_ = FieldClock::time_point::max();
  FieldClock::time_point next_teleport_ = FieldClock::time_point::max();
  FieldClock::time_point window_end_ = FieldClock::time_point::max();
  FieldClock::time_point stun_end_ = FieldClock::time_point::max();
};

}

LONEMS_ENCOUNTER(VonBonEncounter, kVonBonNormalGarden, kVonBonChaosGarden);

}
