#ifndef LONEMS_NET_CLIENT_VERSION_H_
#define LONEMS_NET_CLIENT_VERSION_H_

#include <array>
#include <cstdint>
#include <string_view>

namespace lonems::net {

inline constexpr uint16_t kVersion = 162;
inline constexpr std::string_view kMinorVersion = "4";
inline constexpr uint16_t kMinorVersionNumber = 4;
inline constexpr uint8_t kLocale = 8;

inline constexpr std::array<uint8_t, 32> kAesUserKey = {
    0xBE, 0x00, 0x00, 0x00, 0x91, 0x00, 0x00, 0x00, 0x92, 0x00, 0x00,
    0x00, 0xE1, 0x00, 0x00, 0x00, 0x7D, 0x00, 0x00, 0x00, 0x65, 0x00,
    0x00, 0x00, 0xD0, 0x00, 0x00, 0x00, 0xBE, 0x00, 0x00, 0x00,
};

}  // namespace lonems::net

#endif  // LONEMS_NET_CLIENT_VERSION_H_
