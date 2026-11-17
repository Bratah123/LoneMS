#include "game/field/pool/reactor_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/field_config.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/quest/quest_demand.h"
#include "net/packets/field/reactor_pool_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

namespace {

// CReactorPool::FindHitReactor 0xC1D510 at 0xC1D623: only events of type 0-4
constexpr int32_t kMaxHitEventType = 4;
// CReactorPool::CheckClick 0xC20D3B clicks only events of this type
constexpr int32_t kClickEventType = 9;
// KMST REACTOR_EVENT_TYPE FINDITEM_UPDATE, no client function compares it
constexpr int32_t kFindItemEventType = 100;
// The item drop event args: 0 the item, 1 the count, absent meaning one
constexpr size_t kFindItemIdArg = 0;
constexpr size_t kFindItemCountArg = 1;
constexpr int32_t kDefaultFindItemCount = 1;
// Server reading of a click event's odd tail value, which CheckClick drops
constexpr int32_t kReactorClickConsumesItems = 1;
// sub_C21260 0xC21260 leaves its wait for LP 853 on any index but -2
constexpr int8_t kReactorResyncEventIndex = -1;
// sub_C21260 0xC21260 plays the change, then the state's idle layer
constexpr int8_t kReactorScriptedChangeIndex = -1;
// Pixels past clickArea a click passes, for the last move the server saw
constexpr int32_t kReactorClickAreaSlack = 20;
// LP 853 delay of a script's state change and of a resync, played at once
constexpr uint16_t kReactorNoChangeDelay = 0;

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
  return std::abs(position.x - reactor.x) <= kReactorReachX &&
         std::abs(position.y - reactor.y) <= kReactorReachY;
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

// The pairs a click takes: all of them when the odd tail value asks for it
std::span<const int32_t> ConsumedReactorClickItems(
    const wz::ReactorEvent& event) {
  const std::span<const int32_t> args = event.args;
  if (args.size() % 2 == 0 || args.back() != kReactorClickConsumesItems) {
    return {};
  }
  return args.first(args.size() - 1);
}

// CheckClick 0xC20C50: PtInRect on clickArea offset by the reactor, unflipped
bool InReactorClickArea(const user::User& user, const Reactor& reactor,
                        const wz::ReactorEvent& event) {
  if (!event.has_click_area || event.click_lt.x >= event.click_rb.x ||
      event.click_lt.y >= event.click_rb.y) {
    return true;
  }
  const user::FieldPosition& position = user.position();
  return position.x >= reactor.x + event.click_lt.x - kReactorClickAreaSlack &&
         position.x < reactor.x + event.click_rb.x + kReactorClickAreaSlack &&
         position.y >= reactor.y + event.click_lt.y - kReactorClickAreaSlack &&
         position.y < reactor.y + event.click_rb.y + kReactorClickAreaSlack;
}

void LogRefused(const user::User& user, const ObjectId object_id,
                const std::string_view reason) {
  util::LogInfo("[Reactor] {} refused for character {}: {}", object_id,
                user.character_id(), reason);
}

bool HasFindItemEvent(const wz::ReactorTemplate& reactor) {
  return std::ranges::any_of(
      reactor.states(), [](const wz::ReactorState& state) {
        return std::ranges::any_of(state.events,
                                   [](const wz::ReactorEvent& event) {
                                     return event.type == kFindItemEventType;
                                   });
      });
}

// The item, exactly the count, so no copy is lost, in the rect lt / rb span
bool WantsDrop(const Reactor& reactor, const wz::ReactorEvent& event,
               const int32_t item_id, const int32_t count, const int32_t x,
               const int32_t y) {
  if (event.type != kFindItemEventType || event.args.size() <= kFindItemIdArg ||
      event.args[kFindItemIdArg] <= 0 ||
      event.args[kFindItemIdArg] != item_id) {
    return false;
  }
  const int32_t needed = event.args.size() > kFindItemCountArg
                             ? event.args[kFindItemCountArg]
                             : kDefaultFindItemCount;
  if (count != std::max(needed, kDefaultFindItemCount)) {
    return false;
  }
  const int32_t left = reactor.x + std::min(event.lt.x, event.rb.x);
  const int32_t right = reactor.x + std::max(event.lt.x, event.rb.x);
  const int32_t top = reactor.y + std::min(event.lt.y, event.rb.y);
  const int32_t bottom = reactor.y + std::max(event.lt.y, event.rb.y);
  return x >= left && x <= right && y >= top && y <= bottom;
}

}  // namespace

