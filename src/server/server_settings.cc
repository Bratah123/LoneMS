#include "server/server_settings.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <utility>
#include <vector>

#include "game/character/timed_record.h"
#include "game/constants/character/timed_record_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/job/job.h"
#include "server/server_config.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/toml_reader.h"
#include "world/world_id.h"

namespace lonems::server {

namespace {
/*
 * This is just a parser for data/server.toml DO NOT EDIT SETTINGS HERE
 * @author brandon
 */
// The highest EXP, meso, drop or NX multiplier the file may set
constexpr int64_t kMaxRate = 1000;
// The mob capacity and spawn rate multipliers the file may set
constexpr double kMinMobRate = 0.1;
constexpr double kMaxMobRate = 10.0;
constexpr int64_t kMaxPort = std::numeric_limits<uint16_t>::max();

// LoneClient's WSPConnect hook redirects only this Nexon /24
constexpr std::array<uint8_t, 3> kRedirectedNetwork = {8, 31, 99};

// The most channels one world may have
constexpr int64_t kMaxChannelsPerWorld = 20;
constexpr int64_t kWorldIdCount = 17;

constexpr std::array<std::string_view, 13> kFileKeys = {
    "public_address", "worlds",          "channels_per_world",
    "rates",          "ports",           "races",
    "gm_board",       "buffed_channels", "mob_maple_points",
    "reset",          "anti_macro",      "star_planet",
    "mob_aggro"};

constexpr std::array<std::string_view, 1> kAntiMacroKeys = {"auto_kills"};
constexpr std::array<std::string_view, 1> kStarPlanetKeys = {"channels"};

// An automatic test needs at least this many kills between two tests
constexpr int64_t kMaxAntiMacroAutoKills = 1000000;

constexpr std::array<std::string_view, 3> kResetKeys = {
    "daily_hour", "weekly_day", "weekly_hour"};

using ResetWeekday = std::pair<std::string_view, std::chrono::weekday>;

constexpr std::array<ResetWeekday, 7> kResetWeekdays = {{
    {"monday", std::chrono::Monday},
    {"tuesday", std::chrono::Tuesday},
    {"wednesday", std::chrono::Wednesday},
    {"thursday", std::chrono::Thursday},
    {"friday", std::chrono::Friday},
    {"saturday", std::chrono::Saturday},
    {"sunday", std::chrono::Sunday},
}};

std::string_view ResetWeekdayName(const std::chrono::weekday day) {
  for (const auto& [name, weekday] : kResetWeekdays) {
    if (weekday == day) {
      return name;
    }
  }
  return "unknown";
}

// OnUpdateGMBoard 0x16BCC60 compares the index as an int32
constexpr int64_t kMaxGmBoardIndex = std::numeric_limits<int32_t>::max();
// EncodeStr's u16 length prefix
constexpr size_t kMaxGmBoardUrlLength = std::numeric_limits<uint16_t>::max();

using game::job::Race;

using RaceKey = std::pair<std::string_view, Race>;

constexpr std::array<RaceKey, kRaceSelectCount> kRaceKeys = {{
    {"resistance", Race::kResistance},
    {"explorer", Race::kNormal},
    {"cygnus", Race::kCygnus},
    {"aran", Race::kAran},
    {"evan", Race::kEvan},
    {"mercedes", Race::kMercedes},
    {"demon_slayer", Race::kDSlayer},
    {"phantom", Race::kPhantom},
    {"dual_blade", Race::kDual},
    {"mihile", Race::kMichael},
    {"luminous", Race::kLuminous},
    {"kaiser", Race::kKaiser},
    {"angelic_buster", Race::kAngelicBurster},
    {"cannoneer", Race::kCannon},
    {"xenon", Race::kXenon},
    {"zero", Race::kZero},
    {"hidden", Race::kHidden},
    {"jett", Race::kJett},
    {"hayato", Race::kHayato},
    {"kanna", Race::kKanna},
    {"beast_tamer", Race::kBeastTamer},
}};

constexpr std::array<std::string_view, kRaceSelectCount> MakeRaceKeyNames() {
  std::array<std::string_view, kRaceSelectCount> names{};
  for (size_t index = 0; index < kRaceKeys.size(); ++index) {
    names.at(index) = kRaceKeys.at(index).first;
  }
  return names;
}

constexpr std::array<std::string_view, kRaceSelectCount> kRaceKeyNames =
    MakeRaceKeyNames();
constexpr std::array<std::string_view, 6> kRateKeys = {
    "exp", "meso", "drop", "nx", "mob_capacity", "mob_spawn_rate"};
constexpr std::array<std::string_view, 5> kPortKeys = {
    "login", "channel_base", "channel_world_stride", "cash_shop", "chat"};
constexpr std::array<std::string_view, 2> kGmBoardKeys = {"index", "url"};
constexpr std::array<std::string_view, 2> kBuffedChannelKeys = {"enabled",
                                                                "channels"};
constexpr std::array<std::string_view, 6> kMobMaplePointKeys = {
    "enabled",
    "chance_percent",
    "spread_percent",
    "party_share_percent",
    "party_bonus_percent",
    "party_bonus_max_percent"};
constexpr int32_t kMinMobMaplePointChancePercent = 1;

bool BoolFromEnvironment(const char* const name, const bool default_value) {
  const char* value = std::getenv(name);
  if (value == nullptr) {
    return default_value;
  }
  const std::string_view trimmed = util::TrimAscii(value);
  if (trimmed.empty()) {
    return default_value;
  }
  if (trimmed == "0" || util::EqualsIgnoreCase(trimmed, "false") ||
      util::EqualsIgnoreCase(trimmed, "off")) {
    return false;
  }
  if (trimmed == "1" || util::EqualsIgnoreCase(trimmed, "true") ||
      util::EqualsIgnoreCase(trimmed, "on")) {
    return true;
  }
  util::LogWarn("[Settings] Unknown {} '{}'; using {}.", name, trimmed,
                default_value ? "on" : "off");
  return default_value;
}

ServerSettings& MutableSettings() {
  static ServerSettings settings;
  return settings;
}

class SettingsLoader : public util::TomlReader<ServerSettingsLoadError> {
 public:
  SettingsLoader(std::string path, ServerSettingsLoadResult& result)
      : TomlReader(std::move(path), result.errors, result.warnings) {}

