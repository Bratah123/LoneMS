#ifndef LONEMS_SERVER_SERVER_CONFIG_H_
#define LONEMS_SERVER_SERVER_CONFIG_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "game/character/job.h"
#include "world/world_id.h"

namespace lonems::server {

inline constexpr uint16_t kLoginPort = 8484;
inline constexpr uint16_t kChannelPortBase = 8585;
inline constexpr uint16_t kChannelPortWorldStride = 100;
inline constexpr uint16_t kCashShopPort = 8786;
// OnSelectCharacterResult 0x9E0960: the IPv4 the client connects to, in order
// The protected client self-destructs on a non-Nexon migrate address
inline constexpr std::array<uint8_t, 4> kPublicAddress = {8, 31, 99, 141};
// OnSelectCharacterResult 0x9E0A4D: CWvsContext m_bPremium (PC room bonus)
inline constexpr bool kPremium = false;
// OnSelectCharacterResult 0x9E0A53: CWvsContext m_ulPremiumArgument
inline constexpr uint32_t kPremiumArgument = 0;
inline constexpr std::array kWorlds = {world::WorldId::kScania};
inline constexpr uint8_t kWorldCount = kWorlds.size();
inline constexpr uint8_t kChannelsPerWorld = 3;

// Users one channel holds. CheckUserLimitResult reports a full world past it
inline constexpr int32_t kChannelUserCapacity = 1000;
// World load percent at which CheckUserLimitResult shows StringPool 1785
inline constexpr int32_t kHighPopulationPercent = 80;
// World load percents for UI.wz Login.img/WorldNotice/Populated/1, /2, /3
inline constexpr std::array<int32_t, 3> kPopulateLevelPercents = {50, 70, 90};

inline constexpr int32_t kExpRate = 1;
inline constexpr int32_t kMesoRate = 1;
inline constexpr int32_t kDropRate = 1;

// sub_16BCEE0 opens CUI10thAnniversaryStreaming inside this window, Unix ms
// 0 to 0 means no show is scheduled
inline constexpr int64_t kMapleTvShowStartMillis = 0;
inline constexpr int64_t kMapleTvShowEndMillis = 0;

inline constexpr bool kLogPackets = true;
// Movement and other per-tick packets, formatted only when this is on
inline constexpr bool kLogMovementPackets = false;

inline constexpr std::chrono::minutes kScriptAnswerTimeout{5};
inline constexpr std::chrono::milliseconds kScriptResumeBudget{50};
inline constexpr size_t kScriptVmMemoryLimit = size_t{64} << 20U;
// CClientSocket_OnCheckAliveAck 0x612C70 answers kAliveReq with kAliveAck
inline constexpr std::chrono::seconds kAliveInterval{30};
inline constexpr std::chrono::seconds kIdleTimeout{90};
// How often the log file gets a line of send counters
inline constexpr std::chrono::seconds kSendStatsLogInterval{10};
inline constexpr bool kAutoRegister = true;
inline constexpr bool kEnablePin = false;
inline constexpr bool kEnablePic = true;

// SetViewWorldButtonMakeShining 0x9ED740: a negative count hides both buttons
inline constexpr int32_t kStarPlanetDisabled = -1;

// CLogin+0x540 m_nShiningStarCount: 0 BtMakeShiningStar, >0 BtEnterStarPlanet
inline constexpr int32_t kShiningStarCount = kStarPlanetDisabled;

// CLogin::OnCheckPasswordResult loop -> sub_9CD3D0 (CWvsContext+31340)
inline constexpr size_t kRaceSelectCount = 21;

// sub_9F8E30 locked-race dialog: 2 StringPool 10132, 3 10133, else 10131
inline constexpr uint16_t kDisabledRaceReasonDefault = 0;

// This is the "Job/Classes" selection
struct RaceSelectEntry {
  bool enabled = false;
  uint16_t disabled_race_reason = kDisabledRaceReasonDefault;
};

struct RaceSelectOrder {
  uint8_t race_select_order = 0;
  std::array<RaceSelectEntry, kRaceSelectCount> races{};
};

// False locks the race on race select and refuses its CP 73
inline constexpr bool kEnableResistance = false;
inline constexpr bool kEnableExplorer = true;
inline constexpr bool kEnableCygnus = false;
inline constexpr bool kEnableAran = false;
inline constexpr bool kEnableEvan = false;
inline constexpr bool kEnableMercedes = false;
inline constexpr bool kEnableDemonSlayer = false;
inline constexpr bool kEnablePhantom = false;
inline constexpr bool kEnableDualBlade = false;
inline constexpr bool kEnableMihile = false;
inline constexpr bool kEnableLuminous = false;
inline constexpr bool kEnableKaiser = false;
inline constexpr bool kEnableAngelicBuster = false;
inline constexpr bool kEnableCannoneer = false;
inline constexpr bool kEnableXenon = false;
inline constexpr bool kEnableZero = false;
inline constexpr bool kEnableHidden = false;
inline constexpr bool kEnableJett = false;
inline constexpr bool kEnableHayato = false;
inline constexpr bool kEnableKanna = false;
inline constexpr bool kEnableBeastTamer = false;

constexpr std::array<bool, kRaceSelectCount> MakeEnabledRaces() {
  using game::character::Race;
  std::array<bool, kRaceSelectCount> races{};
  const auto set = [&races](const Race race, const bool enabled) {
    races.at(static_cast<size_t>(race)) = enabled;
  };
  set(Race::kResistance, kEnableResistance);
  set(Race::kNormal, kEnableExplorer);
  set(Race::kCygnus, kEnableCygnus);
  set(Race::kAran, kEnableAran);
  set(Race::kEvan, kEnableEvan);
  set(Race::kMercedes, kEnableMercedes);
  set(Race::kDSlayer, kEnableDemonSlayer);
  set(Race::kPhantom, kEnablePhantom);
  set(Race::kDual, kEnableDualBlade);
  set(Race::kMichael, kEnableMihile);
  set(Race::kLuminous, kEnableLuminous);
  set(Race::kKaiser, kEnableKaiser);
  set(Race::kAngelicBurster, kEnableAngelicBuster);
  set(Race::kCannon, kEnableCannoneer);
  set(Race::kXenon, kEnableXenon);
  set(Race::kZero, kEnableZero);
  set(Race::kHidden, kEnableHidden);
  set(Race::kJett, kEnableJett);
  set(Race::kHayato, kEnableHayato);
  set(Race::kKanna, kEnableKanna);
  set(Race::kBeastTamer, kEnableBeastTamer);
  return races;
}

// Indexed by game::character::Race, RACE_SELECT_* 0 to 20
inline constexpr std::array<bool, kRaceSelectCount> kEnabledRaces =
    MakeEnabledRaces();

[[nodiscard]] constexpr bool IsRaceEnabled(const int32_t race) {
  return race >= 0 && static_cast<size_t>(race) < kEnabledRaces.size() &&
         kEnabledRaces[static_cast<size_t>(race)];
}

constexpr RaceSelectOrder MakeRaceSelectOrder() {
  RaceSelectOrder order;
  for (size_t race = 0; race < order.races.size(); ++race) {
    order.races[race].enabled = kEnabledRaces[race];
  }
  return order;
}

// CLogin+1388 starts all false, so without this table every race is locked
inline constexpr std::optional kRaceSelectOrder = MakeRaceSelectOrder();

// OnSelectWorldResult 0x9DF240 -> CLogin m_bQuerySSNOnCreateNewCharacter
inline constexpr bool kQuerySsnOnCreateNewCharacter = false;

// OnSelectWorldResult: m_nEventNewCharJob keeps only 3xxx jobs, else -1
inline constexpr int32_t kNoEventNewCharJob = -1;

// CLogin m_nEventNewCharJob: the job a creation event offers, if any
inline constexpr int32_t kEventNewCharJob = kNoEventNewCharJob;

inline constexpr size_t kDatabaseConnectionCount = 4;
inline constexpr size_t kMaxNetworkThreads = 4;
inline constexpr size_t kCoresPerNetworkThread = 8;
// Each Argon2id hash holds 19 MiB, so this caps hashing memory
inline constexpr size_t kMaxPasswordHashThreads = 8;
inline constexpr size_t kCoresPerPasswordHashThread = 4;

constexpr uint16_t ChannelPort(world::WorldId world_id, uint8_t channel_id) {
  return static_cast<uint16_t>(
      kChannelPortBase +
      static_cast<uint8_t>(world_id) * kChannelPortWorldStride + channel_id);
}

constexpr size_t NetworkThreadCount(size_t hardware_threads) {
  return std::clamp<size_t>(hardware_threads / kCoresPerNetworkThread, 1,
                            kMaxNetworkThreads);
}

constexpr size_t PasswordHashThreadCount(size_t hardware_threads) {
  return std::clamp<size_t>(hardware_threads / kCoresPerPasswordHashThread, 1,
                            kMaxPasswordHashThreads);
}

constexpr size_t GameThreadCount(size_t hardware_threads) {
  const size_t network_threads = NetworkThreadCount(hardware_threads);
  return hardware_threads > network_threads ? hardware_threads - network_threads
                                            : 1;
}

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SERVER_CONFIG_H_