std::string_view ReactorClickRefusalName(const ReactorClickRefusal refusal) {
  switch (refusal) {
    case ReactorClickRefusal::kNoReactor:
      return "no such reactor";
    case ReactorClickRefusal::kTooSoon:
      return "too soon";
    case ReactorClickRefusal::kOutOfReach:
      return "out of reach";
    case ReactorClickRefusal::kOutsideClickArea:
      return "outside its click area";
    case ReactorClickRefusal::kNoClickEvent:
      return "no click event in its state";
    case ReactorClickRefusal::kMissingItems:
      return "the items the click needs are not held";
  }
  return "unknown";
}

void ReactorPool::Spawn(const wz::FieldTemplate& field_template) {
  placements_ = field_template.reactors();
  reactors_.Reserve(placements_.size());
  for (size_t index = 0; index < placements_.size(); ++index) {
    const ObjectId id = Insert(index);
    if (const Reactor* reactor = reactors_.Find(id);
        reactor != nullptr && HasFindItemEvent(*reactor->reactor_template)) {
      has_find_item_events_ = true;
    }
  }
}

ObjectId ReactorPool::SpawnScripted(const int32_t template_id, const int16_t x,
                                    const int16_t y, const bool flip,
                                    const UserPool& users) {
  const wz::ReactorTemplate* reactor_template =
      wz::ReactorInfo::Get().GetReactorTemplate(template_id);
  const auto scripted = std::ranges::count(
      reactors_.objects(), kScriptedReactor, &Reactor::spawn_index);
  if (reactor_template == nullptr ||
      std::cmp_greater_equal(scripted, kMaxScriptedReactors)) {
    return 0;
  }
  const ObjectId id =
      reactors_.Insert(Reactor{.object_id = 0,
                               .reactor_template = reactor_template,
                               .spawn_index = kScriptedReactor,
                               .state = 0,
                               .x = x,
                               .y = y,
                               .flip = flip,
                               .name = {},
                               .last_hit = {},
                               .last_clicker = 0,
                               .last_click = {}});
  Reactor* reactor = reactors_.Find(id);
  reactor->object_id = id;
  if (HasFindItemEvent(*reactor_template)) {
    has_find_item_events_ = true;
  }
  users.Broadcast(net::packets::reactor_pool::ReactorEnterField(*reactor));
  return id;
}

