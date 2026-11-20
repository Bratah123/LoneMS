#include "game/field/voyage/voyage_data.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/constants/commerce_constants.h"
#include "game/field/field_data.h"
#include "game/mob/mob.h"
#include "util/log.h"
#include "wz/commerce_info.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr std::string_view kVoyageDataFile = "commerce/voyages.toml";
constexpr size_t kMaxVoyageRouteWaves = 32;
constexpr size_t kMaxVoyageWaveGroups = 4;
constexpr int64_t kMaxVoyageWaveRepeat = 8;
constexpr int64_t kMaxVoyageWaveSeconds = 600;
constexpr int64_t kMaxVoyageStreamSeconds = 60;
constexpr int64_t kMaxVoyageMobHp = int64_t{1} << 40;
constexpr int64_t kMaxVoyageFreight = 100;
constexpr int64_t kMaxVoyageSpawnCoordinate = 10000;
constexpr size_t kMaxVoyageSpawnPoints = 16;

using VoyageSpawnPoints = std::map<std::string, VoyageSpawnPoint, std::less<>>;

struct VoyageDataHolder {
  std::mutex mutex;
  // Never freed, so a voyage running on old data keeps it alive
  std::vector<std::unique_ptr<const VoyageData>> loaded;
  std::atomic<const VoyageData*> current{nullptr};
  std::once_flag lazy_load;
};

VoyageDataHolder& VoyageDataStore() {
  static VoyageDataHolder holder;
  return holder;
}

class VoyageDataReader {
 public:
  explicit VoyageDataReader(std::string where) : where_(std::move(where)) {}

  [[nodiscard]] std::optional<int64_t> Int(const toml::table& table,
                                           const std::string_view key,
                                           const int64_t min,
                                           const int64_t max) {
    const std::optional<int64_t> value = table[key].value_exact<int64_t>();
    if (!value || *value < min || *value > max) {
      Error(table,
            std::format("{} must be an integer in {}..{}", key, min, max));
      return std::nullopt;
    }
    return value;
  }

  [[nodiscard]] bool Flag(const toml::table& table,
                          const std::string_view key) {
    const toml::node_view<const toml::node> node = table[key];
    if (!node) {
      return false;
    }
    const std::optional<bool> value = node.value_exact<bool>();
    if (!value) {
      Error(table, std::format("{} must be true or false", key));
      return false;
    }
    return *value;
  }

  void Error(const toml::node& node, const std::string_view message) {
    errors_.push_back(
        std::format("{}:{}: {}", where_, node.source().begin.line, message));
  }
  void Error(const std::string_view message) {
    errors_.push_back(std::format("{}: {}", where_, message));
  }

  [[nodiscard]] std::vector<std::string>& errors() { return errors_; }

 private:
  std::string where_;
  std::vector<std::string> errors_;
};

bool VoyageFloorBelow(const int32_t field_id, const int32_t x,
                      const int32_t y) {
  const wz::FieldTemplate* field_template =
      wz::FieldInfo::Get().GetField(field_id);
  return field_template != nullptr &&
         GetFootholdUnderneath(*field_template, x, y).has_value();
}

std::optional<VoyageMobGroup> ReadVoyageMobGroup(
    VoyageDataReader& reader, const toml::table& table,
    const VoyageSpawnPoints& points, const int32_t sea_field) {
  const std::optional<int64_t> id =
      reader.Int(table, "id", 0, std::numeric_limits<int32_t>::max());
  const std::optional<int64_t> count = reader.Int(
      table, "count", 1, static_cast<int64_t>(constants::kMaxVoyageWaveMobs));
  if (!id || !count) {
    return std::nullopt;
  }
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(static_cast<int32_t>(*id));
  if (mob_template == nullptr) {
    reader.Error(table, std::format("mob {} is not in Mob.wz", *id));
    return std::nullopt;
  }
  VoyageMobGroup group{.template_id = static_cast<int32_t>(*id),
                       .count = static_cast<int32_t>(*count),
                       .hp_override = nullptr,
                       .spawn_point = std::nullopt};
  if (table.contains("at")) {
    const std::optional<std::string_view> name =
        table["at"].value_exact<std::string_view>();
    const auto found =
        name ? points.find(*name) : VoyageSpawnPoints::const_iterator{};
    if (!name || found == points.end()) {
      reader.Error(table, "at must name a [spawn.points] entry");
      return std::nullopt;
    }
    if (!VoyageFloorBelow(sea_field, found->second.x, found->second.y)) {
      reader.Error(table, std::format("spawn point {} has no floor below it "
                                      "in field {}",
                                      *name, sea_field));
      return std::nullopt;
    }
    group.spawn_point = found->second;
  }
  if (table.contains("hp")) {
    const std::optional<int64_t> hp =
        reader.Int(table, "hp", 1, kMaxVoyageMobHp);
    if (!hp) {
      return std::nullopt;
    }
    group.hp_override = mob::MakeOwnedMobTemplate(
        mob_template->WithCombatStats(
            mob_template->level(), *hp, mob_template->exp(),
            mob_template->pd_rate(), mob_template->md_rate()),
        {});
  }
  return group;
}