  void Warn(const toml::source_region& source, const std::string_view message) {
    TomlReader::Warn(static_cast<int32_t>(source.begin.line), message);
  }

  const toml::table* Table(const toml::table& root,
                           const std::string_view key) {
    const toml::node* node = root.get(key);
    if (node == nullptr) {
      return nullptr;
    }
    const toml::table* table = node->as_table();
    if (table == nullptr) {
      Error(node->source(), key, std::format("must be a [{}] table", key));
    }
    return table;
  }

  template <typename T>
  void Int(const toml::table& table, const std::string_view key,
           const int64_t min, const int64_t max, T& out) {
    if (const std::optional<T> value =
            TomlReader::Int<T>(table, key, min, max)) {
      out = *value;
    }
  }

  void Double(const toml::table& table, const std::string_view key,
              const double min, const double max, double& out) {
    const std::optional<double> value = TomlReader::Double(table, key);
    if (!value) {
      return;
    }
    if (*value < min || *value > max) {
      Error(*table.get(key), key,
            std::format("{} is out of range {}..{}", *value, min, max));
      return;
    }
    out = *value;
  }

  void Bool(const toml::table& table, const std::string_view key, bool& out) {
    if (const std::optional<bool> value = TomlReader::Bool(table, key)) {
      out = *value;
    }
  }

