#ifndef LONEMS_GAME_FIELD_FIELD_MANAGER_H_
#define LONEMS_GAME_FIELD_FIELD_MANAGER_H_

#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_state.h"
#include "user/user_fwd.h"
#include "util/rng.h"

namespace lonems::game::mini_room {
class ShopDirectory;
}  // namespace lonems::game::mini_room

namespace lonems::script {
struct ScriptSnapshot;
}  // namespace lonems::script

namespace lonems::game::field {

struct FieldInstanceConfig;
class FieldInstanceOwner;
enum class FieldInstanceEndReason : uint8_t;

inline constexpr std::chrono::milliseconds kFieldTickInterval{100};
inline constexpr std::chrono::milliseconds kFieldBroadcastFlushInterval{50};
static_assert(kFieldTickInterval % kFieldBroadcastFlushInterval ==
              std::chrono::milliseconds::zero());
inline constexpr std::chrono::minutes kFieldExpireTime{5};
inline constexpr std::chrono::seconds kFieldExpireSweepInterval{5};
// Henesys, where a user goes when neither the field nor its return map exists
inline constexpr int32_t kSafeFallbackField = 100000000;

enum class InstanceCreateError : uint8_t {
  kTooMany,
  kTooFast,
  kNoFields,
  kUnknownField,
  kUnknownReturnField,
};
[[nodiscard]] std::string_view InstanceCreateErrorName(
    InstanceCreateError error);

// Server-only. Owns every field of one channel and ticks them
class FieldManager {
 public:
  FieldManager(asio::io_context& game_context, uint8_t channel_id,
               std::shared_ptr<const script::ScriptSnapshot> scripts);
  ~FieldManager();
  FieldManager(const FieldManager&) = delete;
  FieldManager& operator=(const FieldManager&) = delete;
  FieldManager(FieldManager&&) = delete;
  FieldManager& operator=(FieldManager&&) = delete;

  void Start();
  void Stop();
  void EndMiniGamesForShutdown();
  void set_shop_directory(mini_room::ShopDirectory& directory) {
    shop_directory_ = &directory;
  }
  void set_world_channel(const world::Channel& channel) {
    channel_.world_channel = &channel;
  }

  // nullptr when FieldInfo has no such field, or for an instance that is not
  // open or does not hold the field
  [[nodiscard]] Field* GetOrCreate(int32_t field_id, InstanceId instance,
                                   FieldClock::time_point now);
  // The shared field
  [[nodiscard]] Field* GetOrCreate(int32_t field_id,
                                   FieldClock::time_point now) {
    return GetOrCreate(field_id, kSharedInstance, now);
  }
  [[nodiscard]] Field* Find(FieldKey key) const;
  // A shared field that exists, following forcedReturn and the safe fallback
  [[nodiscard]] Field* Resolve(int32_t field_id, FieldClock::time_point now);
  bool TransferUser(user::User& user, const TransferTarget& target,
                    FieldClock::time_point now);
  // The warps mob skills queued in shared fields, after the packet or tick
  void RunPendingWarps(FieldClock::time_point now);
  void MarkFieldActive(Field& field) const;
  void NotePendingWarp(Field& field) const;
  void Update(FieldClock::time_point now);
  void FlushBroadcasts();