bool ReadVoyageWaves(VoyageDataReader& reader, const toml::table& route_table,
                     const VoyageData& data, const VoyageSpawnPoints& points,
                     const int32_t sea_field, VoyageRouteData& route) {
  const toml::array* waves = route_table["waves"].as_array();
  if (waves == nullptr || waves->empty()) {
    reader.Error(route_table, "waves = [...] needs at least one wave");
    return false;
  }
  const size_t errors_before = reader.errors().size();
  for (const toml::node& node : *waves) {
    const toml::table* table = node.as_table();
    if (table == nullptr) {
      reader.Error(node, "a wave must be a table");
      continue;
    }
    const std::optional<int64_t> seconds =
        reader.Int(*table, "seconds", 1, kMaxVoyageWaveSeconds);
    const int64_t repeat =
        table->contains("repeat")
            ? reader.Int(*table, "repeat", 1, kMaxVoyageWaveRepeat).value_or(1)
            : 1;
    VoyageWave wave;
    wave.halt = reader.Flag(*table, "halt");
    wave.stream = reader.Flag(*table, "stream");
    const toml::array* mobs = (*table)["mobs"].as_array();
    if (mobs == nullptr || mobs->empty() ||
        mobs->size() > kMaxVoyageWaveGroups) {
      reader.Error(*table, std::format("mobs = [...] needs 1..{} entries",
                                       kMaxVoyageWaveGroups));
      continue;
    }
    for (const toml::node& mob_node : *mobs) {
      const toml::table* mob_table = mob_node.as_table();
      if (mob_table == nullptr) {
        reader.Error(mob_node, "a mob must be { id = ..., count = ... }");
        continue;
      }
      if (std::optional<VoyageMobGroup> group =
              ReadVoyageMobGroup(reader, *mob_table, points, sea_field)) {
        wave.mob_count += group->count;
        wave.groups.push_back(std::move(*group));
      }
    }
    if (std::cmp_greater(wave.mob_count, data.max_live_mobs())) {
      reader.Error(*table, std::format("a wave spawns at most {} mobs",
                                       data.max_live_mobs()));
    }
    if (!seconds || reader.errors().size() != errors_before) {
      continue;
    }
    wave.limit = std::chrono::seconds(*seconds);
    for (int64_t run = 0; run < repeat; ++run) {
      route.waves.push_back(wave);
    }
  }
  if (route.waves.size() > kMaxVoyageRouteWaves) {
    reader.Error(route_table, std::format("a route runs at most {} waves",
                                          kMaxVoyageRouteWaves));
  }
  return reader.errors().size() == errors_before;
}

void SplitVoyageSailing(VoyageDataReader& reader, const toml::table& table,
                        const wz::CommerceLocal& local,
                        VoyageRouteData& route) {
  route.nominal = std::chrono::seconds(local.time_sec);
  std::chrono::milliseconds waves{};
  for (const VoyageWave& wave : route.waves) {
    waves += wave.limit;
  }
  if (waves > route.nominal) {
    reader.Error(
        table,
        std::format("destination {}: the waves take {} ms, past the "
                    "route's {} ms",
                    route.destination, waves.count(), route.nominal.count()));
    return;
  }
  const std::chrono::milliseconds sailing = route.nominal - waves;
  const auto gaps = static_cast<int64_t>(route.waves.size() + 1);
  route.sail_gap = sailing / gaps;
  route.last_sail_gap = route.sail_gap + sailing % gaps;
}

