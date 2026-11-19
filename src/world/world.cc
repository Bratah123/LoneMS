#include "world/world.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game/mini_room/shop/shop_directory.h"
#include "server/server_config.h"
#include "server/server_settings.h"
#include "world/channel.h"
#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::world {

World::World(const WorldId world_id, const uint8_t channel_count)
    : world_id_(world_id),
      shop_directory_(std::make_unique<game::mini_room::ShopDirectory>()),
      name_(WorldName(world_id)) {
  channels_.reserve(channel_count);
  for (uint8_t channel_id = 0; channel_id < channel_count; ++channel_id) {
    channels_.emplace_back(
        world_id, channel_id, std::format("{}-{}", name_, channel_id + 1),
        server::GetServerSettings().ChannelPort(world_id, channel_id));
  }
}

World::~World() = default;
World::World(World&&) noexcept = default;
World& World::operator=(World&&) noexcept = default;

std::optional<std::chrono::steady_clock::time_point>
World::ReserveAvatarMegaphone(
    const std::chrono::steady_clock::time_point now,
    const std::chrono::steady_clock::duration show_time,
    const std::chrono::steady_clock::duration max_wait) const {
  using Clock = std::chrono::steady_clock;
  Clock::rep free_at = avatar_megaphone_free_at_->load();
  while (true) {
    const Clock::time_point start =
        std::max(now, Clock::time_point{Clock::duration{free_at}});
    if (start - now > max_wait) {
      return std::nullopt;
    }
    const Clock::time_point end = start + show_time;
    if (avatar_megaphone_free_at_->compare_exchange_weak(
            free_at, end.time_since_epoch().count())) {
      return start;
    }
  }
}

const Channel* World::GetChannel(const uint8_t channel_id) const {
  return channel_id < channels_.size() ? &channels_[channel_id] : nullptr;
}

int32_t World::user_count() const {
  int32_t total = 0;
  for (const Channel& channel : channels_) {
    total += channel.user_count();
  }
  return total;
}

int32_t World::user_capacity() const {
  return static_cast<int32_t>(channels_.size()) * server::kChannelUserCapacity;
}

int32_t World::load_percent() const {
  const int32_t capacity = user_capacity();
  return capacity == 0 ? 0 : user_count() * 100 / capacity;
}

UserLimitWarning World::user_limit_warning() const {
  if (user_count() >= user_capacity()) {
    return UserLimitWarning::kFull;
  }
  return load_percent() >= server::kHighPopulationPercent
             ? UserLimitWarning::kHighPopulation
             : UserLimitWarning::kNormal;
}

// CUIChannelSelect::SetUserLimitResult 0xA2E3D0 -> +188, WorldNotice/Populated
uint8_t World::populate_level() const {
  const int32_t load = load_percent();
  return static_cast<uint8_t>(std::ranges::count_if(
      server::kPopulateLevelPercents,
      [load](int32_t threshold) { return load >= threshold; }));
}

WorldInformation World::MakeWorldInformation() const {
  WorldInformation information;
  information.world_id = std::to_underlying(world_id_);
  information.name = name_;
  information.channels.reserve(channels_.size());
  for (const Channel& channel : channels_) {
    information.channels.push_back(channel.MakeChannelItem());
  }
  return information;
}

std::vector<World> MakeWorlds() {
  std::vector<World> worlds;
  worlds.reserve(server::GetServerSettings().worlds.size());
  for (const WorldId world_id : server::GetServerSettings().worlds) {
    worlds.emplace_back(world_id,
                        server::GetServerSettings().channels_per_world);
  }
  return worlds;
}

}  // namespace lonems::world
