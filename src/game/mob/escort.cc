#include "game/mob/escort.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

constexpr int32_t kNoEscortNode = -1;
constexpr std::string_view kEscortAttack1ActName = "attack1";
constexpr std::string_view kEscortSayActName = "say";
constexpr std::string_view kEscortEyeActName = "eye";

using EscortNodeIndices = std::array<int32_t, wz::kMaxEscortNodes>;

[[nodiscard]] int32_t IndexOfEscortNode(const wz::EscortNodeInfo& info,
                                        const int32_t key) {
  const wz::EscortNode* node = info.GetNode(key);
  return node == nullptr ? kNoEscortNode
                         : static_cast<int32_t>(node - info.nodes.data());
}

[[nodiscard]] uint64_t EscortNodeBit(const int32_t index) {
  return uint64_t{1} << static_cast<uint32_t>(index);
}

// Bits ascend in key order, so between equal paths the lower keys win
size_t FindShortestEscortPath(const wz::EscortNodeInfo& info,
                              const int32_t start, const int32_t finish,
                              EscortNodeIndices& path) {
  EscortNodeIndices previous{};
  previous.fill(kNoEscortNode);
  EscortNodeIndices queue{};
  size_t head = 0;
  size_t tail = 0;
  queue[tail++] = start;
  uint64_t seen = EscortNodeBit(start);
  while (head < tail && (seen & EscortNodeBit(finish)) == 0) {
    const int32_t current = queue[head++];
    uint64_t next = 0;
    for (const int32_t key : info.nodes[static_cast<size_t>(current)].edges()) {
      const int32_t index = IndexOfEscortNode(info, key);
      if (index != kNoEscortNode) {
        next |= EscortNodeBit(index);
      }
    }
    next &= ~seen;
    seen |= next;
    for (; next != 0; next &= next - 1) {
      const int index = std::countr_zero(next);
      previous[static_cast<size_t>(index)] = current;
      queue[tail++] = index;
    }
  }
  if ((seen & EscortNodeBit(finish)) == 0) {
    return 0;
  }
  size_t length = 0;
  for (int32_t at = finish; at != kNoEscortNode;
       at = previous[static_cast<size_t>(at)]) {
    path[length++] = at;
  }
  std::ranges::reverse(std::span(path).first(length));
  return length;
}

// Reservoir sampling over every simple path, one walk with no allocation
size_t FindRandomEscortPath(const wz::EscortNodeInfo& info, const int32_t start,
                            const int32_t finish, util::Rng& rng,
                            EscortNodeIndices& chosen) {
  EscortNodeIndices path{};
  std::array<uint8_t, wz::kMaxEscortNodes> cursor{};
  size_t depth = 1;
  path[0] = start;
  uint64_t on_path = EscortNodeBit(start);
  int32_t found = 0;
  size_t chosen_length = 0;
  for (size_t step = 0; depth > 0 && step < kMaxEscortRouteSearchSteps;
       ++step) {
    const int32_t current = path[depth - 1];
    const std::span<const int32_t> edges =
        info.nodes[static_cast<size_t>(current)].edges();
    if (current == finish || cursor[depth - 1] == edges.size()) {
      if (current == finish && rng.NextInt(0, found++) == 0) {
        std::ranges::copy(std::span(path).first(depth), chosen.begin());
        chosen_length = depth;
      }
      on_path &= ~EscortNodeBit(current);
      --depth;
      continue;
    }
    const int32_t next = IndexOfEscortNode(info, edges[cursor[depth - 1]++]);
    if (next == kNoEscortNode || (on_path & EscortNodeBit(next)) != 0) {
      continue;
    }
    path[depth] = next;
    cursor[depth] = 0;
    on_path |= EscortNodeBit(next);
    ++depth;
  }
  return chosen_length;
}

}  // namespace

bool IsEscortMob(const wz::MobTemplate& mob_template) {
  return mob_template.escort() == kEscortTemplateType;
}

int32_t EscortSayActOf(const std::string_view act) {
  if (act == kEscortAttack1ActName) {
    return kEscortAttack1Act;
  }
  if (act == kEscortSayActName) {
    return kEscortSayAct;
  }
  if (act == kEscortEyeActName) {
    return kEscortEyeAct;
  }
  return kNoEscortSayAct;
}

std::chrono::milliseconds EscortSayTime(const wz::EscortStopInfo& stop) {
  if (stop.say_tic > 0) {
    return std::chrono::seconds(stop.say_tic);
  }
  if (stop.stop_duration > 0) {
    return std::chrono::seconds(stop.stop_duration);
  }
  return kEscortSayFallbackTime;
}

