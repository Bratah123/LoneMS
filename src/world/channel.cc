#include "world/channel.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>

#include "server/server_config.h"
#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::world {

namespace {

// UI.wz WorldSelect/channel/chgauge width. ResetInfo draws user_no pixels
constexpr int32_t kChannelGaugeWidth = 56;
// ResetInfo canvas copy treats width 0 as the whole gauge, so 1 is empty
constexpr int32_t kEmptyChannelGauge = 1;

}  // namespace

Channel::Channel(const WorldId world_id, const uint8_t channel_id,
                 std::string name, const uint16_t port)
    : world_id_(world_id),
      channel_id_(channel_id),
      name_(std::move(name)),
      port_(port) {}

void Channel::AddUser() const {
  user_count_->fetch_add(1, std::memory_order_relaxed);
}

void Channel::RemoveUser() const {
  user_count_->fetch_sub(1, std::memory_order_relaxed);
}

void Channel::AddStarPlanetUser() const {
  star_planet_user_count_->fetch_add(1, std::memory_order_relaxed);
}

void Channel::RemoveStarPlanetUser() const {
  star_planet_user_count_->fetch_sub(1, std::memory_order_relaxed);
}

ChannelItem Channel::MakeChannelItem() const {
  ChannelItem item;
  item.name = name_;
  item.user_no = std::clamp(
      user_count() * kChannelGaugeWidth / server::kChannelUserCapacity,
      kEmptyChannelGauge, kChannelGaugeWidth);
  item.world_id = static_cast<uint8_t>(world_id_);
  item.channel_id = channel_id_;
  return item;
}

}  // namespace lonems::world
