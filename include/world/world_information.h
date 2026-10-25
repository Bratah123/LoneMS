#ifndef LONEMS_WORLD_WORLD_INFORMATION_H_
#define LONEMS_WORLD_WORLD_INFORMATION_H_

#include <cstdint>
#include <string>
#include <vector>

#include "net/packet.h"

namespace lonems::world {

struct ChannelItem {
  std::string name;
  int32_t user_no = 0;
  uint8_t world_id = 0;
  uint8_t channel_id = 0;
  bool adult_channel = false;

  void Encode(net::OutPacket& packet) const;
};

struct WorldBalloon {
  int16_t x = 0;
  int16_t y = 0;
  std::string message;

  void Encode(net::OutPacket& packet) const;
};

struct WorldInformation {
  uint8_t world_id = 0;
  std::string name;
  uint8_t world_state = 0;
  std::string event_description;
  uint16_t event_exp_wse = 100;
  uint16_t event_drop_wse = 100;
  bool block_char_creation = false;
  std::vector<ChannelItem> channels;
  std::vector<WorldBalloon> balloons;
  int32_t trailing_value = 0;
  bool shining = false;
  int32_t shining_value = 0;

  void Encode(net::OutPacket& packet) const;
};

}  // namespace lonems::world

#endif  // LONEMS_WORLD_WORLD_INFORMATION_H_
