#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_CUBE_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_CUBE_PACKET_H_

#include <cstdint>

#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::game::character {
class CharacterData;
}

namespace lonems::net::packets::wvs_context {

[[nodiscard]] OutPacket ReturnEffectConfirm(
    const game::character::CharacterData& data);
[[nodiscard]] OutPacket ReturnEffectModified(
    const game::character::CharacterData& data);

// MemorialCubeInfo::Decode 0x6C3490. No item clears the pending result
struct MemorialCubeInfo {
  const game::item::ItemSlotEquip* item = nullptr;
  // OnWhiteAddtionalCubeResult 0x16AA340 compares it with the equip's serial
  int64_t equip_sn = 0;
  int32_t cube_item_id = 0;
  int32_t equip_position = 0;

  void Encode(OutPacket& packet) const;
};

// LP 255 CWvsContext::OnWhiteAddtionalCubeResult 0x16AA340, the Black Cube
[[nodiscard]] OutPacket WhiteAddtionalCubeResult(uint64_t token,
                                                 const MemorialCubeInfo& info);

// LP 256 CWvsContext::OnMemorialCubeResult 0x16A9E50
[[nodiscard]] OutPacket MemorialCubeResult(uint64_t token,
                                           const MemorialCubeInfo& info);

// LP 257 CWvsContext::OnMemorialCubeModified 0x166F130
[[nodiscard]] OutPacket MemorialCubeModified(const MemorialCubeInfo& info);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_CUBE_PACKET_H_
