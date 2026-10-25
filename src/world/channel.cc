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

// UI.wz Login.img/WorldSelect/channel/chgauge width; ResetInfo draws user_no
// px.
constexpr int32_t kChannelGaugeWidth = 56;

}  // namespace

Channel::Channel(WorldId world_id, uint8_t channel_id, std::string name,
                 uint16_t port)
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

ChannelItem Channel::MakeChannelItem() const {
  ChannelItem item;
  item.name = name_;
  item.user_no =
      std::min(kChannelGaugeWidth, user_count() * kChannelGaugeWidth /
                                       server::kChannelUserCapacity);
  item.world_id = static_cast<uint8_t>(world_id_);
  item.channel_id = channel_id_;
  return item;
}

}  // namespace lonems::world
