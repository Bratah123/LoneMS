#ifndef LONEMS_CLIENT_CLIENT_ENVIRONMENT_H_
#define LONEMS_CLIENT_CLIENT_ENVIRONMENT_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "net/packet.h"

namespace lonems::client {

// CWvsApp::SendCE 0x1656EC0 maps get_screen_width/height to this byte.
enum class ResolutionMode : uint8_t {
  k800x600 = 0,
  k1024x768 = 1,
  k1366x768 = 2,
  kOther = 100,
};

inline constexpr size_t kMaxClientEnvironmentTextLength = 256;

struct ClientEnvironment {
  ResolutionMode resolution_mode = ResolutionMode::kOther;
  bool windowed_mode = false;
  uint8_t constant_one = 0;
  bool windows8 = false;
  bool gr_hardware_flag = false;
  uint32_t display_size = 0;
  bool enabled_shader = false;
  std::string unused_string_128;

  void Decode(net::InPacket& packet);

  [[nodiscard]] uint32_t display_width() const;
  [[nodiscard]] uint32_t display_height() const;
};

}  // namespace lonems::client

#endif  // LONEMS_CLIENT_CLIENT_ENVIRONMENT_H_
