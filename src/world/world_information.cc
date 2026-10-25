#include "world/world_information.h"

#include <cstdint>

#include "net/packet.h"

namespace lonems::world {

void ChannelItem::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(name);
  packet.Encode4(static_cast<uint32_t>(user_no));
  packet.Encode1(world_id);
  packet.Encode1(channel_id);
  packet.Encode1(adult_channel ? 1 : 0);
}

void WorldBalloon::Encode(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
  packet.EncodeStr(message);
}

void WorldInformation::Encode(net::OutPacket& packet) const {
  packet.Encode1(world_id);
  packet.EncodeStr(name);
  packet.Encode1(world_state);
  packet.EncodeStr(event_description);
  packet.Encode2(event_exp_wse);
  packet.Encode2(event_drop_wse);
  packet.Encode1(block_char_creation ? 1 : 0);
  packet.Encode1(static_cast<uint8_t>(channels.size()));
  for (const ChannelItem& channel : channels) {
    channel.Encode(packet);
  }
  packet.Encode2(static_cast<uint16_t>(balloons.size()));
  for (const WorldBalloon& balloon : balloons) {
    balloon.Encode(packet);
  }
  packet.Encode4(static_cast<uint32_t>(trailing_value));
  packet.Encode1(shining ? 1 : 0);
  if (shining) {
    packet.Encode4(static_cast<uint32_t>(shining_value));
  }
}

}  // namespace lonems::world