  void BuffedChannels(const toml::table& root, ServerSettings& settings) {
    const toml::table* table = Table(root, "buffed_channels");
    const toml::node* channels = nullptr;
    if (table != nullptr) {
      CheckKeys(*table, kBuffedChannelKeys, "[buffed_channels]");
      Bool(*table, "enabled", settings.buffed_channels_enabled);
      channels = table->get("channels");
    }
    if (channels != nullptr) {
      const toml::array* array = channels->as_array();
      if (array == nullptr) {
        Error(channels->source(), "buffed_channels.channels",
              "must be a list of channel numbers, like [1, 2]");
        return;
      }
      settings.buffed_channels.clear();
      for (const toml::node& entry : *array) {
        const std::optional<int64_t> channel = entry.value_exact<int64_t>();
        if (!channel || *channel < 1 ||
            std::cmp_greater(*channel, settings.channels_per_world)) {
          Error(entry.source(), "buffed_channels.channels",
                std::format("must be an integer from 1 to {}",
                            settings.channels_per_world));
        } else if (std::ranges::contains(settings.buffed_channels, *channel)) {
          Error(entry.source(), "buffed_channels.channels",
                std::format("channel {} is listed twice", *channel));
        } else {
          settings.buffed_channels.push_back(static_cast<uint8_t>(*channel));
        }
      }
    } else {
      std::erase_if(settings.buffed_channels,
                    [&settings](const uint8_t channel) {
                      return channel > settings.channels_per_world;
                    });
    }
    const toml::source_region& source =
        channels != nullptr ? channels->source() : root.source();
    if (settings.buffed_channels_enabled && settings.buffed_channels.empty()) {
      Error(source, "buffed_channels.channels",
            "must not be empty when buffed channels are enabled");
    }
  }

  void Address(const toml::table& root, std::array<uint8_t, 4>& out) {
    const toml::node* node = root.get("public_address");
    if (node == nullptr) {
      return;
    }
    const std::optional<std::string_view> text =
        node->value_exact<std::string_view>();
    const std::optional<std::array<uint8_t, 4>> address =
        text ? ParseIpv4(*text) : std::nullopt;
    if (!address) {
      Error(node->source(), "public_address",
            "must be a dotted IPv4 string, like \"8.31.99.141\"");
      return;
    }
    if (IsUnreachableAddress(*address)) {
      Error(node->source(), "public_address",
            std::format("{} is a loopback, private or reserved address, and "
                        "every client is remote",
                        *text));
      return;
    }
    if (!std::ranges::equal(std::span(*address).first(3), kRedirectedNetwork)) {
      Warn(node->source(),
           std::format("public_address {} is outside 8.31.99.0/24, which is "
                       "the only range LoneClient redirects",
                       *text));
    }
    out = *address;
  }

  void Worlds(const toml::table& root, std::vector<world::WorldId>& out) {
    const toml::node* node = root.get("worlds");
    if (node == nullptr) {
      return;
    }
    const toml::array* array = node->as_array();
    if (array == nullptr || array->empty()) {
      Error(node->source(), "worlds",
            "must be a list of world names, like [\"Scania\"]");
      return;
    }
    std::vector<world::WorldId> worlds;
    for (const toml::node& entry : *array) {
      const std::optional<std::string_view> name =
          entry.value_exact<std::string_view>();
      std::optional<world::WorldId> found;
      for (int64_t id = 0; name && id < kWorldIdCount; ++id) {
        const auto world_id = static_cast<world::WorldId>(id);
        if (util::EqualsIgnoreCase(*name, world::WorldName(world_id))) {
          found = world_id;
        }
      }
      if (!found) {
        Error(entry.source(), "worlds",
              "must be a world name from Scania to Renegades");
      } else if (std::ranges::contains(worlds, *found)) {
        Error(entry.source(), "worlds",
              std::format("{} is listed twice", world::WorldName(*found)));
      } else {
        worlds.push_back(*found);
      }
    }
    out = std::move(worlds);
  }

  void Races(const toml::table& races,
             std::array<bool, kRaceSelectCount>& out) {
    CheckKeys(races, kRaceKeyNames, "[races]");
    for (const auto& [key, race] : kRaceKeys) {
      const toml::node* node = races.get(key);
      if (node == nullptr) {
        continue;
      }
      if (const std::optional<bool> enabled = node->value_exact<bool>()) {
        out.at(static_cast<size_t>(std::to_underlying(race))) = *enabled;
      } else {
        Error(node->source(), key, "must be true or false");
      }
    }
  }