std::optional<EscortRoute> EscortRoute::Build(const wz::EscortNodeInfo& info,
                                              const int32_t start_key,
                                              const int32_t finish_key,
                                              const EscortRouteChoice choice,
                                              util::Rng* rng) {
  const int32_t start = IndexOfEscortNode(info, start_key);
  const int32_t finish = IndexOfEscortNode(info, finish_key);
  if (start == kNoEscortNode || finish == kNoEscortNode) {
    return std::nullopt;
  }
  EscortNodeIndices path{};
  const size_t length =
      choice == EscortRouteChoice::kRandom && rng != nullptr
          ? FindRandomEscortPath(info, start, finish, *rng, path)
          : FindShortestEscortPath(info, start, finish, path);
  if (length == 0) {
    return std::nullopt;
  }
  EscortRoute route;
  for (const int32_t index : std::span(path).first(length)) {
    route.nodes_[route.count_++] = &info.nodes[static_cast<size_t>(index)];
  }
  return route;
}

size_t EscortRoute::CountStops() const {
  return static_cast<size_t>(std::ranges::count(
      nodes(), wz::EscortNodeAttr::kStop,
      [](const wz::EscortNode* node) { return node->attr; }));
}

EscortClock::time_point EscortProgress::next_deadline() const {
  return phase_ == EscortPhase::kStopped ? std::min(stop_end_, next_say_)
                                         : EscortClock::time_point::max();
}

void EscortProgress::Start(const EscortRoute& route,
                           const EscortClock::time_point now) {
  dest_index_ = 1;
  phase_ = EscortPhase::kWalking;
  last_node_at_ = EscortClock::time_point::min();
  if (route.node(0).attr == wz::EscortNodeAttr::kStop) {
    BeginStop(route.node(0), now);
  }
}

EscortCollisionCheck EscortProgress::Check(
    const EscortRoute& route, const uint32_t dest_index,
    const EscortClock::time_point now) const {
  if (phase_ == EscortPhase::kArrived) {
    return EscortCollisionCheck::kAlreadyArrived;
  }
  if (int64_t{dest_index} != int64_t{dest_index_} + 1) {
    return EscortCollisionCheck::kNotNext;
  }
  if (phase_ == EscortPhase::kStopped) {
    return EscortCollisionCheck::kStopped;
  }
  if (last_node_at_ != EscortClock::time_point::min() &&
      now < last_node_at_ + kEscortMinNodeMs) {
    return EscortCollisionCheck::kTooFast;
  }
  return dest_index == route.size() ? EscortCollisionCheck::kArrived
                                    : EscortCollisionCheck::kAccepted;
}

void EscortProgress::Reach(const EscortRoute& route,
                           const EscortClock::time_point now) {
  const auto reached = static_cast<size_t>(dest_index_);
  ++dest_index_;
  last_node_at_ = now;
  if (static_cast<size_t>(dest_index_) >= route.size()) {
    Finish(route);
    return;
  }
  if (route.node(reached).attr == wz::EscortNodeAttr::kStop) {
    BeginStop(route.node(reached), now);
  }
}

void EscortProgress::BeginStop(const wz::EscortNode& node,
                               const EscortClock::time_point now) {
  phase_ = EscortPhase::kStopped;
  stop_node_ = &node;
  stop_end_ = now + std::chrono::seconds(node.stop.stop_duration);
  next_say_ = now;
  say_cursor_ = 0;
}

void EscortProgress::EndStop() {
  phase_ = EscortPhase::kWalking;
  stop_node_ = nullptr;
  stop_end_ = EscortClock::time_point::max();
  next_say_ = EscortClock::time_point::max();
}

void EscortProgress::Return(const int32_t dest_index,
                            const EscortClock::time_point now) {
  EndStop();
  dest_index_ = dest_index;
  last_node_at_ = now;
}

void EscortProgress::Finish(const EscortRoute& route) {
  EndStop();
  phase_ = EscortPhase::kArrived;
  dest_index_ = static_cast<int32_t>(route.size());
}

const wz::EscortSayLine* EscortProgress::TakeSayLine(
    const EscortClock::time_point now, util::Rng* rng) {
  if (phase_ != EscortPhase::kStopped || stop_node_ == nullptr) {
    return nullptr;
  }
  const wz::EscortStopInfo& stop = stop_node_->stop;
  const std::span<const wz::EscortSayLine> says = stop.says();
  if (says.empty() || say_cursor_ >= says.size()) {
    next_say_ = EscortClock::time_point::max();
    return nullptr;
  }
  const size_t line = stop.is_random && rng != nullptr
                          ? static_cast<size_t>(rng->NextInt(
                                0, static_cast<int32_t>(says.size()) - 1))
                          : say_cursor_;
  say_cursor_ = static_cast<uint8_t>(
      stop.is_repeat ? (say_cursor_ + 1U) % says.size() : say_cursor_ + 1U);
  next_say_ = stop.say_tic > 0 ? now + std::chrono::seconds(stop.say_tic)
                               : EscortClock::time_point::max();
  return &says[line];
}

}  // namespace lonems::game::mob
