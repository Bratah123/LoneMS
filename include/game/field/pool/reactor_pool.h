#ifndef LONEMS_GAME_FIELD_POOL_REACTOR_POOL_H_
#define LONEMS_GAME_FIELD_POOL_REACTOR_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "game/field/field_config.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/profession/gather.h"
#include "user/user_fwd.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

class MobPool;

using FieldClock = std::chrono::steady_clock;

// Client REACTOR. One Map.wz reactor placement and the state it is in
struct Reactor {
  ObjectId object_id = 0;
  const wz::ReactorTemplate* reactor_template = nullptr;
  // Index into FieldTemplate::reactors(), or kScriptedReactor
  size_t spawn_index = 0;
  int32_t state = 0;
  int16_t x = 0;
  int16_t y = 0;
  bool flip = false;
  std::string_view name;
  FieldClock::time_point last_hit;
  // The last CP 673 that reached a check, for the per user click interval
  uint32_t last_clicker = 0;
  FieldClock::time_point last_click;
  // The user gathering it, 0 when unclaimed
  uint32_t gatherer_id = 0;
  FieldClock::time_point gather_claimed_at;
  FieldClock::time_point last_gather_hit;
  // The claimer's swings the pool counted
  int32_t gather_hits = 0;
  // One client swing of the claimer's tool and mount
  std::chrono::milliseconds gather_swing{};
};

// CP 672 by CReactorPool::FindHitReactor 0xC1D510 / FindSkillReactor 0xC1E0B0
struct ReactorHitRequest {
  ObjectId object_id = 0;
  bool by_skill = false;
  // Bit 0 the user faces left, bit 1 the user stands on a foothold
  uint32_t hit_option = 0;
  // Ms the client waits before it plays the hit (tHitStart)
  uint16_t delay = 0;
  int32_t skill_id = 0;
};

inline constexpr size_t kMaxReactorTimers = 64;

// CReactorPool::OnReactorChangeState 0xC1BE70 stores it. -2 keeps a hit wait
inline constexpr int8_t kReactorResyncEventIndex = -1;

// Null when the template has no such state
[[nodiscard]] const wz::ReactorState* FindReactorState(const Reactor& reactor);

// What the user's action did to a reactor. The handler runs the script
struct ReactorHitResult {
  int32_t template_id = 0;
  ObjectId object_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int32_t old_state = 0;
  // The state it reached
  int32_t state = 0;
  // The Map.wz placement name, empty for a scripted reactor
  std::string_view name;
  // Reached a state with no event: its script runs, it waits for its respawn
  bool destroyed = false;
  bool broken = false;
};

// CheckClick 0xC2113C reads (item id, count) pairs with count in 1-2000
inline constexpr int32_t kMaxClickItemCount = 2000;
// Item pairs one click takes at most
inline constexpr size_t kMaxReactorClickItemPairs = 8;

// A CP 673 the checks accepted, applied by ReactorPool::ApplyClick
struct ReactorClickPermit {
  ObjectId object_id = 0;
  size_t event_index = 0;
  // The (item id, count) pairs to take first, empty when the event keeps them
  std::span<const int32_t> consumed_items;
};

enum class ReactorClickRefusal : uint8_t {
  kNoReactor,
  // Within the hit or the per user click interval
  kTooSoon,
  kOutOfReach,
  kOutsideClickArea,
  kNoClickEvent,
  kMissingItems,
};
[[nodiscard]] std::string_view ReactorClickRefusalName(
    ReactorClickRefusal refusal);

// A user's item drop waiting to be checked against the type 100 events
struct PendingFindItem {
  ObjectId drop_id = 0;
  uint32_t dropper_id = 0;
  FieldClock::time_point at;
};

// Client CReactorPool. Map.wz reactors, back reactorTime seconds after spent
class ReactorPool {
 public:
  // The spawn_index of a reactor a script placed, which has no placement
  static constexpr size_t kScriptedReactor = static_cast<size_t>(-1);

  void Spawn(const wz::FieldTemplate& field_template);
  // A script's reactor, never respawned. 0 when the cap or template refuses
  ObjectId SpawnScripted(int32_t template_id, int16_t x, int16_t y, bool flip,
                         const UserPool& users);

  [[nodiscard]] const Reactor* Find(ObjectId object_id) const {
    return reactors_.Find(object_id);
  }
  [[nodiscard]] std::span<const Reactor> reactors() const {
    return reactors_.objects();
  }

  // Sends every reactor to a user who just entered
  void SendEnterField(const user::User& user) const;
  size_t Update(FieldClock::time_point now, const UserPool& users,
                std::span<ReactorHitResult> timed_changes);

  // CP 672. nullopt: refused, nothing changed
  std::optional<ReactorHitResult> OnHit(const user::User& user,
                                        const ReactorHitRequest& request,
                                        FieldClock::time_point now,
                                        const UserPool& users);
  // CP 673 (CReactorPool::CheckClick 0xC20C50) checks, nothing changes
  [[nodiscard]] std::expected<ReactorClickPermit, ReactorClickRefusal>
  CheckClick(const user::User& user, ObjectId object_id,
             FieldClock::time_point now);
  // Advances the reactor CheckClick accepted, nullopt when it is gone
  std::optional<ReactorHitResult> ApplyClick(const ReactorClickPermit& permit,
                                             FieldClock::time_point now,
                                             const UserPool& users);
  // LP 853 at the unchanged state ends the wait of a refused click
  void ResyncClick(const user::User& user, ObjectId object_id) const;