  void GmBoard(const toml::table& board, ServerSettings& settings) {
    CheckKeys(board, kGmBoardKeys, "[gm_board]");
    Int(board, "index", 0, kMaxGmBoardIndex, settings.gm_board_index);
    const toml::node* node = board.get("url");
    if (node != nullptr) {
      const std::optional<std::string_view> url =
          node->value_exact<std::string_view>();
      if (!url || !(url->empty() || url->starts_with("http://") ||
                    url->starts_with("https://"))) {
        Error(node->source(), "url",
              "must be an http:// or https:// address, or empty");
      } else if (url->size() > kMaxGmBoardUrlLength) {
        Error(
            node->source(), "url",
            std::format("is longer than {} characters", kMaxGmBoardUrlLength));
      } else {
        settings.gm_board_url = std::string(*url);
      }
    }
    if (settings.gm_board_index > 0 && settings.gm_board_url.empty()) {
      Error(board.source(), "url",
            "is needed when index is above 0, the letter shows that page");
    }
  }

  void Reset(const toml::table& reset, game::character::TimedRecordReset& out) {
    CheckKeys(reset, kResetKeys, "[reset]");
    Int(reset, "daily_hour", 0, game::constants::kMaxTimedRecordResetHour,
        out.daily_hour);
    Int(reset, "weekly_hour", 0, game::constants::kMaxTimedRecordResetHour,
        out.weekly_hour);
    const toml::node* node = reset.get("weekly_day");
    if (node == nullptr) {
      return;
    }
    const std::optional<std::string_view> name =
        node->value_exact<std::string_view>();
    const auto* const found =
        name ? std::ranges::find_if(kResetWeekdays,
                                    [&name](const ResetWeekday& entry) {
                                      return util::EqualsIgnoreCase(
                                          *name, entry.first);
                                    })
             : kResetWeekdays.end();
    if (found == kResetWeekdays.end()) {
      Error(node->source(), "weekly_day",
            R"(must be a weekday name from "monday" to "sunday")");
      return;
    }
    out.weekly_day = found->second;
  }

 private:
  static std::optional<std::array<uint8_t, 4>> ParseIpv4(
      std::string_view text) {
    std::array<uint8_t, 4> address{};
    for (size_t index = 0; index < address.size(); ++index) {
      if (index > 0) {
        if (text.empty() || text.front() != '.') {
          return std::nullopt;
        }
        text.remove_prefix(1);
      }
      unsigned value = 0;
      const auto [end, error] =
          std::from_chars(text.data(), text.data() + text.size(), value);
      const auto digits = static_cast<size_t>(end - text.data());
      if (error != std::errc() || digits == 0 || digits > 3 ||
          value > std::numeric_limits<uint8_t>::max()) {
        return std::nullopt;
      }
      address[index] = static_cast<uint8_t>(value);
      text.remove_prefix(digits);
    }
    if (!text.empty()) {
      return std::nullopt;
    }
    return address;
  }

