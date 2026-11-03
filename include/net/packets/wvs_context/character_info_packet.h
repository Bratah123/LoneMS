#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_CHARACTER_INFO_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_CHARACTER_INFO_PACKET_H_

#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"
#include "net/packet.h"

namespace lonems::net::packets::character_info {

// CWvsContext::SendCharacterInfoRequest 0x17067B0 (CP 235)
struct CharacterInfoRequest {
  uint32_t update_time = 0;
  uint32_t character_id = 0;
  // Caller argument 3, echoed into CUIUserInfo::SetPetInfo. -1 is none
  int8_t forced_pet_index = 0;
  // Caller argument 4, echoed into CUIUserInfo::SetState (CUIUserInfo+4708)
  uint8_t ui_state = 0;
  // CWvsContext::GetPhoto for the character id found nothing
  bool photo_missing = false;
  // is_starplanet_field 0x6A0A80 of the requester's field: a Star Planet field
  bool star_planet_field = false;
  // Caller argument 5: the Star Planet friend list asks by name
  bool has_name = false;
  // Views the InPacket: use it only inside the handler
  std::string_view name;

  void Decode(InPacket& packet);
};

// CWvsContext::OnCharacterInfo 0x17071B0 (LP 92). An empty name is none
[[nodiscard]] OutPacket CharacterInfo(
    const game::character::CharacterData& character, uint32_t account_id,
    std::string_view guild_name, std::string_view alliance_name,
    const CharacterInfoRequest& request);

}  // namespace lonems::net::packets::character_info

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_CHARACTER_INFO_PACKET_H_
