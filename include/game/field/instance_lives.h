#ifndef LONEMS_GAME_FIELD_INSTANCE_LIVES_H_
#define LONEMS_GAME_FIELD_INSTANCE_LIVES_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "game/field/field_config.h"

namespace lonems::user {
class User;
}

namespace lonems::game::field {

enum class LivesPool : uint8_t {
  kPerMember,
  kShared,
};

enum class LivesDisplay : uint8_t {
  kRemainLife,
  kDeathCountInfo,
  kNone,
};

struct InstanceLivesConfig {
  int32_t count = 0;
  std::vector<int32_t> field_ids;
  LivesDisplay display = LivesDisplay::kRemainLife;
  bool respawn_in_room = false;
  LivesPool pool = LivesPool::kPerMember;
  bool count_from_field = false;
};

struct InstanceLivesRow {
  uint32_t character_id = 0;
  int32_t deaths = 0;
};

class InstanceLives {
 public:
  explicit InstanceLives(InstanceLivesConfig config);

  [[nodiscard]] const InstanceLivesConfig& config() const { return config_; }
  [[nodiscard]] bool IsLivesField(int32_t field_id) const;
  [[nodiscard]] int32_t Deaths(uint32_t character_id) const;
  [[nodiscard]] int32_t LivesLeft(uint32_t character_id) const;
  [[nodiscard]] bool IsOutOfLives(uint32_t character_id) const;
  bool AddDeath(uint32_t character_id, std::span<const uint32_t> members);
  void SendDisplay(user::User& user) const;
  // Only the DeathCountInfo window has a close. RemainLife goes with its field
  static void CloseDisplay(user::User& user);

 private:
  [[nodiscard]] const InstanceLivesRow* FindRow(uint32_t character_id) const;
  InstanceLivesRow* FindOrAddRow(uint32_t character_id,
                                 std::span<const uint32_t> members);

  InstanceLivesConfig config_;
  std::array<InstanceLivesRow, kMaxFieldInstanceMembers> rows_{};
  size_t row_count_ = 0;
  int32_t shared_deaths_ = 0;
};

}  // namespace lonems::game::field

#endif
