#include "net/packets/wvs_context/cube_packet.h"

#include <cstdint>
#include <utility>

#include "game/character/character_data.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket ReturnEffectConfirm(const game::character::CharacterData& data) {
  OutPacket packet(opcode::Server::kReturnEffectConfirm);
  packet.Encode8(static_cast<uint64_t>(data.ReturnEffectEquipSn()));
  data.EncodeReturnEffectInfo(packet);
  return packet;
}

OutPacket ReturnEffectModified(const game::character::CharacterData& data) {
  OutPacket packet(opcode::Server::kReturnEffectModified);
  data.EncodeReturnEffectInfo(packet);
  return packet;
}

void MemorialCubeInfo::Encode(OutPacket& packet) const {
  packet.Encode1(item != nullptr ? 1 : 0);
  if (item == nullptr) {
    return;
  }
  game::item::ItemSlotEquip shown = *item;
  shown.sn = equip_sn;
  game::item::Encode(packet, game::item::ItemSlot(std::move(shown)));
  packet.Encode4(static_cast<uint32_t>(cube_item_id));
  packet.Encode4(static_cast<uint32_t>(equip_position));
}

OutPacket WhiteAddtionalCubeResult(const uint64_t token,
                                   const MemorialCubeInfo& info) {
  OutPacket packet(opcode::Server::kWhiteAddtionalCubeResult);
  packet.Encode8(token);
  info.Encode(packet);
  return packet;
}

OutPacket MemorialCubeResult(const uint64_t token,
                             const MemorialCubeInfo& info) {
  OutPacket packet(opcode::Server::kMemorialCubeResult);
  packet.Encode8(token);
  info.Encode(packet);
  return packet;
}

OutPacket MemorialCubeModified(const MemorialCubeInfo& info) {
  OutPacket packet(opcode::Server::kMemorialCubeModified);
  info.Encode(packet);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
