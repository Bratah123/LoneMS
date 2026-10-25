#ifndef LONEMS_SERVER_SERVER_CONFIG_H_
#define LONEMS_SERVER_SERVER_CONFIG_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::server {

inline constexpr uint16_t kLoginPort = 8484;
inline constexpr uint16_t kChannelPortBase = 8585;
inline constexpr uint16_t kChannelPortWorldStride = 100;
inline constexpr uint16_t kCashShopPort = 8786;
inline constexpr uint8_t kWorldCount = 1;
inline constexpr uint8_t kChannelsPerWorld = 3;
inline constexpr std::array<std::string_view, kWorldCount> kWorldNames = {
    "Scania"};

inline constexpr int32_t kExpRate = 1;
inline constexpr int32_t kMesoRate = 1;
inline constexpr int32_t kDropRate = 1;

inline constexpr size_t kDatabaseConnectionCount = 4;
inline constexpr size_t kMaxNetworkThreads = 4;
inline constexpr size_t kCoresPerNetworkThread = 8;

constexpr uint16_t ChannelPort(uint8_t world_id, uint8_t channel_id) {
  return static_cast<uint16_t>(kChannelPortBase +
                               world_id * kChannelPortWorldStride + channel_id);
}

constexpr size_t NetworkThreadCount(size_t hardware_threads) {
  return std::clamp<size_t>(hardware_threads / kCoresPerNetworkThread, 1,
                            kMaxNetworkThreads);
}

constexpr size_t GameThreadCount(size_t hardware_threads) {
  const size_t network_threads = NetworkThreadCount(hardware_threads);
  return hardware_threads > network_threads ? hardware_threads - network_threads
                                            : 1;
}

}  // namespace lonems::server

#endif  // LONEMS_SERVER_SERVER_CONFIG_H_