  // 0/8, 10/8, 127/8, 169.254/16, 172.16/12, 192.168/16 and 224/3 and up
  static bool IsUnreachableAddress(const std::array<uint8_t, 4>& address) {
    const uint8_t first = address[0];
    const uint8_t second = address[1];
    return first == 0 || first == 10 || first == 127 || first >= 224 ||
           (first == 169 && second == 254) ||
           (first == 172 && second >= 16 && second <= 31) ||
           (first == 192 && second == 168);
  }
};

void CheckPorts(SettingsLoader& loader, const toml::source_region& source,
                const ServerSettings& settings) {
  std::vector<std::pair<uint32_t, std::string>> ports;
  ports.emplace_back(settings.login_port, "login");
  ports.emplace_back(settings.cash_shop_port, "cash_shop");
  ports.emplace_back(settings.chat_port, "chat");
  for (const world::WorldId world_id : settings.worlds) {
    for (uint8_t channel_id = 0; channel_id < settings.channels_per_world;
         ++channel_id) {
      const uint32_t port = settings.channel_port_base +
                            (uint32_t{std::to_underlying(world_id)} *
                             settings.channel_port_world_stride) +
                            channel_id;
      ports.emplace_back(
          port, std::format("{} channel {}", world::WorldName(world_id),
                            channel_id + 1));
    }
  }
  for (size_t index = 0; index < ports.size(); ++index) {
    const auto& [port, name] = ports[index];
    if (port > kMaxPort) {
      loader.Error(
          source, "channel_base",
          std::format("{} gets port {}, above {}", name, port, kMaxPort));
    }
    for (size_t other = 0; other < index; ++other) {
      if (ports[other].first == port) {
        loader.Error(source, "ports",
                     std::format("{} and {} both use port {}",
                                 ports[other].second, name, port));
      }
    }
  }
}

}  // namespace

bool LogPacketsEnabled() {
  static const bool enabled =
      BoolFromEnvironment("LONEMS_LOG_PACKETS", kLogPackets);
  return enabled;
}

bool LogMovementPacketsEnabled() {
  static const bool enabled =
      BoolFromEnvironment("LONEMS_LOG_MOVEMENT_PACKETS", kLogMovementPackets);
  return enabled;
}

std::array<bool, kRaceSelectCount> DefaultEnabledRaces() {
  std::array<bool, kRaceSelectCount> races{};
  races.at(static_cast<size_t>(std::to_underlying(Race::kNormal))) = true;
  return races;
}

bool ServerSettings::IsRaceEnabled(const int32_t race) const {
  return race >= 0 && static_cast<size_t>(race) < enabled_races.size() &&
         enabled_races.at(static_cast<size_t>(race));
}

int32_t ServerSettings::ApplyNxRate(const int32_t earned) const {
  return util::ClampToInt32(int64_t{earned} * nx_rate);
}

bool ServerSettings::IsBuffedChannel(const uint8_t channel_id) const {
  return buffed_channels_enabled && channel_id < channels_per_world &&
         std::ranges::contains(buffed_channels, int32_t{channel_id} + 1);
}

uint8_t ServerSettings::StarPlanetChannelCount() const {
  if (channels_per_world <= game::constants::kStarPlanetFirstChannel) {
    return 0;
  }
  return std::min(
      star_planet_channels,
      static_cast<uint8_t>(channels_per_world -
                           game::constants::kStarPlanetFirstChannel));
}

bool ServerSettings::IsStarPlanetChannel(const uint8_t channel_id) const {
  return channel_id >= game::constants::kStarPlanetFirstChannel &&
         channel_id - game::constants::kStarPlanetFirstChannel <
             StarPlanetChannelCount();
}

RaceSelectOrder ServerSettings::MakeRaceSelectOrder() const {
  RaceSelectOrder order;
  for (size_t race = 0; race < order.races.size(); ++race) {
    order.races.at(race).enabled = enabled_races.at(race);
  }
  return order;
}

uint16_t ServerSettings::ChannelPort(const world::WorldId world_id,
                                     const uint8_t channel_id) const {
  return static_cast<uint16_t>(
      channel_port_base +
      (std::to_underlying(world_id) * channel_port_world_stride) + channel_id);
}

std::string ServerSettingsLoadError::ToString() const {
  return key.empty() ? std::format("{}:{}: {}", path, line, message)
                     : std::format("{}:{}: {}: {}", path, line, key, message);
}

std::filesystem::path ServerSettingsPathFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_SERVER_CONFIG", "server.toml");
}

