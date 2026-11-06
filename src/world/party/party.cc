#include "world/party/party.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "net/packet.h"

namespace lonems::world::party {

void TownPortal::EncodeRaw(net::OutPacket& packet) const {
  packet.Encode4(town_id);
  packet.Encode4(field_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
}

void TownPortal::Encode(net::OutPacket& packet) const {
  packet.Encode4(town_id);
  packet.Encode4(field_id);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode2(static_cast<uint16_t>(x));
  packet.Encode2(static_cast<uint16_t>(y));
}

Party::Party(const uint32_t id, const uint32_t leader_id, const bool appliable,
             std::string name)
    : id_(id),
      leader_id_(leader_id),
      appliable_(appliable),
      name_(std::move(name)) {}

void Party::SetSetting(const bool appliable, const std::string_view name) {
  appliable_ = appliable;
  name_ = name;
}

std::optional<size_t> Party::FindSlot(const uint32_t character_id) const {
  for (size_t slot = 0; slot < slots_.size(); ++slot) {
    const std::optional<PartyMemberState>& member = slots_[slot];
    if (member.has_value() && member->character_id == character_id) {
      return slot;
    }
  }
  return std::nullopt;
}

PartyMemberState* Party::Find(const uint32_t character_id) {
  for (std::optional<PartyMemberState>& member : slots_) {
    if (member.has_value() && member->character_id == character_id) {
      return &*member;
    }
  }
  return nullptr;
}

const PartyMemberState* Party::Find(const uint32_t character_id) const {
  for (const std::optional<PartyMemberState>& member : slots_) {
    if (member.has_value() && member->character_id == character_id) {
      return &*member;
    }
  }
  return nullptr;
}

size_t Party::member_count() const {
  size_t count = 0;
  for (const std::optional<PartyMemberState>& member : slots_) {
    count += member.has_value() ? 1 : 0;
  }
  return count;
}

int32_t Party::average_level() const {
  int32_t total = 0;
  int32_t count = 0;
  for (const std::optional<PartyMemberState>& member : slots_) {
    if (member) {
      total += member->level;
      ++count;
    }
  }
  return count == 0 ? 0 : total / count;
}

std::optional<size_t> Party::Add(PartyMemberState member) {
  for (size_t slot = 0; slot < slots_.size(); ++slot) {
    if (!slots_[slot]) {
      slots_[slot] = std::move(member);
      return slot;
    }
  }
  return std::nullopt;
}

bool Party::Place(const size_t slot, PartyMemberState member) {
  if (slot >= slots_.size() || slots_[slot]) {
    return false;
  }
  slots_[slot] = std::move(member);
  return true;
}

void Party::Remove(const uint32_t character_id) {
  if (const std::optional<size_t> slot = FindSlot(character_id)) {
    slots_[*slot].reset();
  }
}

const PartyMemberState* Party::FirstOnlineExcept(const uint32_t except) const {
  for (const std::optional<PartyMemberState>& member : slots_) {
    if (member && member->character_id != except && member->online()) {
      return &*member;
    }
  }
  return nullptr;
}

PartyMembers Party::MakePartyMembers() const {
  PartyMembers members{
      .party_id = id_, .character_ids = {}, .leader_id = leader_id_};
  for (size_t slot = 0; slot < kMaxPartyMembers; ++slot) {
    const std::optional<PartyMemberState>& member = slots_[slot];
    members.character_ids[slot] = member ? member->character_id : 0;
  }
  return members;
}

std::optional<size_t> PartyMembers::FindSlot(
    const uint32_t character_id) const {
  if (party_id == 0 || character_id == 0) {
    return std::nullopt;
  }
  for (size_t slot = 0; slot < kMaxPartyMembers; ++slot) {
    if (character_ids[slot] == character_id) {
      return slot;
    }
  }
  return std::nullopt;
}

void Party::EncodePartyData(net::OutPacket& packet) const {
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.Encode4(member ? member->character_id : 0);
  }
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.EncodeFixedStr(member ? std::string_view(member->name) : "",
                          kPartyMemberNameSize);
  }
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.Encode4(static_cast<uint32_t>(member ? member->job : 0));
  }
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.Encode4(static_cast<uint32_t>(member ? member->sub_job : 0));
  }
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.Encode4(static_cast<uint32_t>(member ? member->level : 0));
  }
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.Encode4(
        static_cast<uint32_t>(member ? member->channel_id : kOfflineChannelId));
  }
  for (size_t slot = 0; slot < slots_.size(); ++slot) {
    packet.Encode4(kAccountNotShutdown);
  }
  packet.Encode4(leader_id_);
  for (const std::optional<PartyMemberState>& member : slots_) {
    packet.Encode4(member ? member->field_id : kNoFieldId);
  }
  for (const std::optional<PartyMemberState>& member : slots_) {
    (member ? member->town_portal : TownPortal{}).EncodeRaw(packet);
  }
  packet.Encode1(appliable_ ? 1 : 0);
  packet.EncodeStr(name_);
}

}  // namespace lonems::world::party
