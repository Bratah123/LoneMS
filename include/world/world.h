#ifndef LONEMS_WORLD_WORLD_H_
#define LONEMS_WORLD_WORLD_H_

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "world/channel.h"
#include "world/world_id.h"
#include "world/world_information.h"

namespace lonems::game::mini_room {
class ShopDirectory;
}

namespace lonems::world {

// CUIChannelSelect::SetUserLimitResult 0xA2E3D0: StringPool 1785, then opens
enum class UserLimitWarning : uint8_t {
  kNormal = 0,
  kHighPopulation = 1,
  kFull = 2,
};

class World {
 public:
  World(WorldId world_id, uint8_t channel_count);
  ~World();
  World(World&&) noexcept;
  World& operator=(World&&) noexcept;
  World(const World&) = delete;
  World& operator=(const World&) = delete;

  [[nodiscard]] WorldId world_id() const { return world_id_; }
  [[nodiscard]] game::mini_room::ShopDirectory& shop_directory() const {
    return *shop_directory_;
  }
  [[nodiscard]] const std::string& name() const { return name_; }
  [[nodiscard]] std::span<const Channel> channels() const { return channels_; }
  [[nodiscard]] const Channel* GetChannel(uint8_t channel_id) const;
  [[nodiscard]] int32_t user_count() const;
  [[nodiscard]] int32_t user_capacity() const;
  [[nodiscard]] UserLimitWarning user_limit_warning() const;
  [[nodiscard]] uint8_t populate_level() const;

  [[nodiscard]] WorldInformation MakeWorldInformation() const;

  // Queues one avatar megaphone. When it shows, or nullopt past max_wait
  [[nodiscard]] std::optional<std::chrono::steady_clock::time_point>
  ReserveAvatarMegaphone(std::chrono::steady_clock::time_point now,
                         std::chrono::steady_clock::duration show_time,
                         std::chrono::steady_clock::duration max_wait) const;

 private:
  WorldId world_id_;
  std::unique_ptr<game::mini_room::ShopDirectory> shop_directory_;
  std::string name_;
  std::vector<Channel> channels_;
  std::unique_ptr<std::atomic<std::chrono::steady_clock::rep>>
      avatar_megaphone_free_at_ =
          std::make_unique<std::atomic<std::chrono::steady_clock::rep>>(0);

  [[nodiscard]] int32_t load_percent() const;
};

[[nodiscard]] std::vector<World> MakeWorlds();

}  // namespace lonems::world

#endif  // LONEMS_WORLD_WORLD_H_
