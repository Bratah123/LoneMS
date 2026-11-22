#include "game/field/pool/decomposer_pool.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <utility>

#include "game/constants/profession/profession_constants.h"
#include "game/field/pool/user_pool.h"
#include "net/packets/field/decomposer_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::field {

const Decomposer* DecomposerPool::Find(const uint32_t owner_id) const {
  const auto found =
      std::ranges::find(decomposers_, owner_id, &Decomposer::owner_id);
  return found != decomposers_.end() ? &*found : nullptr;
}

bool DecomposerPool::HasDecomposerNear(const int16_t x, const int16_t y) const {
  constexpr int64_t kSpacing = constants::profession::kDecomposerSpacing;
  return std::ranges::any_of(decomposers_, [x, y](const Decomposer& other) {
    const int64_t dx = int64_t{other.x} - x;
    const int64_t dy = int64_t{other.y} - y;
    return (dx * dx) + (dy * dy) < kSpacing * kSpacing;
  });
}

bool DecomposerPool::HasNpcNear(const wz::FieldTemplate& field, const int16_t x,
                                const int16_t y) {
  // FindNpc 0xB6BCD0: an octagon of three rects, sqrt 2 rounded to 1.414
  constexpr double kNarrowFactor = std::numbers::sqrt2 - 1;
  constexpr double kDiagonalDivisor = std::numbers::sqrt2;
  constexpr double kRange = constants::profession::kDecomposerNpcSpacing;
  constexpr auto kNarrow = static_cast<int32_t>(kRange * kNarrowFactor);
  constexpr auto kDiagonal = static_cast<int32_t>(kRange / kDiagonalDivisor);
  constexpr auto kWide = static_cast<int32_t>(kRange);
  return std::ranges::any_of(field.lives(), [x, y](const wz::FieldLife& life) {
    if (life.type != wz::LifeType::kNpc || life.hide) {
      return false;
    }
    const int32_t dx = std::abs(life.x - x);
    const int32_t dy = std::abs(life.cy - y);
    return (dx <= kWide && dy <= kNarrow) || (dx <= kNarrow && dy <= kWide) ||
           (dx <= kDiagonal && dy <= kDiagonal);
  });
}

bool DecomposerPool::Place(Decomposer decomposer, const UserPool& users) {
  if (Find(decomposer.owner_id) != nullptr) {
    return false;
  }
  decomposers_.push_back(std::move(decomposer));
  const Decomposer& placed = decomposers_.back();
  users.Broadcast(net::packets::decomposer::PersonalDecomposerCreated(placed));
  util::LogDebug("[Decomposer] {} placed {} at ({}, {}) for {} mesos",
                 placed.owner_id, placed.item_id, placed.x, placed.y,
                 placed.fee);
  return true;
}

bool DecomposerPool::Remove(
    const uint32_t owner_id,
    const net::packets::decomposer::DecomposerLeaveReason reason,
    const UserPool& users) {
  const auto found =
      std::ranges::find(decomposers_, owner_id, &Decomposer::owner_id);
  if (found == decomposers_.end()) {
    return false;
  }
  util::LogDebug("[Decomposer] {} removed, {} mesos earned", owner_id,
                 found->accumulated_income);
  *found = std::move(decomposers_.back());
  decomposers_.pop_back();
  users.Broadcast(
      net::packets::decomposer::DecomposerLeaveField(owner_id, reason));
  return true;
}

void DecomposerPool::AddIncome(const uint32_t owner_id, const int64_t fee) {
  const auto found =
      std::ranges::find(decomposers_, owner_id, &Decomposer::owner_id);
  if (found != decomposers_.end()) {
    found->accumulated_income += fee;
  }
}

void DecomposerPool::SendEnterField(const user::User& user) const {
  for (const Decomposer& decomposer : decomposers_) {
    user.socket().SendPacket(
        net::packets::decomposer::PersonalDecomposerCreated(decomposer));
  }
}

}  // namespace lonems::game::field