  // A new open instance with the next id. Its owner's OnStart has run
  [[nodiscard]] std::expected<FieldInstance*, InstanceCreateError>
  CreateInstance(FieldInstanceConfig config,
                 std::unique_ptr<FieldInstanceOwner> owner,
                 uint32_t creator_character_id, FieldClock::time_point now);
  [[nodiscard]] FieldInstance* FindInstance(InstanceId id) const;
  [[nodiscard]] FieldInstance* FindSharedRoom(std::string_view name) const;
  // The open instance the character is a member of, else null
  [[nodiscard]] FieldInstance* InstanceOf(uint32_t character_id) const;
  // Makes the user a member, leaving any other instance, and warps it in.
  // No field: the instance's entry field. False when it may not join
  bool EnterInstance(user::User& user, FieldInstance& instance,
                     std::optional<int32_t> field_id,
                     FieldClock::time_point now, bool prepared_entry = false,
                     std::optional<uint8_t> portal = std::nullopt);
  [[nodiscard]] std::span<const std::unique_ptr<FieldInstance>> instances()
      const {
    return instances_;
  }
  static void OnPartyChanged(const user::User& user);
  // Every open instance closes now, its users warped out
  void CloseInstances(FieldInstanceEndReason reason,
                      FieldClock::time_point now);
  // Runs after TransferUser puts a user in its new field
  void set_on_user_transferred(std::function<void(user::User&)> callback) {
    on_user_transferred_ = std::move(callback);
  }
  // Runs for each reactor a user's item drop destroyed, with the dropper
  void set_on_reactor_destroyed(
      std::function<void(user::User&, const ReactorHitResult&)> callback) {
    on_reactor_destroyed_ = std::move(callback);
  }
  // Runs for each killer of a mob that has a scripts/mob script
  void set_on_mob_killed(std::function<void(user::User&, int32_t)> callback) {
    on_mob_killed_ = std::move(callback);
  }
  // Finds any user of the channel, in a field or not. Set by the ChannelServer
  void set_user_lookup(std::function<user::User*(uint32_t)> lookup) {
    user_lookup_ = std::move(lookup);
  }
  // Null when no lookup is set or the character is not on this channel
  [[nodiscard]] user::User* FindChannelUser(uint32_t character_id) const {
    return user_lookup_ ? user_lookup_(character_id) : nullptr;
  }
  void set_on_pet_pickup(std::function<void(user::User&, int32_t)> callback) {
    on_pet_pickup_ = std::move(callback);
  }

  // The reward tables every field of the channel rolls from
  void set_rewards(std::shared_ptr<const reward::RewardInfo> rewards) {
    channel_.rewards = std::move(rewards);
  }
  [[nodiscard]] const std::shared_ptr<const reward::RewardInfo>& rewards()
      const {
    return channel_.rewards;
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
  // LP 317 notices of this channel's live elite bosses
  [[nodiscard]] mob::EliteBossBoard& elite_boss_board() {
    return *elite_boss_board_;
  }
  // Shared fields and every instance's copies
  [[nodiscard]] size_t field_count() const;

 private:
  static constexpr uint32_t kSubTicksPerFieldTick =
      static_cast<uint32_t>(kFieldTickInterval / kFieldBroadcastFlushInterval);

  struct InstanceCreation {
    uint32_t character_id = 0;
    FieldClock::time_point at;
  };

  void ScheduleTick();
  void UpdateInstances(FieldClock::time_point now);
  void ShowBusyOutsideReactors(Field& field) const;
  void RunPendingScripts(Field& field);
  void RunPendingReactorScripts(Field& field);
  [[nodiscard]] InstanceId NextInstanceId();

  asio::steady_timer tick_timer_;
  std::unique_ptr<net::packets::stage::FieldNotifier> notifier_;
  std::unique_ptr<script::ScriptEngine> script_engine_;
  util::Rng rng_;
  BroadcastQueue broadcast_queue_;
  std::unique_ptr<mob::EliteBossBoard> elite_boss_board_;
  FieldChannel channel_;
  // The shared fields, sorted by id. An instance owns its own copies
  std::vector<std::unique_ptr<Field>> fields_;
  mutable std::vector<Field*> active_fields_;
  mutable std::vector<Field*> pending_warp_fields_;
  mini_room::ShopDirectory* shop_directory_ = nullptr;
  // Sorted by id. Declared after fields_, so instances go first
  std::vector<std::unique_ptr<FieldInstance>> instances_;
  InstanceId next_instance_id_ = kSharedInstance + 1;
  std::vector<InstanceCreation> recent_creations_;
  FieldClock::time_point last_full_tick_;
  FieldClock::time_point next_tick_;
  FieldClock::time_point next_expire_sweep_;
  uint32_t sub_tick_ = 0;
  bool stopped_ = false;
  std::function<void(user::User&)> on_user_transferred_;
  std::function<void(user::User&, const ReactorHitResult&)>
      on_reactor_destroyed_;
  std::function<void(user::User&, int32_t)> on_mob_killed_;
  std::function<void(user::User&, int32_t)> on_pet_pickup_;
  std::function<user::User*(uint32_t)> user_lookup_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_MANAGER_H_
