#ifndef LONEMS_WORLD_CHANNEL_H_
#define LONEMS_WORLD_CHANNEL_H_

#include <cstdint>
#include <string>

#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::world {

class Channel {
 public:
  Channel(WorldId world_id, uint8_t channel_id, std::string name,
          uint16_t port);

  [[nodiscard]] WorldId world_id() const { return world_id_; }
  [[nodiscard]] uint8_t channel_id() const { return channel_id_; }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] uint16_t port() const { return port_; }

  [[nodiscard]] ChannelItem MakeChannelItem() const;

 private:
  WorldId world_id_;
  uint8_t channel_id_;
  std::string name_;
  uint16_t port_;
};

}  // namespace lonems::world

#endif  // LONEMS_WORLD_CHANNEL_H_
