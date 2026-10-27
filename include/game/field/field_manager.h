#ifndef LONEMS_GAME_FIELD_FIELD_MANAGER_H_
#define LONEMS_GAME_FIELD_FIELD_MANAGER_H_

#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/pool/mob_pool.h"
#include "game/reward/reward.h"
#include "net/packets/stage/stage_packet.h"
#include "script/script_engine.h"
#include "script/script_library.h"
#include "user/user.h"
#include "util/rng.h"

namespace lonems::game::field {

inline constexpr std::chrono::milliseconds kFieldTickInterval{100};
inline constexpr std::chrono::minutes kFieldExpireTime{5};
// Henesys, where a user goes when neither the field nor its return map exists
inline constexpr int32_t kSafeFallbackField = 100000000;

// Server-only. Owns every field of one channel and ticks them
class FieldManager {
 public:
  FieldManager(asio::io_context& game_context, uint8_t channel_id,
               std::shared_ptr<const script::ScriptSnapshot> scripts);

  void Start();
  void Stop();

  // nullptr when FieldInfo has no such field
  [[nodiscard]] Field* GetOrCreate(int32_t field_id,
                                   FieldClock::time_point now);
  // A field that exists, following forcedReturn and the safe fallback
  [[nodiscard]] Field* Resolve(int32_t field_id, FieldClock::time_point now);
  // The only way between fields: RemoveUser, then AddUser
  void TransferUser(user::User& user, const TransferTarget& target,
                    FieldClock::time_point now);
  void Update(FieldClock::time_point now);
  // Runs after TransferUser puts a user in its new field
  void set_on_user_transferred(std::function<void(user::User&)> callback) {
    on_user_transferred_ = std::move(callback);
  }

  // The reward tables every field of the channel rolls from
  void set_rewards(std::shared_ptr<const reward::RewardInfo> rewards) {
    channel_.rewards = std::move(rewards);
  }
  // The field files. Every loaded field adds and removes its changed NPCs
  NpcReloadCount set_field_data(
      std::shared_ptr<const FieldDataInfo> field_data);
  [[nodiscard]] const std::shared_ptr<const FieldDataInfo>& field_data() const {
    return channel_.field_data;
  }
  [[nodiscard]] script::ScriptEngine& script_engine() const {
    return *script_engine_;
  }
  [[nodiscard]] size_t field_count() const { return fields_.size(); }

 private:
  void ScheduleTick();

  asio::steady_timer tick_timer_;
  net::packets::stage::FieldNotifier notifier_;
  std::unique_ptr<script::ScriptEngine> script_engine_;
  util::Rng rng_;
  FieldChannel channel_;
  std::vector<std::unique_ptr<Field>> fields_;
  bool stopped_ = false;
  std::function<void(user::User&)> on_user_transferred_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_MANAGER_H_
