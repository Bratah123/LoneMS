#ifndef LONEMS_WORLD_PARTY_PARTY_H_
#define LONEMS_WORLD_PARTY_PARTY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "net/packet.h"
#include "util/fixed_string.h"

namespace lonems::world::party {

// PARTYMEMBER holds six slots (CWvsContext::GetPartyMemberNumber)
inline constexpr size_t kMaxPartyMembers = 6;
// PARTYMEMBER asCharacterName is a 13-byte buffer per slot
inline constexpr size_t kPartyMemberNameSize = 13;
// CPartyList::CMemberView::DrawItem 0x12C0330 draws -2 as offline
inline constexpr int32_t kOfflineChannelId = -2;
// CTabMyParty::ResetInfo 0x1134860: online unless -2. -1 matches no channel
inline constexpr int32_t kCashShopChannelId = -1;
// CField::OnTownPortalChanged 0x791800 treats 999999999 as no field
inline constexpr uint32_t kNoFieldId = 999999999;
// abAccountShutdown (KMST shutdown law). GMS has no shutdown system
inline constexpr uint32_t kAccountNotShutdown = 0;
// Server cap on CP 322 party names, longer names are refused
inline constexpr size_t kMaxPartyNameLength = 64;

// PARTYDATA::TOWNPORTAL::Set 0x165BD10: the member's Mystic Door
struct TownPortal {
  uint32_t town_id = kNoFieldId;
  uint32_t field_id = kNoFieldId;
  int32_t skill_id = 0;
  int32_t x = 0;
  int32_t y = 0;

  // PARTYDATA aTownPortal keeps x and y as i32
  void EncodeRaw(net::OutPacket& packet) const;
  // LP 93 16 and 81 send x and y as i16
  void Encode(net::OutPacket& packet) const;
};

// What a party knows about one member, kept by the PartyService
struct PartyMemberState {
  uint32_t character_id = 0;
  std::string name;
  int32_t job = 0;
  int32_t sub_job = 0;
  int32_t level = 0;
  int32_t channel_id = kOfflineChannelId;
  uint32_t field_id = kNoFieldId;
  TownPortal town_portal;

  [[nodiscard]] bool online() const { return channel_id != kOfflineChannelId; }
};

// The character id in each party slot (0 = empty), in the PARTYDATA order
// CUserLocal::FindParty 0x1531470 turns into bits. Party id 0 = no party
struct PartyMembers {
  uint32_t party_id = 0;
  std::array<uint32_t, kMaxPartyMembers> character_ids{};
  uint32_t leader_id = 0;

  [[nodiscard]] std::optional<size_t> FindSlot(uint32_t character_id) const;
};

// A snapshot of a character a channel reports to the PartyService
struct PartyCharacter {
  uint32_t character_id = 0;
  std::string name;
  int32_t job = 0;
  int32_t sub_job = 0;
  int32_t level = 0;
  uint8_t channel_id = 0;
  uint32_t field_id = kNoFieldId;
  bool cash_shop = false;

  [[nodiscard]] int32_t party_channel_id() const {
    return cash_shop ? kCashShopChannelId : channel_id;
  }
};

// Server live object for one party (client PARTYDATA is its snapshot)
class Party {
 public:
  Party(uint32_t id, uint32_t leader_id, bool appliable, std::string name);

  [[nodiscard]] uint32_t id() const { return id_; }
  [[nodiscard]] uint32_t leader_id() const { return leader_id_; }
  void set_leader_id(uint32_t leader_id) { leader_id_ = leader_id; }
  [[nodiscard]] bool appliable() const { return appliable_; }
  [[nodiscard]] const std::string& name() const { return name_; }
  void SetSetting(bool appliable, std::string_view name);

  [[nodiscard]] const std::array<std::optional<PartyMemberState>,
                                 kMaxPartyMembers>&
  slots() const {
    return slots_;
  }
  [[nodiscard]] std::optional<size_t> FindSlot(uint32_t character_id) const;
  [[nodiscard]] PartyMemberState* Find(uint32_t character_id);
  [[nodiscard]] const PartyMemberState* Find(uint32_t character_id) const;
  [[nodiscard]] size_t member_count() const;
  [[nodiscard]] bool full() const { return member_count() == kMaxPartyMembers; }
  [[nodiscard]] bool empty() const { return member_count() == 0; }
  [[nodiscard]] int32_t average_level() const;

  // The first free slot, or nullopt when full
  std::optional<size_t> Add(PartyMemberState member);
  // Into a given slot, for a party loaded from the database
  bool Place(size_t slot, PartyMemberState member);
  void Remove(uint32_t character_id);
  // The first online member other than except, in slot order
  [[nodiscard]] const PartyMemberState* FirstOnlineExcept(
      uint32_t except) const;
  [[nodiscard]] PartyMembers MakePartyMembers() const;

  // PARTYDATA::Decode 0x6C9F30
  void EncodePartyData(net::OutPacket& packet) const;

 private:
  uint32_t id_;
  uint32_t leader_id_;
  bool appliable_;
  std::string name_;
  std::array<std::optional<PartyMemberState>, kMaxPartyMembers> slots_{};
};

}  // namespace lonems::world::party

#endif  // LONEMS_WORLD_PARTY_PARTY_H_