ObjectId ReactorPool::Insert(const size_t spawn_index) {
  const wz::FieldReactor& placement = placements_[spawn_index];
  const wz::FieldReactor& position =
      positions_.empty() ? placement : placements_[positions_[spawn_index]];
  const wz::ReactorTemplate* reactor_template =
      wz::ReactorInfo::Get().GetReactorTemplate(placement.id);
  if (reactor_template == nullptr || !std::in_range<int16_t>(position.x) ||
      !std::in_range<int16_t>(position.y)) {
    return 0;
  }
  const ObjectId id =
      reactors_.Insert(Reactor{.object_id = 0,
                               .reactor_template = reactor_template,
                               .spawn_index = spawn_index,
                               .state = 0,
                               .x = static_cast<int16_t>(position.x),
                               .y = static_cast<int16_t>(position.y),
                               .flip = position.flip,
                               .name = placement.name,
                               .last_hit = {},
                               .last_clicker = 0,
                               .last_click = {}});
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
    if (const Reactor* spent = reactors_.Find(it->spent_id)) {
      users.Broadcast(net::packets::reactor_pool::ReactorLeaveField(*spent));
      reactors_.Erase(it->spent_id);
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
  // CReactorPool::FindHitReactor 0xC1D510 at 0xC1D9C1: quest must be active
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
  if (now - reactor->last_hit < kMinReactorHitInterval) {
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

std::expected<ReactorClickPermit, ReactorClickRefusal> ReactorPool::CheckClick(
    const user::User& user, const ObjectId object_id,
    const FieldClock::time_point now) {
  Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr) {
    return std::unexpected(ReactorClickRefusal::kNoReactor);
  }
  const bool same_clicker = reactor->last_clicker == user.character_id() &&
                            now - reactor->last_click < kReactorClickInterval;
  if (same_clicker || now - reactor->last_hit < kMinReactorHitInterval) {
    return std::unexpected(ReactorClickRefusal::kTooSoon);
  }
  reactor->last_clicker = user.character_id();
  reactor->last_click = now;
  if (!InReach(user, *reactor)) {
    LogRefused(user, object_id, "out of reach");
    return std::unexpected(ReactorClickRefusal::kOutOfReach);
  }
  const wz::ReactorState* state = FindState(*reactor);
  if (state == nullptr) {
    return std::unexpected(ReactorClickRefusal::kNoClickEvent);
  }
  for (size_t index = 0; index < state->events.size(); ++index) {
    const wz::ReactorEvent& event = state->events[index];
    if (event.type != kClickEventType) {
      continue;
    }
    if (!InReactorClickArea(user, *reactor, event)) {
      LogRefused(user, object_id, "outside its click area");
      return std::unexpected(ReactorClickRefusal::kOutsideClickArea);
    }
    if (!HasClickItems(user, event)) {
      LogRefused(user, object_id, "the items the click needs are not held");
      return std::unexpected(ReactorClickRefusal::kMissingItems);
    }
    return ReactorClickPermit{
        .object_id = object_id,
        .event_index = index,
        .consumed_items = ConsumedReactorClickItems(event)};
  }
  LogRefused(user, object_id, "no click event in its state");
  return std::unexpected(ReactorClickRefusal::kNoClickEvent);
}

std::optional<ReactorHitResult> ReactorPool::ApplyClick(
    const ReactorClickPermit& permit, const FieldClock::time_point now,
    const UserPool& users) {
  Reactor* reactor = reactors_.Find(permit.object_id);
  const wz::ReactorState* state =
      reactor != nullptr ? FindState(*reactor) : nullptr;
  if (state == nullptr || permit.event_index >= state->events.size()) {
    return std::nullopt;
  }
  return Advance(*reactor, permit.event_index, kReactorNoChangeDelay, now,
                 users);
}

void ReactorPool::ResyncClick(const user::User& user,
                              const ObjectId object_id) const {
  if (const Reactor* reactor = reactors_.Find(object_id)) {
    user.socket().SendPacket(net::packets::reactor_pool::ReactorChangeState(
        *reactor, kReactorNoChangeDelay, kReactorResyncEventIndex));
  }
}

const Reactor* ReactorPool::FindByName(const std::string_view name) const {
  for (const Reactor& reactor : reactors_.objects()) {
    if (reactor.spawn_index != kScriptedReactor && reactor.name == name) {
      return &reactor;
    }
  }
  return nullptr;
}

bool ReactorPool::SetState(const ObjectId object_id, const int32_t state,
                           const UserPool& users) {
  Reactor* reactor = reactors_.Find(object_id);
  if (reactor == nullptr ||
      std::ranges::none_of(reactor->reactor_template->states(),
                           [state](const wz::ReactorState& known) {
                             return known.state == state;
                           })) {
    return false;
  }
  reactor->state = state;
  users.Broadcast(net::packets::reactor_pool::ReactorChangeState(
      *reactor, kReactorNoChangeDelay, kReactorScriptedChangeIndex));
  return true;
}

void ReactorPool::Shuffle(util::Rng& rng) {
  positions_.resize(placements_.size());
  for (uint32_t index = 0; index < positions_.size(); ++index) {
    positions_[index] = index;
  }
  for (size_t index = positions_.size(); index > 1; --index) {
    const auto other =
        static_cast<size_t>(rng.NextInt(0, static_cast<int32_t>(index) - 1));
    std::swap(positions_[index - 1], positions_[other]);
  }
  for (Reactor& reactor : reactors_.objects()) {
    if (reactor.spawn_index == kScriptedReactor) {
      continue;
    }
    const wz::FieldReactor& position =
        placements_[positions_[reactor.spawn_index]];
    if (std::in_range<int16_t>(position.x) &&
        std::in_range<int16_t>(position.y)) {
      reactor.x = static_cast<int16_t>(position.x);
      reactor.y = static_cast<int16_t>(position.y);
      reactor.flip = position.flip;
    }
  }
}

void ReactorPool::QueueFindItem(const PendingFindItem& pending) {
  if (find_item_count_ == find_items_.size()) {
    std::ranges::copy(std::span(find_items_).subspan(1), find_items_.begin());
    --find_item_count_;
  }
  find_items_[find_item_count_++] = pending;
}

size_t ReactorPool::TakeDueFindItems(
    const FieldClock::time_point now,
    const std::span<PendingFindItem, kMaxPendingFindItems> out) {
  size_t due = 0;
  while (due < find_item_count_ && find_items_[due].at <= now) {
    out[due] = find_items_[due];
    ++due;
  }
  std::ranges::copy(std::span(find_items_).subspan(due, find_item_count_ - due),
                    find_items_.begin());
  find_item_count_ -= due;
  return due;
}

std::optional<ReactorHitResult> ReactorPool::OnItemFound(
    const int32_t item_id, const int32_t count, const int16_t x,
    const int16_t y, const FieldClock::time_point now, const UserPool& users) {
  for (const ObjectId id : reactors_.ids()) {
    Reactor* reactor = reactors_.Find(id);
    const wz::ReactorState* state =
        reactor != nullptr ? FindState(*reactor) : nullptr;
    if (state == nullptr) {
      continue;
    }
    for (size_t index = 0; index < state->events.size(); ++index) {
      if (WantsDrop(*reactor, state->events[index], item_id, count, x, y)) {
        return Advance(*reactor, index, 0, now, users);
      }
    }
  }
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
  const wz::ReactorState* next = FindState(reactor);
  const ReactorHitResult result{
      .template_id = reactor.reactor_template->template_id(),
      .object_id = reactor.object_id,
      .x = reactor.x,
      .y = reactor.y,
      .state = reactor.state,
      .name = reactor.name,
      .destroyed = next == nullptr || next->events.empty()};
  // The client has no layer for a state Reactor.wz lacks, so it leaves now
  if (next == nullptr) {
    users.Broadcast(net::packets::reactor_pool::ReactorLeaveField(reactor));
    const size_t spawn_index = reactor.spawn_index;
    reactors_.Erase(reactor.object_id);
    QueueRespawn(spawn_index, 0, now);
    return result;
  }
  // LP 853 plays the break on the attack delay. LP 857 alone waits 400 ms
  users.Broadcast(net::packets::reactor_pool::ReactorChangeState(
      reactor, delay, static_cast<int8_t>(event_index)));
  if (result.destroyed) {
    QueueRespawn(reactor.spawn_index, reactor.object_id, now);
  }
  return result;
}

void ReactorPool::QueueRespawn(const size_t spawn_index,
                               const ObjectId spent_id,
                               const FieldClock::time_point now) {
  if (spawn_index == kScriptedReactor) {
    return;
  }
  if (const int32_t seconds = placements_[spawn_index].reactor_time;
      seconds > 0) {
    respawns_.push_back({.spawn_index = spawn_index,
                         .spent_id = spent_id,
                         .at = now + std::chrono::seconds(seconds)});
  }
}

}  // namespace lonems::game::field
