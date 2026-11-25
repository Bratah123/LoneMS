#ifndef LONEMS_WORLD_CHANNEL_H_
#define LONEMS_WORLD_CHANNEL_H_

#include <atomic>
#include <cstdint>
#include <memory>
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
  [[nodiscard]] int32_t user_count() const {
    return user_count_->load(std::memory_order_relaxed);
  }

  void AddUser() const;
  void RemoveUser() const;
  // Users in this channel's Star Planet fields, read by every channel
  [[nodiscard]] int32_t star_planet_user_count() const {
    return star_planet_user_count_->load(std::memory_order_relaxed);
  }
  void AddStarPlanetUser() const;
  void RemoveStarPlanetUser() const;

  [[nodiscard]] ChannelItem MakeChannelItem() const;

 private:
  WorldId world_id_;
  uint8_t channel_id_;
  std::string name_;
  uint16_t port_;
  std::unique_ptr<std::atomic<int32_t>> user_count_ =
      std::make_unique<std::atomic<int32_t>>(0);
  std::unique_ptr<std::atomic<int32_t>> star_planet_user_count_ =
      std::make_unique<std::atomic<int32_t>>(0);
};

}  // namespace lonems::world

#endif  // LONEMS_WORLD_CHANNEL_H_
