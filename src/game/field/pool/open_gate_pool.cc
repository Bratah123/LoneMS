#include "game/field/pool/open_gate_pool.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/field/open_gate_constants.h"
#include "game/field/field_state.h"
#include "game/field/pool/user_pool.h"
#include "net/packets/field/open_gate_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

bool OpenGatePool::CanCreate(const uint32_t owner_id,
                             const OpenGateSlot slot) const {
  return gates_.size() < constants::kMaxOpenGatesPerField ||
         Find(owner_id, slot) != nullptr;
}

bool OpenGatePool::Create(const OpenGate& gate, const UserPool& users) {
  Remove(gate.owner_id, gate.slot, OpenGateRemoveType::kSilent, users);
  if (gates_.size() >= constants::kMaxOpenGatesPerField) {
    util::LogWarn("[OpenGate] {} gate refused: the field is full",
                  gate.owner_id);
    return false;
  }
  gates_.push_back(gate);
  users.Broadcast(net::packets::open_gate::OpenGateCreated(
      gate, OpenGateEnterType::kAnimated));
  util::LogDebug("[OpenGate] {} opened gate {} at ({}, {}), party {}",
                 gate.owner_id, std::to_underlying(gate.slot), gate.x, gate.y,
                 gate.party_id);
  return true;
}

bool OpenGatePool::Remove(const uint32_t owner_id, const OpenGateSlot slot,
                          const OpenGateRemoveType remove,
                          const UserPool& users) {
  const auto found = std::ranges::find_if(gates_, [&](const OpenGate& gate) {
    return gate.owner_id == owner_id && gate.slot == slot;
  });
  if (found == gates_.end()) {
    return false;
  }
  *found = gates_.back();
  gates_.pop_back();
  users.Broadcast(
      net::packets::open_gate::OpenGateRemoved(owner_id, slot, remove));
  return true;
}

void OpenGatePool::RemoveOwned(const uint32_t owner_id, const UserPool& users) {
  Remove(owner_id, OpenGateSlot::kGate1, OpenGateRemoveType::kSilent, users);
  Remove(owner_id, OpenGateSlot::kGate2, OpenGateRemoveType::kSilent, users);
}

const OpenGate* OpenGatePool::Find(const uint32_t owner_id,
                                   const OpenGateSlot slot) const {
  const auto found = std::ranges::find_if(gates_, [&](const OpenGate& gate) {
    return gate.owner_id == owner_id && gate.slot == slot;
  });
  return found != gates_.end() ? &*found : nullptr;
}

OpenGatePair OpenGatePool::FindPair(const uint32_t owner_id) const {
  return OpenGatePair{.gate1 = Find(owner_id, OpenGateSlot::kGate1),
                      .gate2 = Find(owner_id, OpenGateSlot::kGate2)};
}

std::expected<FieldPoint, std::string_view> OpenGatePool::FindDestination(
    const OpenGateEntry& entry) const {
  const OpenGatePair pair = FindPair(entry.owner_id);
  const OpenGate* source = pair.Get(entry.from);
  const OpenGate* destination = pair.Get(OtherOpenGateSlot(entry.from));
  if (source == nullptr || destination == nullptr) {
    return std::unexpected(std::string_view("the owner has no gate pair here"));
  }
  if (source->x != entry.gate.x || source->y != entry.gate.y) {
    return std::unexpected(std::string_view("not the named gate's position"));
  }
  const bool owner = entry.owner_id == entry.character_id;
  // 0xBA1D92: a gate of another owner needs a party id equal to the user's
  if (!owner && (source->party_id == 0 || source->party_id != entry.party_id)) {
    return std::unexpected(std::string_view("not in the gate's party"));
  }
  // 0xBA201B: the pair of another owner must carry one party id
  if (!owner && source->party_id != destination->party_id) {
    return std::unexpected(std::string_view("the gates name two parties"));
  }
  if (!IsInOpenGateRect(*source, entry.position,
                        constants::kOpenGateEnterSlack)) {
    return std::unexpected(std::string_view("away from the gate"));
  }
  return FieldPoint{.x = destination->x,
                    .y = destination->y - constants::kOpenGateArrivalRise};
}

void OpenGatePool::OnOwnerPartyChanged(const uint32_t owner_id,
                                       const uint32_t party_id,
                                       const UserPool& users) {
  for (OpenGate& gate : gates_) {
    if (gate.owner_id != owner_id || gate.party_id == party_id) {
      continue;
    }
    gate.party_id = party_id;
    users.Broadcast(net::packets::open_gate::OpenGateRemoved(
        owner_id, gate.slot, OpenGateRemoveType::kSilent));
    users.Broadcast(net::packets::open_gate::OpenGateCreated(
        gate, OpenGateEnterType::kStatic));
  }
}

void OpenGatePool::SendEnterField(const user::User& user) const {
  for (const OpenGate& gate : gates_) {
    user.socket().SendPacket(net::packets::open_gate::OpenGateCreated(
        gate, OpenGateEnterType::kStatic));
  }
}

void OpenGatePool::Update(const OpenGateClock::time_point now,
                          const UserPool& users) {
  for (size_t i = gates_.size(); i > 0; --i) {
    const OpenGate& gate = gates_[i - 1];
    if (now >= gate.expires) {
      Remove(gate.owner_id, gate.slot, OpenGateRemoveType::kNotify, users);
    }
  }
}

bool IsInOpenGateRect(const OpenGate& gate, const FieldPoint point,
                      const int32_t slack) {
  return std::abs(point.x - gate.x) <= constants::kOpenGateHalfWidth + slack &&
         std::abs(point.y - gate.y) <= constants::kOpenGateHalfHeight + slack;
}

}  // namespace lonems::game::field
