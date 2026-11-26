#ifndef LONEMS_SERVER_SERVER_SETTINGS_H_
#define LONEMS_SERVER_SERVER_SETTINGS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "game/character/timed_record.h"
#include "game/job/job.h"
#include "server/server_config.h"
#include "world/world_id.h"

namespace lonems::server {

// Indexed by game::job::Race. Only explorers are on by default
[[nodiscard]] std::array<bool, kRaceSelectCount> DefaultEnabledRaces();

// The values data/server.toml sets. The defaults are what a missing key gets
struct ServerSettings {
  // OnSelectCharacterResult 0x9E0960: the IPv4 the client connects to, in order
  // The protected client self-destructs on a non-Nexon migrate address
  std::array<uint8_t, 4> public_address = {8, 31, 99, 141};
  uint16_t login_port = 8484;
  uint16_t channel_port_base = 8585;
  uint16_t channel_port_world_stride = 100;
  uint16_t cash_shop_port = 8786;
  // OnSelectCharacterResult 0x9E0B9C hands it to CChatSocket::SetAddr
  uint16_t chat_port = 8483;
  int32_t exp_rate = 1;
  int32_t meso_rate = 1;
  int32_t drop_rate = 1;
  // Multiplies Maple Points and NX Credit earned in play, never charges
  int32_t nx_rate = 1;
  // Scales a shared field's mob capacity and its mobTime 0 lives
  double mob_capacity_rate = 1.0;
  // Divides a shared field's mob refill interval
  double mob_spawn_rate = 1.0;
  std::vector<world::WorldId> worlds = {world::WorldId::kScania};
  uint8_t channels_per_world = 3;
  bool mob_aggro = false;
  bool buffed_channels_enabled = true;
  std::vector<uint8_t> buffed_channels = {1, 2};
  bool mob_maple_points_enabled = true;
  // The chance a kill pays Maple Points at all, rolled once per kill
  int32_t mob_maple_point_chance_percent = 100;
  int32_t mob_maple_point_spread_percent = 20;
  int32_t mob_maple_point_party_share_percent = 100;
  int32_t mob_maple_point_party_bonus_percent = 5;
  int32_t mob_maple_point_party_bonus_max_percent = 10;
  // Kills between automatic Lie Detector tests, 0 turns them off
  int32_t anti_macro_auto_kills = 0;
  // Star Planet channels asked for, before the channels_per_world cut
  uint8_t star_planet_channels = 1;
  // False locks the race on race select and refuses its CP 73
  std::array<bool, kRaceSelectCount> enabled_races = DefaultEnabledRaces();
  // OnUpdateGMBoard 0x16BCC60 -> CWvsContext+27248, 0 never notifies
  int32_t gm_board_index = 0;
  // OnUpdateGMBoard 0x16BCC60 -> CWvsContext+27944, the letter's web page
  std::string gm_board_url;
  game::character::TimedRecordReset reset;

  [[nodiscard]] uint16_t ChannelPort(world::WorldId world_id,
                                     uint8_t channel_id) const;
  [[nodiscard]] size_t channel_count() const {
    return worlds.size() * channels_per_world;
  }
  [[nodiscard]] bool IsRaceEnabled(int32_t race) const;
  [[nodiscard]] bool IsBuffedChannel(uint8_t channel_id) const;
  [[nodiscard]] int32_t ApplyNxRate(int32_t earned) const;
  // The world's channel ids 2 .. count + 1, 0 when Star Planet is closed
  [[nodiscard]] uint8_t StarPlanetChannelCount() const;
  [[nodiscard]] bool IsStarPlanetOpen() const {
    return StarPlanetChannelCount() > 0;
  }
  [[nodiscard]] bool IsStarPlanetChannel(uint8_t channel_id) const;
  // CLogin+1388 starts all false, so without this table every race is locked
  [[nodiscard]] RaceSelectOrder MakeRaceSelectOrder() const;
};

struct ServerSettingsLoadError {
  std::string path;
  int32_t line = 0;
  std::string key;
  std::string message;

  [[nodiscard]] std::string ToString() const;
};

struct ServerSettingsLoadResult {
  std::optional<ServerSettings> settings;
  std::vector<ServerSettingsLoadError> errors;
  std::vector<std::string> warnings;
};

// LONEMS_SERVER_CONFIG, else server.toml under LONEMS_DATA_DIR
[[nodiscard]] std::filesystem::path ServerSettingsPathFromEnvironment();

// Errors leave settings empty
[[nodiscard]] ServerSettingsLoadResult LoadServerSettings(
    const std::filesystem::path& path);

// Loads the environment's file, logs it and sets it. Throws on an error
void InitServerSettings();

// The settings every role reads. Defaults until SetServerSettings runs
[[nodiscard]] const ServerSettings& GetServerSettings();

// Called once before any thread starts, never afterwards
void SetServerSettings(const ServerSettings& settings);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SERVER_SETTINGS_H_
