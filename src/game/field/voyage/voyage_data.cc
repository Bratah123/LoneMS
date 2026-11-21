#include "game/field/voyage/voyage_data.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "game/constants/instance/commerce_constants.h"
#include "game/constants/instance/voyage_constants.h"
#include "game/field/field_data.h"
#include "game/mob/mob.h"
#include "util/log.h"
#include "wz/commerce_info.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr int64_t kMaxVoyageRouteWaves = 32;
constexpr int32_t kMaxVoyageWaveRepeat = 8;
constexpr int32_t kMaxVoyageWaveSeconds = 600;
constexpr std::chrono::seconds kMaxVoyageStreamInterval{60};
constexpr int64_t kMaxVoyageMobHp = int64_t{1} << 40;
constexpr int32_t kMaxVoyageFreight = 100;

constexpr bool VoyageWaveFitsLimits(const constants::VoyageWaveManifest& wave) {
  if (wave.seconds < 1 || wave.seconds > kMaxVoyageWaveSeconds ||
      wave.repeat < 1 || wave.repeat > kMaxVoyageWaveRepeat ||
      wave.mobs.front().count < 1) {
    return false;
  }
  size_t mob_count = 0;
  bool unused_seen = false;
  for (const constants::VoyageMobSpawn& spawn : wave.mobs) {
    if (spawn.count == 0) {
      unused_seen = true;
      continue;
    }
    if (unused_seen || spawn.count < 0 || spawn.hp < 0 ||
        spawn.hp > kMaxVoyageMobHp) {
      return false;
    }
    mob_count += static_cast<size_t>(spawn.count);
  }
  return mob_count <= constants::kVoyageMaxLiveMobs;
}

constexpr bool VoyageRoutesFitLimits(
    const std::span<const constants::VoyageRouteManifest> routes,
    const bool merchant_union) {
  if (std::ranges::adjacent_find(
          routes, std::ranges::greater_equal{},
          &constants::VoyageRouteManifest::destination) != routes.end()) {
    return false;
  }
  return std::ranges::all_of(
      routes, [merchant_union](const constants::VoyageRouteManifest& route) {
        const bool freight_fits =
            merchant_union
                ? route.freight >= 1 && route.freight <= kMaxVoyageFreight
                : route.freight == 0;
        int64_t runs = 0;
        for (const constants::VoyageWaveManifest& wave : route.waves) {
          runs += wave.repeat;
        }
        return freight_fits && !route.waves.empty() &&
               runs <= kMaxVoyageRouteWaves &&
               std::ranges::all_of(route.waves, VoyageWaveFitsLimits);
      });
}

static_assert(VoyageRoutesFitLimits(constants::kSoloVoyageManifests, false));
static_assert(VoyageRoutesFitLimits(constants::kMerchantUnionVoyageManifests,
                                    true));
static_assert(std::ranges::all_of(
    constants::kSoloVoyageRoutes, [](const constants::VoyageRoute& route) {
      return std::ranges::contains(
          constants::kSoloVoyageManifests, route.destination,
          &constants::VoyageRouteManifest::destination);
    }));
static_assert(std::ranges::all_of(
    constants::kSoloVoyageManifests,
    [](const constants::VoyageRouteManifest& manifest) {
      return std::ranges::contains(constants::kSoloVoyageRoutes,
                                   manifest.destination,
                                   &constants::VoyageRoute::destination);
    }));
static_assert(std::ranges::all_of(
    std::array{constants::kGoldwayDestination,
               constants::kHunterswayDestination,
               constants::kSilkwayDestination},
    [](const uint8_t destination) {
      return std::ranges::contains(
          constants::kMerchantUnionVoyageManifests, destination,
          &constants::VoyageRouteManifest::destination);
    }));
static_assert(constants::kVoyageStreamInterval >= std::chrono::seconds{1} &&
              constants::kVoyageStreamInterval <= kMaxVoyageStreamInterval);
static_assert(constants::kVoyageMaxLiveMobs >= 1 &&
              constants::kVoyageMaxLiveMobs <= constants::kMaxVoyageWaveMobs);
static_assert(constants::kVoyageDeckSpawnArea.left <
              constants::kVoyageDeckSpawnArea.right);

bool VoyageFloorBelow(const int32_t field_id, const int32_t x,
                      const int32_t y) {
  const wz::FieldTemplate* field_template =
      wz::FieldInfo::Get().GetField(field_id);
  return field_template != nullptr &&
         GetFootholdUnderneath(*field_template, x, y).has_value();
}

bool VoyageSpawnAreaFits(const VoyageSpawnArea& area, const int32_t field_id) {
  const int32_t middle = area.left + ((area.right - area.left) / 2);
  return std::ranges::all_of(
      std::array{area.left, middle, area.right},
      [&](const int32_t x) { return VoyageFloorBelow(field_id, x, area.top); });
}

