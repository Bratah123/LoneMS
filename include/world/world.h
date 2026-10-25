#ifndef LONEMS_WORLD_WORLD_H_
#define LONEMS_WORLD_WORLD_H_

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "world/channel.h"
#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::world {

class World {
 public:
  World(WorldId world_id, uint8_t channel_count);

  [[nodiscard]] WorldId world_id() const { return world_id_; }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] std::span<const Channel> channels() const { return channels_; }
  [[nodiscard]] const Channel* GetChannel(uint8_t channel_id) const;

  [[nodiscard]] WorldInformation MakeWorldInformation() const;

 private:
  WorldId world_id_;
  std::string name_;
  std::vector<Channel> channels_;
};

[[nodiscard]] std::vector<World> MakeWorlds();

}  // namespace lonems::world

#endif  // LONEMS_WORLD_WORLD_H_
