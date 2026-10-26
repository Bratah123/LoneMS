#include "client/client_environment.h"

#include <cstdint>
#include <string>
#include <string_view>

#include "net/packet.h"

namespace lonems::client {

namespace {

// SendCE encodes the IWzGr2D size pair as width * 100000 + height.
constexpr uint32_t kDisplaySizeWidthFactor = 100000;

}  // namespace

void ClientEnvironment::Decode(net::InPacket& packet) {
  resolution_mode = static_cast<ResolutionMode>(packet.Decode1());
  windowed_mode = packet.Decode1() != 0;
  unknown_2 = packet.Decode1();
  windows8 = packet.Decode1() != 0;
  gr_flag_149 = packet.Decode1() != 0;
  display_size = packet.Decode4();
  video_status = packet.Decode1() != 0;
  const std::string_view text = packet.DecodeStr();
  value_128.assign(text.substr(0, kMaxClientEnvironmentTextLength));
}

uint32_t ClientEnvironment::display_width() const {
  return display_size / kDisplaySizeWidthFactor;
}

uint32_t ClientEnvironment::display_height() const {
  return display_size % kDisplaySizeWidthFactor;
}

}  // namespace lonems::client