std::optional<VoyageMobGroup> BuildVoyageMobGroup(
    const constants::VoyageMobSpawn& spawn, const uint8_t destination,
    const int32_t sea_field, std::vector<std::string>& errors) {
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(spawn.mob_id);
  if (mob_template == nullptr) {
    errors.push_back(std::format("destination {}: mob {} is not in Mob.wz",
                                 destination, spawn.mob_id));
    return std::nullopt;
  }
  const std::optional<VoyageSpawnPoint> point =
      constants::VoyageSpawnSpotPoint(spawn.spot);
  if (point && !VoyageFloorBelow(sea_field, point->x, point->y)) {
    errors.push_back(std::format(
        "destination {}: spawn point ({}, {}) has no floor below it in "
        "field {}",
        destination, point->x, point->y, sea_field));
    return std::nullopt;
  }
  VoyageMobGroup group{.template_id = spawn.mob_id,
                       .count = spawn.count,
                       .hp_override = nullptr,
                       .spawn_point = point};
  if (spawn.hp != 0) {
    group.hp_override = mob::MakeOwnedMobTemplate(
        mob_template->WithCombatStats(
            mob_template->level(), spawn.hp, mob_template->exp(),
            mob_template->pd_rate(), mob_template->md_rate()),
        {});
  }
  return group;
}

bool BuildVoyageWaves(const constants::VoyageRouteManifest& manifest,
                      const int32_t sea_field, VoyageRouteData& route,
                      std::vector<std::string>& errors) {
  const size_t errors_before = errors.size();
  for (const constants::VoyageWaveManifest& manifest_wave : manifest.waves) {
    VoyageWave wave;
    wave.halt = manifest_wave.halt;
    wave.stream = manifest_wave.stream;
    for (const constants::VoyageMobSpawn& spawn : manifest_wave.mobs) {
      if (spawn.count == 0) {
        break;
      }
      if (std::optional<VoyageMobGroup> group = BuildVoyageMobGroup(
              spawn, manifest.destination, sea_field, errors)) {
        wave.mob_count += group->count;
        wave.groups.push_back(std::move(*group));
      }
    }
    wave.limit = std::chrono::seconds(manifest_wave.seconds);
    route.waves.insert(route.waves.end(),
                       static_cast<size_t>(manifest_wave.repeat), wave);
  }
  return errors.size() == errors_before;
}

void SplitVoyageSailing(const wz::CommerceLocal& local, VoyageRouteData& route,
                        std::vector<std::string>& errors) {
  route.nominal = std::chrono::seconds(local.time_sec);
  std::chrono::milliseconds waves{};
  for (const VoyageWave& wave : route.waves) {
    waves += wave.limit;
  }
  if (waves > route.nominal) {
    errors.push_back(std::format(
        "destination {}: the waves take {} ms, past the route's {} ms",
        route.destination, waves.count(), route.nominal.count()));
    return;
  }
  const std::chrono::milliseconds sailing = route.nominal - waves;
  const auto gaps = static_cast<int64_t>(route.waves.size() + 1);
  route.sail_gap = sailing / gaps;
  route.last_sail_gap = route.sail_gap + sailing % gaps;
}

void BuildVoyageRoutes(
    const std::span<const constants::VoyageRouteManifest> manifests,
    const bool merchant_union, std::vector<VoyageRouteData>& routes,
    std::vector<std::string>& errors) {
  for (const constants::VoyageRouteManifest& manifest : manifests) {
    VoyageRouteData route;
    route.destination = manifest.destination;
    route.freight = manifest.freight;
    const wz::CommerceLocal* local =
        wz::CommerceInfo::Get().FindLocal(route.destination);
    if (local == nullptr) {
      errors.push_back(std::format("destination {} is not in commerce.img",
                                   route.destination));
      continue;
    }
    int32_t sea_field = constants::kMerchantUnionSeaField;
    if (!merchant_union) {
      const auto* const solo =
          std::ranges::find(constants::kSoloVoyageRoutes, route.destination,
                            &constants::VoyageRoute::destination);
      if (solo == constants::kSoloVoyageRoutes.end()) {
        errors.push_back(
            std::format("destination {} has no solo sea", route.destination));
        continue;
      }
      sea_field = solo->sea_field;
    }
    if (!VoyageSpawnAreaFits(constants::kVoyageDeckSpawnArea, sea_field)) {
      errors.push_back(
          std::format("destination {}: the deck spawn area has no floor "
                      "below it in field {}",
                      route.destination, sea_field));
    }
    if (!BuildVoyageWaves(manifest, sea_field, route, errors)) {
      continue;
    }
    SplitVoyageSailing(*local, route, errors);
    routes.push_back(std::move(route));
  }
}

}  // namespace

std::unique_ptr<const VoyageData> VoyageData::Build() {
  auto data = std::make_unique<VoyageData>();
  std::vector<std::string> errors;
  BuildVoyageRoutes(constants::kSoloVoyageManifests, false, data->solo_,
                    errors);
  BuildVoyageRoutes(constants::kMerchantUnionVoyageManifests, true,
                    data->merchant_union_, errors);
  for (const std::string& error : errors) {
    util::LogError("[Voyage] {}", error);
  }
  if (!errors.empty()) {
    return nullptr;
  }
  util::LogInfo("Voyage routes: {}.",
                data->solo_.size() + data->merchant_union_.size());
  return data;
}

const VoyageData* VoyageData::Get() {
  static const std::unique_ptr<const VoyageData> data = Build();
  return data.get();
}

const VoyageRouteData* VoyageData::FindSolo(const uint8_t destination) const {
  const auto found = std::ranges::lower_bound(solo_, destination, {},
                                              &VoyageRouteData::destination);
  return found != solo_.end() && found->destination == destination ? &*found
                                                                   : nullptr;
}

}  // namespace lonems::game::field
