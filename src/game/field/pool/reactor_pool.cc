#include "game/field/pool/reactor_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/quest/quest_demand.h"
#include "net/packets/field/reactor_pool_packet.h"
#include "server/field_config.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

namespace {

// sub_C1D510 0xC1D623 hits a reactor only through events of type 0-4
constexpr int32_t kMaxHitEventType = 4;
// CReactorPool::CheckClick 0xC20D3B clicks only events of this type
constexpr int32_t kClickEventType = 9;
// CheckClick 0xC2113C reads (item id, count) pairs with count in 1-2000
constexpr int32_t kMaxClickItemCount = 2000;

const wz::ReactorState* FindState(const Reactor& reactor) {
  for (const wz::ReactorState& state : reactor.reactor_template->states()) {
    if (state.state == reactor.state) {
      return &state;
    }
  }
  return nullptr;
}

bool InReach(const user::User& user, const Reactor& reactor) {
  const user::FieldPosition& position = user.position();
  return std::abs(position.x - reactor.x) <= server::kReactorReachX &&
         std::abs(position.y - reactor.y) <= server::kReactorReachY;
}

// Every (item id, count) pair the click event needs is held
bool HasClickItems(const user::User& user, const wz::ReactorEvent& event) {
  const std::span<const int32_t> args = event.args;
  for (size_t index = 0; index + 1 < args.size(); index += 2) {
    const int32_t count = args[index + 1];
    if (count <= 0 || count > kMaxClickItemCount) {
      continue;
    }
    if (inventory::GetItemCount(user.character_data(), args[index]) < count) {
      return false;
    }
  }
  return true;
}

void LogRefused(const user::User& user, const ObjectId object_id,
                const std::string_view reason) {
  util::LogInfo("[Reactor] {} refused for character {}: {}", object_id,
                user.character_id(), reason);
}

}  // namespace

void ReactorPool::Spawn(const wz::FieldTemplate& field_template) {
  placements_ = field_template.reactors();
  reactors_.Reserve(placements_.size());
  for (size_t index = 0; index < placements_.size(); ++index) {
    Insert(index);
  }
}

ObjectId ReactorPool::Insert(const size_t spawn_index) {
  const wz::FieldReactor& placement = placements_[spawn_index];
  const wz::ReactorTemplate* reactor_template =
      wz::ReactorInfo::Get().GetReactorTemplate(placement.id);
  if (reactor_template == nullptr || !std::in_range<int16_t>(placement.x) ||
      !std::in_range<int16_t>(placement.y)) {
    return 0;
  }
  const ObjectId id =
      reactors_.Insert(Reactor{.object_id = 0,
                               .reactor_template = reactor_template,
                               .spawn_index = spawn_index,
                               .state = 0,
                               .x = static_cast<int16_t>(placement.x),
                               .y = static_cast<int16_t>(placement.y),
                               .flip = placement.flip,
                               .name = placement.name,
                               .last_hit = {}});
  reactors_.Find(id)->object_id = id;
  return id;
}

void ReactorPool::SendEnterField(const user::User& user) const {
  for (const Reactor& reactor : reactors_.objects()) {
    user.socket().SendPacket(
        net::packets::reactor_pool::ReactorEnterField(reactor));
  }
}

void ReactorPool::Update(const FieldClock::time_point now,
                         const UserPool& users) {
  for (auto it = respawns_.begin(); it != respawns_.end();) {
    if (it->at > now) {
      ++it;
      continue;
    }
    const ObjectId id = Insert(it->spawn_index);
    it = respawns_.erase(it);
    if (const Reactor* reactor = reactors_.Find(id)) {
      users.Broadcast(net::packets::reactor_pool::ReactorEnterField(*reactor));
    }
  }
}

