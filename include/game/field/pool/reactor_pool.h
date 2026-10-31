#ifndef LONEMS_GAME_FIELD_POOL_REACTOR_POOL_H_
#define LONEMS_GAME_FIELD_POOL_REACTOR_POOL_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

// Client REACTOR. One Map.wz reactor placement and the state it is in
struct Reactor {
  ObjectId object_id = 0;
  const wz::ReactorTemplate* reactor_template = nullptr;
  // Index into FieldTemplate::reactors(), so a respawn finds its placement
  size_t spawn_index = 0;
  int32_t state = 0;
  int16_t x = 0;
  int16_t y = 0;
  bool flip = false;
  std::string_view name;
  FieldClock::time_point last_hit;
};

// CP 672 from sub_C1D510 (the attack key) or FindSkillReactor 0xC1E0B0
struct ReactorHitRequest {
  ObjectId object_id = 0;
  bool by_skill = false;
  // Bit 0 the user faces left, bit 1 the user stands on a foothold
  uint32_t hit_option = 0;
  // Ms the client waits before it plays the hit (tHitStart)
  uint16_t delay = 0;
  int32_t skill_id = 0;
};

// What the user's action did to a reactor. The handler runs the script
struct ReactorHitResult {
  int32_t template_id = 0;
  ObjectId object_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  // Reached a state with no event: the reactor left and its script runs
  bool destroyed = false;
};

// Client CReactorPool. Reactors come from Map.wz and respawn after
// reactorTime seconds once destroyed
class ReactorPool {
 public:
  void Spawn(const wz::FieldTemplate& field_template);

  [[nodiscard]] const Reactor* Find(ObjectId object_id) const {
    return reactors_.Find(object_id);
  }
  [[nodiscard]] std::span<const Reactor> reactors() const {
    return reactors_.objects();
  }
  [[nodiscard]] bool has_pending_respawns() const noexcept {
    return !respawns_.empty();
  }

  // Sends every reactor to a user who just entered
  void SendEnterField(const user::User& user) const;
  // Brings back destroyed reactors whose reactorTime passed
  void Update(FieldClock::time_point now, const UserPool& users);

  // CP 672. nullopt: refused, nothing changed
  std::optional<ReactorHitResult> OnHit(const user::User& user,
                                        const ReactorHitRequest& request,
                                        FieldClock::time_point now,
                                        const UserPool& users);
  // CP 673 (CReactorPool::CheckClick 0xC20C50). nullopt: refused
  std::optional<ReactorHitResult> OnClick(const user::User& user,
                                          ObjectId object_id,
                                          FieldClock::time_point now,
                                          const UserPool& users);

 private:
  struct Respawn {
    size_t spawn_index = 0;
    FieldClock::time_point at;
  };

  ObjectId Insert(size_t spawn_index);
  // Moves the reactor to the event's state, then LP 853 or LP 857
  ReactorHitResult Advance(Reactor& reactor, size_t event_index, uint16_t delay,
                           FieldClock::time_point now, const UserPool& users);

  ObjectSlots<Reactor> reactors_;
  std::vector<Respawn> respawns_;
  // The field's Map.wz placements, for a respawn and its reactorTime
  std::span<const wz::FieldReactor> placements_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_REACTOR_POOL_H_
