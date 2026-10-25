#include "world/channel.h"

#include <cstdint>
#include <string>
#include <utility>

#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::world {

Channel::Channel(WorldId world_id, uint8_t channel_id, std::string name,
                 uint16_t port)
    : world_id_(world_id),
      channel_id_(channel_id),
      name_(std::move(name)),
      port_(port) {}

ChannelItem Channel::MakeChannelItem() const {
  ChannelItem item;
  item.name = name_;
  item.world_id = static_cast<uint8_t>(world_id_);
  item.channel_id = channel_id_;
  return item;
}

}  // namespace lonems::world