bool VoyageSpawnAreaFits(const VoyageSpawnArea& area, const int32_t field_id) {
  const int32_t middle = area.left + ((area.right - area.left) / 2);
  return std::ranges::all_of(
      std::array{area.left, middle, area.right},
      [&](const int32_t x) { return VoyageFloorBelow(field_id, x, area.top); });
}

VoyageSpawnPoints ReadVoyageSpawnPoints(VoyageDataReader& reader,
                                        const toml::table& root) {
  VoyageSpawnPoints points;
  const toml::node_view<const toml::node> node = root["spawn"]["points"];
  if (!node) {
    return points;
  }
  const toml::table* table = node.as_table();
  if (table == nullptr || table->size() > kMaxVoyageSpawnPoints) {
    reader.Error(
        std::format("[spawn.points] must be a table of at most {} "
                    "{{ x, y }} points",
                    kMaxVoyageSpawnPoints));
    return points;
  }
  for (const auto& [key, value] : *table) {
    const toml::table* point = value.as_table();
    if (point == nullptr) {
      reader.Error(value, "a spawn point must be { x = ..., y = ... }");
      continue;
    }
    const std::optional<int64_t> x = reader.Int(
        *point, "x", -kMaxVoyageSpawnCoordinate, kMaxVoyageSpawnCoordinate);
    const std::optional<int64_t> y = reader.Int(
        *point, "y", -kMaxVoyageSpawnCoordinate, kMaxVoyageSpawnCoordinate);
    if (x && y) {
      points.emplace(std::string(key.str()),
                     VoyageSpawnPoint{.x = static_cast<int32_t>(*x),
                                      .y = static_cast<int32_t>(*y)});
    }
  }
  return points;
}

std::optional<VoyageSpawnArea> ReadVoyageSpawnArea(VoyageDataReader& reader,
                                                   const toml::table& root) {
  const toml::table* table = root["spawn"].as_table();
  if (table == nullptr) {
    reader.Error("[spawn] with left, right and top is required");
    return std::nullopt;
  }
  const auto read = [&](const std::string_view key) {
    return reader.Int(*table, key, -kMaxVoyageSpawnCoordinate,
                      kMaxVoyageSpawnCoordinate);
  };
  const std::optional<int64_t> left = read("left");
  const std::optional<int64_t> right = read("right");
  const std::optional<int64_t> top = read("top");
  if (!left || !right || !top) {
    return std::nullopt;
  }
  if (*left >= *right) {
    reader.Error(*table, "left must be below right");
    return std::nullopt;
  }
  return VoyageSpawnArea{.left = static_cast<int32_t>(*left),
                         .right = static_cast<int32_t>(*right),
                         .top = static_cast<int32_t>(*top)};
}

void ReadVoyageRoutes(VoyageDataReader& reader, const toml::table& root,
                      const std::string_view key, const bool merchant_union,
                      const VoyageData& data, const VoyageSpawnPoints& points,
                      std::vector<VoyageRouteData>& routes) {
  const toml::array* list = root[key].as_array();
  if (list == nullptr) {
    reader.Error(std::format("[[{}]] routes are required", key));
    return;
  }
  for (const toml::node& node : *list) {
    const toml::table* table = node.as_table();
    if (table == nullptr) {
      reader.Error(node, std::format("[[{}]] holds a non-table", key));
      continue;
    }
    const std::optional<int64_t> destination = reader.Int(
        *table, "destination", 0, std::numeric_limits<uint8_t>::max());
    if (!destination) {
      continue;
    }
    VoyageRouteData route;
    route.destination = static_cast<uint8_t>(*destination);
    const wz::CommerceLocal* local =
        wz::CommerceInfo::Get().FindLocal(route.destination);
    if (local == nullptr) {
      reader.Error(*table, std::format("destination {} is not in commerce.img",
                                       route.destination));
      continue;
    }
    int32_t sea_field = constants::kMerchantUnionSeaField;
    if (merchant_union) {
      route.freight = static_cast<int32_t>(
          reader.Int(*table, "freight", 1, kMaxVoyageFreight).value_or(0));
    } else {
      const auto* const solo =
          std::ranges::find(constants::kSoloVoyageRoutes, route.destination,
                            &constants::VoyageRoute::destination);
      if (solo == constants::kSoloVoyageRoutes.end()) {
        reader.Error(*table, std::format("destination {} has no solo sea",
                                         route.destination));
        continue;
      }
      sea_field = solo->sea_field;
    }
    if (!VoyageSpawnAreaFits(data.spawn_area(), sea_field)) {
      reader.Error(
          *table,
          std::format("[spawn] has no floor below it in field {}", sea_field));
    }
    if (!ReadVoyageWaves(reader, *table, data, points, sea_field, route)) {
      continue;
    }
    SplitVoyageSailing(reader, *table, *local, route);
    if (std::ranges::contains(routes, route.destination,
                              &VoyageRouteData::destination)) {
      reader.Error(*table, std::format("destination {} is listed twice",
                                       route.destination));
      continue;
    }
    routes.push_back(std::move(route));
  }
  std::ranges::sort(routes, {}, &VoyageRouteData::destination);
}

}  // namespace

