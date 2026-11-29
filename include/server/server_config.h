#ifndef LONEMS_SERVER_SERVER_CONFIG_H_
#define LONEMS_SERVER_SERVER_CONFIG_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::server {

// OnSelectCharacterResult 0x9E0A4D: CWvsContext m_bPremium (PC room bonus)
inline constexpr bool kPremium = false;
// OnSelectCharacterResult 0x9E0A53: CWvsContext m_ulPremiumArgument
inline constexpr uint32_t kPremiumArgument = 0;
// Users one channel holds. CheckUserLimitResult reports a full world past it
inline constexpr int32_t kChannelUserCapacity = 1000;
// World load percent at which CheckUserLimitResult shows StringPool 1785
inline constexpr int32_t kHighPopulationPercent = 80;
// World load percents for UI.wz Login.img/WorldNotice/Populated/1, /2, /3
inline constexpr std::array<int32_t, 3> kPopulateLevelPercents = {50, 70, 90};

// CWvsContext::Update 0x16BCEE0 streams in this Unix ms window, 0 to 0 is off
inline constexpr int64_t kMapleTvShowStartMillis = 0;
inline constexpr int64_t kMapleTvShowEndMillis = 0;

inline constexpr bool kLogPackets = true;
// Movement and other per-tick packets, formatted only when this is on
inline constexpr bool kLogMovementPackets = false;
[[nodiscard]] bool LogPacketsEnabled();
[[nodiscard]] bool LogMovementPacketsEnabled();
// Tells the attacker in its chat log when the damage replay differs
inline constexpr bool kNotifyDamageMismatch = true;
// Tells the attacker in its chat log when its attack is refused or cut short
inline constexpr bool kNotifyCombatNotices = true;

// Past an LP 640 ask's own wait, before a silent client's scene is closed
inline constexpr std::chrono::minutes kScriptDirectionAnswerTimeout{5};
inline constexpr std::chrono::milliseconds kScriptResumeBudget{50};
inline constexpr size_t kScriptVmMemoryLimit = size_t{64} << 20U;
// CClientSocket::OnCheckAliveAck 0x612C70 answers LP 34 with empty CP 76
inline constexpr std::chrono::seconds kAliveInterval{30};
inline constexpr std::chrono::seconds kIdleTimeout{90};
// How often the log file gets a line of send counters
inline constexpr std::chrono::seconds kSendStatsLogInterval{10};
inline constexpr std::chrono::minutes kAutoSaveInterval{3};
inline constexpr std::chrono::seconds kAutoSaveSweepInterval{5};
inline constexpr std::chrono::milliseconds kAutoSaveWorkBudget{2};
inline constexpr std::chrono::milliseconds kAutoSaveContinuationDelay{1};
inline constexpr size_t kMinAutoSavesPerSweep = 32;
inline constexpr size_t kAutoSaveMaxDbQueue = 256;
inline constexpr bool kAutoRegister = true;
inline constexpr bool kEnablePin = false;
inline constexpr bool kEnablePic = true;

// SetViewWorldButtonMakeShining 0x9ED740: a negative count hides both buttons
inline constexpr int32_t kStarPlanetDisabled = -1;

// CLogin+0x540 m_nShiningStarCount: 0 BtMakeShiningStar, >0 BtEnterStarPlanet
inline constexpr int32_t kShiningStarCount = kStarPlanetDisabled;

// CWvsContext::SetEnabledRaceAndReason 0x9CD3D0 per race -> CWvsContext+31340
inline constexpr size_t kRaceSelectCount = 21;

// CDenyRaceDlg::CDenyRaceDlg 0x9F8E30: 2 StringPool 10132, 3 10133, else 10131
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

// OnSelectWorldResult 0x9DF240 -> CLogin m_bQuerySSNOnCreateNewCharacter
inline constexpr bool kQuerySsnOnCreateNewCharacter = false;

// OnSelectWorldResult: m_nEventNewCharJob keeps only 3xxx jobs, else -1
inline constexpr int32_t kNoEventNewCharJob = -1;

// CLogin m_nEventNewCharJob: the job a creation event offers, if any
inline constexpr int32_t kEventNewCharJob = kNoEventNewCharJob;

inline constexpr size_t kDatabaseConnectionCount = 4;
inline constexpr size_t kMaxNetworkThreads = 8;
// Socket writes are most of the CPU, so up to half the threads send
inline constexpr size_t kCoresPerNetworkThread = 2;
// Each Argon2id hash holds 19 MiB, so this caps hashing memory
inline constexpr size_t kMaxPasswordHashThreads = 8;
inline constexpr size_t kCoresPerPasswordHashThread = 4;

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

constexpr size_t AutoSaveSweepLimit(const size_t active_users,
                                    const size_t candidate_count,
                                    const size_t db_queued) noexcept {
  if (candidate_count == 0 || db_queued >= kAutoSaveMaxDbQueue) {
    return 0;
  }
  constexpr auto kSweepsPerInterval = static_cast<size_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(kAutoSaveInterval)
          .count() /
      std::chrono::duration_cast<std::chrono::milliseconds>(
          kAutoSaveSweepInterval)
          .count());
  static_assert(kSweepsPerInterval > 0);
  const size_t population = std::max(active_users, candidate_count);
  const size_t scaled =
      (population + kSweepsPerInterval - 1) / kSweepsPerInterval;
  const size_t target = std::max(kMinAutoSavesPerSweep, scaled);
  const size_t db_budget = kAutoSaveMaxDbQueue - db_queued;
  return std::min({candidate_count, target, db_budget});
}

constexpr std::chrono::milliseconds AutoSaveInitialDelay(
    const uint8_t channel_id, const size_t channel_count) noexcept {
  const size_t channels = std::max<size_t>(1, channel_count);
  const auto sweep = std::chrono::duration_cast<std::chrono::milliseconds>(
      kAutoSaveSweepInterval);
  return sweep * (channel_id % channels) / channels;
}

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SERVER_CONFIG_H_
