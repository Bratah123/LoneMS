#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "game/constants/profession/profession_constants.h"
#include "game/field/field_state.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/profession/gather.h"
#include "game/profession/profession.h"
#include "game/rune_stone/rune_stone.h"
#include "net/packets/field/reactor_pool_packet.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

bool ReactorPool::ClaimGather(const ObjectId object_id,
                              const uint32_t character_id,
                              const std::chrono::milliseconds swing,
                              const FieldClock::time_point now) {
  Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr || reactor->gatherer_id != 0) {
    return false;
  }
  reactor->gatherer_id = character_id;
  reactor->gather_claimed_at = now;
  reactor->last_gather_hit = {};
  reactor->gather_hits = 0;
  reactor->gather_swing = swing;
  ++active_gather_claims_;
  DisarmTimer(object_id);
  return true;
}

bool ReactorPool::HitGather(const ObjectId object_id,
                            const uint32_t character_id, const uint16_t delay,
                            const FieldClock::time_point now,
                            const UserPool& users) {
  Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr || reactor->gatherer_id == 0 ||
      reactor->gatherer_id != character_id ||
      reactor->gather_hits >=
          profession::GetGatherHitCount(*reactor->reactor_template)) {
    return false;
  }
  if (reactor->gather_hits > 0 &&
      now - reactor->last_gather_hit <
          reactor->gather_swing *
              constants::profession::kGatherHitIntervalPercent /
              util::kPercent32) {
    return false;
  }
  ++reactor->gather_hits;
  reactor->last_gather_hit = now;
  const wz::ReactorState* state = FindReactorState(*reactor);
  const std::optional<size_t> event_index =
      state != nullptr ? profession::FindGatherEventIndex(*state)
                       : std::nullopt;
  // 0100014 sends one CP 672 more than it has type 8 events
  if (!event_index) {
    users.Broadcast(net::packets::reactor_pool::ReactorChangeState(
        *reactor, delay, kReactorResyncEventIndex));
    return true;
  }
  reactor->state = state->events[*event_index].state;
  reactor->last_hit = now;
  users.Broadcast(net::packets::reactor_pool::ReactorChangeState(
      *reactor, delay, static_cast<int8_t>(*event_index)));
  return true;
}

void ReactorPool::ResetGather(const ObjectId object_id,
                              const FieldClock::time_point now,
                              const UserPool& users) {
  Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr) {
    return;
  }
  const bool moved = reactor->state != 0 || reactor->gather_hits > 0;
  if (reactor->gatherer_id != 0 && active_gather_claims_ > 0) {
    --active_gather_claims_;
  }
  reactor->gatherer_id = 0;
  reactor->gather_hits = 0;
  reactor->state = 0;
  std::erase_if(respawns_, [object_id](const Respawn& respawn) {
    return respawn.spent_id == object_id;
  });
  ArmTimer(*reactor, now);
  if (moved) {
    users.Broadcast(net::packets::reactor_pool::ReactorResetState(*reactor));
  }
}

void ReactorPool::FinishGather(const ObjectId object_id,
                               const FieldClock::time_point now,
                               const UserPool& users) {
  const Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr) {
    return;
  }
  if (reactor->gatherer_id != 0 && active_gather_claims_ > 0) {
    --active_gather_claims_;
  }
  users.Broadcast(net::packets::reactor_pool::ReactorLeaveField(*reactor));
  const size_t spawn_index = reactor->spawn_index;
  std::erase_if(respawns_, [object_id](const Respawn& respawn) {
    return respawn.spent_id == object_id;
  });
  DisarmTimer(object_id);
  reactors_.Erase(object_id);
  QueueRespawn(spawn_index, 0, now);
}

