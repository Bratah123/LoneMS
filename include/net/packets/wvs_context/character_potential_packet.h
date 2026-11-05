#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_CHARACTER_POTENTIAL_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_CHARACTER_POTENTIAL_PACKET_H_

#include <cstdint>

#include "game/character/character_records.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnCharacterPotentialSet 0x16D66E0 for one line
[[nodiscard]] OutPacket CharacterPotentialSet(
    const game::character::CharacterPotentialSkill& line, bool excl_unlock,
    bool update_passive);

// CWvsContext::OnCharacterPotentialSet 0x16D66E0, the unlock alone
[[nodiscard]] OutPacket CharacterPotentialSetUnlock();

// CWvsContext::OnCharacterPotentialReset 0x16D6800 nType
enum class CharacterPotentialResetType : uint8_t {
  kByPos = 0,
  kBySkill = 1,
  kAll = 2,
};

// CWvsContext::OnCharacterPotentialReset 0x16D6800 for every line
[[nodiscard]] OutPacket CharacterPotentialResetAll();

// CWvsContext::OnCharacterPotentialReset 0x16D6800 for one key
[[nodiscard]] OutPacket CharacterPotentialResetByPos(uint8_t pos);

// CWvsContext::OnCharacterHonorExp 0x16D6900
[[nodiscard]] OutPacket CharacterHonorExp(int32_t honor_exp);

// CWvsContext::OnCharacterHonorGift 0x16A9C80 nType. Names are descriptive
enum class CharacterHonorGiftType : uint32_t {
  // StringPool 10599 "%s x%d received." with GetBundleItem(2702000)
  kReceived = 0,
  // StringPool 10598, the Use tab could not hold the Circulator
  kUseTabFull = 4,
};

// CWvsContext::OnCharacterHonorGift 0x16A9C80
[[nodiscard]] OutPacket CharacterHonorGift(CharacterHonorGiftType type,
                                           int32_t count);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_CHARACTER_POTENTIAL_PACKET_H_
