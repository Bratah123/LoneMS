#include "world/world.h"

#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "server/server_config.h"
#include "world/channel.h"
#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::world {

World::World(WorldId world_id, uint8_t channel_count)
    : world_id_(world_id), name_(WorldName(world_id)) {
  channels_.reserve(channel_count);
  for (uint8_t channel_id = 0; channel_id < channel_count; ++channel_id) {
    channels_.emplace_back(world_id, channel_id,
                           std::format("{}-{}", name_, channel_id + 1),
                           server::ChannelPort(world_id, channel_id));
  }
}

const Channel* World::GetChannel(uint8_t channel_id) const {
  return channel_id < channels_.size() ? &channels_[channel_id] : nullptr;
}

WorldInformation World::MakeWorldInformation() const {
  WorldInformation information;
  information.world_id = static_cast<uint8_t>(world_id_);
  information.name = name_;
  information.channels.reserve(channels_.size());
  for (const Channel& channel : channels_) {
    information.channels.push_back(channel.MakeChannelItem());
  }
  return information;
}

std::vector<World> MakeWorlds() {
  std::vector<World> worlds;
  worlds.reserve(server::kWorldCount);
  for (const WorldId world_id : server::kWorlds) {
    worlds.emplace_back(world_id, server::kChannelsPerWorld);
  }
  return worlds;
}

}  // namespace lonems::world