std::optional<ReactorHitResult> ReactorPool::OnHit(
    const user::User& user, const ReactorHitRequest& request,
    const FieldClock::time_point now, const UserPool& users) {
  Reactor* reactor = reactors_.Find(request.object_id);
  if (reactor == nullptr) {
    return std::nullopt;
  }
  const wz::ReactorTemplate& data = *reactor->reactor_template;
  if (data.not_hitable() != 0) {
    LogRefused(user, request.object_id, "not hitable");
    return std::nullopt;
  }
  // sub_C1D510 0xC1D9C1 skips a reactor whose quest is not in progress
  if (data.quest() != 0 &&
      (!std::in_range<uint16_t>(data.quest()) ||
       quest::GetQuestState(user.character_data(),
                            static_cast<uint16_t>(data.quest())) !=
           quest::QuestState::kPerform)) {
    LogRefused(user, request.object_id, "its quest is not in progress");
    return std::nullopt;
  }
  if (!InReach(user, *reactor)) {
    LogRefused(user, request.object_id, "out of reach");
    return std::nullopt;
  }
  if (now - reactor->last_hit < server::kMinReactorHitInterval) {
    return std::nullopt;
  }
  const wz::ReactorState* state = FindState(*reactor);
  if (state == nullptr) {
    return std::nullopt;
  }
  for (size_t index = 0; index < state->events.size(); ++index) {
    const wz::ReactorEvent& event = state->events[index];
    if (event.type < 0 || event.type > kMaxHitEventType) {
      continue;
    }
    const bool skill_event = !event.active_skill_ids.empty();
    if (skill_event != request.by_skill ||
        (skill_event &&
         !std::ranges::contains(event.active_skill_ids, request.skill_id))) {
      continue;
    }
    return Advance(*reactor, index, request.delay, now, users);
  }
  LogRefused(user, request.object_id, "no hit event in its state");
  return std::nullopt;
}

std::optional<ReactorHitResult> ReactorPool::OnClick(
    const user::User& user, const ObjectId object_id,
    const FieldClock::time_point now, const UserPool& users) {
  Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr) {
    return std::nullopt;
  }
  if (!InReach(user, *reactor)) {
    LogRefused(user, object_id, "out of reach");
    return std::nullopt;
  }
  if (now - reactor->last_hit < server::kMinReactorHitInterval) {
    return std::nullopt;
  }
  const wz::ReactorState* state = FindState(*reactor);
  if (state == nullptr) {
    return std::nullopt;
  }
  for (size_t index = 0; index < state->events.size(); ++index) {
    const wz::ReactorEvent& event = state->events[index];
    if (event.type != kClickEventType) {
      continue;
    }
    if (!HasClickItems(user, event)) {
      LogRefused(user, object_id, "the items the click needs are not held");
      return std::nullopt;
    }
    return Advance(*reactor, index, 0, now, users);
  }
  LogRefused(user, object_id, "no click event in its state");
  return std::nullopt;
}

ReactorHitResult ReactorPool::Advance(Reactor& reactor,
                                      const size_t event_index,
                                      const uint16_t delay,
                                      const FieldClock::time_point now,
                                      const UserPool& users) {
  const wz::ReactorState* state = FindState(reactor);
  reactor.state = state->events[event_index].state;
  reactor.last_hit = now;
  const ReactorHitResult result{
      .template_id = reactor.reactor_template->template_id(),
      .object_id = reactor.object_id,
      .x = reactor.x,
      .y = reactor.y,
      .destroyed =
          FindState(reactor) == nullptr || FindState(reactor)->events.empty()};
  if (!result.destroyed) {
    users.Broadcast(net::packets::reactor_pool::ReactorChangeState(
        reactor, delay, static_cast<int8_t>(event_index)));
    return result;
  }
  users.Broadcast(net::packets::reactor_pool::ReactorLeaveField(reactor));
  const size_t spawn_index = reactor.spawn_index;
  reactors_.Erase(reactor.object_id);
  // Map.wz reactorTime is in seconds. Zero or less never comes back
  if (const int32_t seconds = placements_[spawn_index].reactor_time;
      seconds > 0) {
    respawns_.push_back({.spawn_index = spawn_index,
                         .at = now + std::chrono::seconds(seconds)});
  }
  return result;
}

}  // namespace lonems::game::field