ServerSettingsLoadResult LoadServerSettings(const std::filesystem::path& path) {
  ServerSettingsLoadResult result;
  SettingsLoader loader(path.generic_string(), result);
  std::error_code error;
  if (!std::filesystem::is_regular_file(path, error)) {
    loader.Error(toml::source_region{}, "",
                 "the server settings file is missing");
    return result;
  }
  toml::parse_result parsed = toml::parse_file(loader.path());
  if (!parsed) {
    const toml::parse_error& parse_error = parsed.error();
    loader.Error(parse_error.source(), "", parse_error.description());
    return result;
  }
  const toml::table& root = parsed.table();
  ServerSettings settings;
  loader.CheckKeys(root, kFileKeys, "the file");
  loader.Address(root, settings.public_address);
  loader.Worlds(root, settings.worlds);
  loader.Int(root, "channels_per_world", 1, kMaxChannelsPerWorld,
             settings.channels_per_world);
  loader.BuffedChannels(root, settings);
  loader.Bool(root, "mob_aggro", settings.mob_aggro);
  if (const toml::table* points = loader.Table(root, "mob_maple_points")) {
    loader.CheckKeys(*points, kMobMaplePointKeys, "[mob_maple_points]");
    loader.Bool(*points, "enabled", settings.mob_maple_points_enabled);
    loader.Int(*points, "chance_percent", kMinMobMaplePointChancePercent,
               util::kPercent32, settings.mob_maple_point_chance_percent);
    loader.Int(*points, "spread_percent", 0, util::kPercent,
               settings.mob_maple_point_spread_percent);
    loader.Int(*points, "party_share_percent", 0, util::kPercent,
               settings.mob_maple_point_party_share_percent);
    loader.Int(*points, "party_bonus_percent", 0, util::kPercent,
               settings.mob_maple_point_party_bonus_percent);
    loader.Int(*points, "party_bonus_max_percent", 0, util::kPercent,
               settings.mob_maple_point_party_bonus_max_percent);
  }
  if (const toml::table* anti_macro = loader.Table(root, "anti_macro")) {
    loader.CheckKeys(*anti_macro, kAntiMacroKeys, "[anti_macro]");
    loader.Int(*anti_macro, "auto_kills", 0, kMaxAntiMacroAutoKills,
               settings.anti_macro_auto_kills);
  }
  if (const toml::table* star_planet = loader.Table(root, "star_planet")) {
    loader.CheckKeys(*star_planet, kStarPlanetKeys, "[star_planet]");
    loader.Int(*star_planet, "channels", 0,
               game::constants::kStarPlanetMaxChannels,
               settings.star_planet_channels);
  }
  if (settings.star_planet_channels > settings.StarPlanetChannelCount()) {
    result.warnings.push_back(std::format(
        "star_planet.channels {} needs channels_per_world {}, {} channel(s) "
        "open",
        settings.star_planet_channels,
        settings.star_planet_channels +
            game::constants::kStarPlanetFirstChannel,
        settings.StarPlanetChannelCount()));
  }
  if (const toml::table* races = loader.Table(root, "races")) {
    loader.Races(*races, settings.enabled_races);
  }
  if (std::ranges::none_of(settings.enabled_races,
                           [](const bool enabled) { return enabled; })) {
    loader.Error(toml::source_region{}, "races",
                 "every race is off, so no character can be created");
  }
  if (const toml::table* rates = loader.Table(root, "rates")) {
    loader.CheckKeys(*rates, kRateKeys, "[rates]");
    loader.Int(*rates, "exp", 1, kMaxRate, settings.exp_rate);
    loader.Int(*rates, "meso", 1, kMaxRate, settings.meso_rate);
    loader.Int(*rates, "drop", 1, kMaxRate, settings.drop_rate);
    loader.Int(*rates, "nx", 1, kMaxRate, settings.nx_rate);
    loader.Double(*rates, "mob_capacity", kMinMobRate, kMaxMobRate,
                  settings.mob_capacity_rate);
    loader.Double(*rates, "mob_spawn_rate", kMinMobRate, kMaxMobRate,
                  settings.mob_spawn_rate);
  }
  if (const toml::table* ports = loader.Table(root, "ports")) {
    loader.CheckKeys(*ports, kPortKeys, "[ports]");
    loader.Int(*ports, "login", 1, kMaxPort, settings.login_port);
    loader.Int(*ports, "channel_base", 1, kMaxPort, settings.channel_port_base);
    loader.Int(*ports, "channel_world_stride", 0, kMaxPort,
               settings.channel_port_world_stride);
    loader.Int(*ports, "cash_shop", 1, kMaxPort, settings.cash_shop_port);
    loader.Int(*ports, "chat", 1, kMaxPort, settings.chat_port);
  }
  if (const toml::table* board = loader.Table(root, "gm_board")) {
    loader.GmBoard(*board, settings);
  }
  if (const toml::table* reset = loader.Table(root, "reset")) {
    loader.Reset(*reset, settings.reset);
  }
  CheckPorts(loader, root.source(), settings);
  if (result.errors.empty()) {
    result.settings = settings;
  }
  return result;
}