size_t ReactorPool::ExpireGatherClaims(const FieldClock::time_point now,
                                       const UserPool& users,
                                       const std::span<uint32_t> out) {
  if (active_gather_claims_ == 0) {
    return 0;
  }
  size_t count = 0;
  for (const Reactor& reactor : reactors_.objects()) {
    if (count == out.size()) {
      break;
    }
    if (reactor.gatherer_id != 0 &&
        now - reactor.gather_claimed_at >
            constants::profession::kGatherClaimTimeout) {
      out[count++] = reactor.gatherer_id;
      ResetGather(reactor.object_id, now, users);
    }
  }
  return count;
}

void ReactorPool::UpdateRareGather(const FieldClock::time_point now,
                                   const wz::FieldTemplate& field_template,
                                   const MobPool& mobs, const bool instance,
                                   const std::optional<int32_t> rune_stone_x,
                                   const UserPool& users, util::Rng& rng) {
  if (!rare_gather_field_) {
    rare_gather_field_ =
        profession::CheckRareGatherField(field_template, mobs, instance);
  }
  if (!rare_gather_field_->enabled || rare_gather() != nullptr) {
    return;
  }
  if (!next_rare_gather_) {
    ArmRareGather(now, rng);
    return;
  }
  if (now < *next_rare_gather_) {
    return;
  }
  const int32_t template_id =
      profession::RollRareGatherReactor(rare_gather_field_->mob_level, rng);
  const std::optional<FieldPoint> point =
      PickRareGatherPoint(field_template, rune_stone_x, rng);
  if (template_id == 0 || !point ||
      SpawnRareGather(template_id, static_cast<int16_t>(point->x),
                      static_cast<int16_t>(point->y), rng.NextInt(0, 1) != 0,
                      users) == 0) {
    ArmRareGather(now, rng);
    return;
  }
  util::LogInfo("[Gather] field {} spawned rare reactor {} at ({}, {})",
                field_template.field_id(), template_id, point->x, point->y);
}

ObjectId ReactorPool::SpawnRareGather(const int32_t template_id,
                                      const int16_t x, const int16_t y,
                                      const bool flip, const UserPool& users) {
  if (rare_gather() != nullptr) {
    return 0;
  }
  const ObjectId id = SpawnScripted(template_id, x, y, flip, users);
  if (id != 0) {
    rare_gather_id_ = id;
    next_rare_gather_.reset();
  }
  return id;
}

void ReactorPool::ArmRareGather(const FieldClock::time_point now,
                                util::Rng& rng) {
  namespace c = constants::profession;
  const auto low = std::chrono::duration_cast<std::chrono::seconds>(
                       c::kRareGatherSpawnDelayMin)
                       .count();
  const auto high = std::chrono::duration_cast<std::chrono::seconds>(
                        c::kRareGatherSpawnDelayMax)
                        .count();
  next_rare_gather_ =
      now + std::chrono::seconds(rng.NextInt(static_cast<int32_t>(low),
                                             static_cast<int32_t>(high)));
}

std::optional<FieldPoint> ReactorPool::PickRareGatherPoint(
    const wz::FieldTemplate& field_template,
    const std::optional<int32_t> rune_stone_x, util::Rng& rng) const {
  namespace c = constants::profession;
  const auto clear = [&](const int32_t x) {
    return (!rune_stone_x ||
            std::abs(x - *rune_stone_x) >= c::kRareGatherClearanceX) &&
           std::ranges::none_of(reactors_.objects(), [x](const Reactor& other) {
             return std::abs(x - other.x) < c::kRareGatherClearanceX;
           });
  };
  for (int32_t attempt = 0; attempt < c::kRareGatherPointTries; ++attempt) {
    const std::optional<FieldPoint> point =
        rune_stone::PickRuneStonePoint(field_template, rng);
    if (!point) {
      return std::nullopt;
    }
    if (std::in_range<int16_t>(point->x) && std::in_range<int16_t>(point->y) &&
        clear(point->x)) {
      return point;
    }
  }
  return std::nullopt;
}

}  // namespace lonems::game::field