VoyageLoadResult VoyageData::Load(const std::filesystem::path& path) {
  VoyageLoadResult result;
  const std::string where = path.generic_string();
  toml::parse_result parsed = toml::parse_file(where);
  if (!parsed) {
    result.errors.push_back(std::format("{}:{}: {}", where,
                                        parsed.error().source().begin.line,
                                        parsed.error().description()));
    return result;
  }
  const toml::table root = std::move(parsed).table();
  VoyageDataReader reader(where);
  auto data = std::make_unique<VoyageData>();
  data->stream_interval_ = std::chrono::seconds(
      reader.Int(root, "stream_interval_seconds", 1, kMaxVoyageStreamSeconds)
          .value_or(1));
  data->max_live_mobs_ = static_cast<size_t>(
      reader
          .Int(root, "max_live_mobs", 1,
               static_cast<int64_t>(constants::kMaxVoyageWaveMobs))
          .value_or(1));
  if (const std::optional<VoyageSpawnArea> area =
          ReadVoyageSpawnArea(reader, root)) {
    data->spawn_area_ = *area;
  }
  const VoyageSpawnPoints points = ReadVoyageSpawnPoints(reader, root);
  ReadVoyageRoutes(reader, root, "solo", false, *data, points, data->solo_);
  ReadVoyageRoutes(reader, root, "merchant_union", true, *data, points,
                   data->merchant_union_);
  for (const constants::VoyageRoute& solo : constants::kSoloVoyageRoutes) {
    if (data->FindSolo(solo.destination) == nullptr) {
      reader.Error(
          std::format("solo destination {} has no route", solo.destination));
    }
  }
  for (const uint8_t destination :
       {constants::kGoldwayDestination, constants::kHunterswayDestination,
        constants::kSilkwayDestination}) {
    if (!std::ranges::contains(data->merchant_union_, destination,
                               &VoyageRouteData::destination)) {
      reader.Error(std::format("Merchant Union destination {} has no route",
                               destination));
    }
  }
  result.errors = std::move(reader.errors());
  if (!result.errors.empty()) {
    return result;
  }
  result.route_count = data->solo_.size() + data->merchant_union_.size();
  VoyageDataHolder& store = VoyageDataStore();
  const std::scoped_lock lock(store.mutex);
  store.loaded.push_back(std::move(data));
  store.current.store(store.loaded.back().get());
  return result;
}

const VoyageData* VoyageData::Get() {
  VoyageDataHolder& store = VoyageDataStore();
  std::call_once(store.lazy_load, [&store] {
    if (store.current.load() != nullptr) {
      return;
    }
    const std::filesystem::path path = VoyageDataPathFromEnvironment();
    const VoyageLoadResult result = Load(path);
    for (const std::string& error : result.errors) {
      util::LogError("[Voyage] {}", error);
    }
    if (result.errors.empty()) {
      util::LogInfo("[Voyage] {} routes from {}", result.route_count,
                    path.generic_string());
    } else {
      util::LogError("[Voyage] voyages are closed until {} loads",
                     path.generic_string());
    }
  });
  return store.current.load();
}

const VoyageRouteData* VoyageData::FindSolo(const uint8_t destination) const {
  const auto found = std::ranges::lower_bound(solo_, destination, {},
                                              &VoyageRouteData::destination);
  return found != solo_.end() && found->destination == destination ? &*found
                                                                   : nullptr;
}

std::filesystem::path VoyageDataPathFromEnvironment() {
  const char* data = std::getenv("LONEMS_DATA_DIR");
  const std::filesystem::path root =
      data != nullptr && *data != '\0' ? data : LONEMS_DATA_DIR;
  return root / kVoyageDataFile;
}

}  // namespace lonems::game::field