  // A gather reactor's claim. False when it is missing or claimed
  bool ClaimGather(ObjectId object_id, uint32_t character_id,
                   std::chrono::milliseconds swing, FieldClock::time_point now);
  // The claimer's swing: the next type 8 event, with LP 853. False refused
  bool HitGather(ObjectId object_id, uint32_t character_id, uint16_t delay,
                 FieldClock::time_point now, const UserPool& users);
  // A cancel: LP 856 back to state 0, the claim released
  void ResetGather(ObjectId object_id, FieldClock::time_point now,
                   const UserPool& users);
  // A completed gather: LP 857, then back after the placement's reactorTime
  void FinishGather(ObjectId object_id, FieldClock::time_point now,
                    const UserPool& users);
  // Resets the claims older than kGatherClaimTimeout, their claimers in out
  size_t ExpireGatherClaims(FieldClock::time_point now, const UserPool& users,
                            std::span<uint32_t> out);
  // Spawns a due rare gather reactor, checking the field on the first call
  void UpdateRareGather(FieldClock::time_point now,
                        const wz::FieldTemplate& field_template,
                        const MobPool& mobs, bool instance,
                        std::optional<int32_t> rune_stone_x,
                        const UserPool& users, util::Rng& rng);
  // The field's rare gather reactor at the point. 0 when one is already here
  ObjectId SpawnRareGather(int32_t template_id, int16_t x, int16_t y, bool flip,
                           const UserPool& users);
  // nullopt until the field's first update checked it
  [[nodiscard]] const std::optional<profession::RareGatherField>&
  rare_gather_field() const {
    return rare_gather_field_;
  }
  // The live rare gather reactor, null when there is none
  [[nodiscard]] const Reactor* rare_gather() const {
    return reactors_.Find(rare_gather_id_);
  }
  [[nodiscard]] std::optional<FieldClock::time_point> next_rare_gather() const {
    return next_rare_gather_;
  }

  // The first Map.wz placement with the name, else null
  [[nodiscard]] const Reactor* FindByName(std::string_view name) const;
  // LP 853 to everyone. False for a missing reactor or an unknown state
  bool SetState(ObjectId object_id, int32_t state, const UserPool& users);
  // Map.wz reactorShuffle, only the reactorShuffleName placements when set
  void Shuffle(util::Rng& rng, std::string_view name);

  // Some placed reactor has an item drop event (type 100) in any state
  [[nodiscard]] bool has_find_item_events() const {
    return has_find_item_events_;
  }
  // When full, the oldest queued check is dropped
  void QueueFindItem(const PendingFindItem& pending);
  // The queued checks whose time came, oldest first. How many
  size_t TakeDueFindItems(FieldClock::time_point now,
                          std::span<PendingFindItem, kMaxPendingFindItems> out);
  // Type 100: advances the first reactor whose state wants this drop here
  std::optional<ReactorHitResult> OnItemFound(int32_t item_id, int32_t count,
                                              int16_t x, int16_t y,
                                              FieldClock::time_point now,
                                              const UserPool& users);

 private:
  struct Respawn {
    size_t spawn_index = 0;
    // A spent reactor still shown on its last state, which leaves first
    ObjectId spent_id = 0;
    FieldClock::time_point at;
  };

  struct DueTimer {
    ObjectId object_id = 0;
    FieldClock::time_point due;
  };

  ObjectId Insert(size_t spawn_index, FieldClock::time_point now);
  ReactorHitResult Advance(Reactor& reactor, size_t event_index, uint16_t delay,
                           FieldClock::time_point now,
                           FieldClock::time_point timer_base,
                           const UserPool& users);
  void ArmTimer(const Reactor& reactor, FieldClock::time_point base);
  void DisarmTimer(ObjectId object_id);
  size_t AdvanceDueTimers(FieldClock::time_point now, const UserPool& users,
                          std::span<ReactorHitResult> timed_changes);
  // Map.wz reactorTime is in seconds. Zero or less never comes back
  void QueueRespawn(size_t spawn_index, ObjectId spent_id,
                    FieldClock::time_point now);
  void ArmRareGather(FieldClock::time_point now, util::Rng& rng);
  // A floor point kRareGatherClearanceX from every reactor and the stone
  [[nodiscard]] std::optional<FieldPoint> PickRareGatherPoint(
      const wz::FieldTemplate& field_template,
      std::optional<int32_t> rune_stone_x, util::Rng& rng) const;

  ObjectSlots<Reactor> reactors_;
  std::vector<Respawn> respawns_;
  std::array<DueTimer, kMaxReactorTimers> timers_{};
  size_t timer_count_ = 0;
  std::array<PendingFindItem, kMaxPendingFindItems> find_items_{};
  size_t find_item_count_ = 0;
  bool has_find_item_events_ = false;
  // The field's Map.wz placements, for a respawn and its reactorTime
  std::span<const wz::FieldReactor> placements_;
  // The placement whose position each placement takes. Empty: its own
  std::vector<uint32_t> positions_;
  std::optional<profession::RareGatherField> rare_gather_field_;
  ObjectId rare_gather_id_ = 0;
  std::optional<FieldClock::time_point> next_rare_gather_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_REACTOR_POOL_H_