void InitServerSettings() {
  const std::filesystem::path path = ServerSettingsPathFromEnvironment();
  const ServerSettingsLoadResult result = LoadServerSettings(path);
  for (const ServerSettingsLoadError& error : result.errors) {
    util::LogError("[Settings] {}", error.ToString());
  }
  if (!result.settings) {
    throw std::runtime_error("the server settings failed to load");
  }
  for (const std::string& warning : result.warnings) {
    util::LogWarn("[Settings] {}", warning);
  }
  SetServerSettings(*result.settings);
  const ServerSettings& settings = GetServerSettings();
  game::character::SetTimedRecordReset(settings.reset);
  std::string worlds;
  for (const world::WorldId world_id : settings.worlds) {
    worlds += worlds.empty() ? "" : ", ";
    worlds += world::WorldName(world_id);
  }
  std::string races;
  for (const auto& [key, race] : kRaceKeys) {
    if (settings.enabled_races.at(
            static_cast<size_t>(std::to_underlying(race)))) {
      races += races.empty() ? "" : ", ";
      races += key;
    }
  }
  std::string buffed_channels;
  for (const uint8_t channel : settings.buffed_channels) {
    buffed_channels += buffed_channels.empty() ? "" : ", ";
    buffed_channels += std::to_string(channel);
  }
  util::LogInfo(
      "Settings from {}: worlds {} with {} channels each, public address "
      "{}.{}.{}.{}, login port {}, channel ports from {}, cash shop port {}, "
      "chat port {}, rates EXP x{} meso x{} drop x{} NX x{} mob capacity x{} "
      "mob spawn x{}, mob aggro {}, races {}, "
      "GM board {}, buffed channels {} [{}], mob Maple Points {} on {}% of "
      "kills +/-{}% "
      "(party share {}%, "
      "top damager +{}% per member up to {}%), Lie Detector "
      "every {} kills, Star Planet channels {}, daily reset "
      "{:02}:00 UTC, weekly reset {} {:02}:00 UTC.",
      path.generic_string(), worlds, settings.channels_per_world,
      settings.public_address[0], settings.public_address[1],
      settings.public_address[2], settings.public_address[3],
      settings.login_port, settings.channel_port_base, settings.cash_shop_port,
      settings.chat_port, settings.exp_rate, settings.meso_rate,
      settings.drop_rate, settings.nx_rate, settings.mob_capacity_rate,
      settings.mob_spawn_rate, settings.mob_aggro ? "on" : "off", races,
      settings.gm_board_index == 0
          ? std::string("off")
          : std::format("{} at {}", settings.gm_board_index,
                        settings.gm_board_url),
      settings.buffed_channels_enabled ? "on" : "off", buffed_channels,
      settings.mob_maple_points_enabled ? "on" : "off",
      settings.mob_maple_point_chance_percent,
      settings.mob_maple_point_spread_percent,
      settings.mob_maple_point_party_share_percent,
      settings.mob_maple_point_party_bonus_percent,
      settings.mob_maple_point_party_bonus_max_percent,
      settings.anti_macro_auto_kills, settings.StarPlanetChannelCount(),
      settings.reset.daily_hour, ResetWeekdayName(settings.reset.weekly_day),
      settings.reset.weekly_hour);
}

const ServerSettings& GetServerSettings() { return MutableSettings(); }

void SetServerSettings(const ServerSettings& settings) {
  MutableSettings() = settings;
}

}  // namespace lonems::server
