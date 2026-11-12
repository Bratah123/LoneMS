#include "net/packets/fox_man/fox_man_packet.h"

#include <cstdint>
#include <span>

#include "game/companion/companion.h"
#include "game/constants/job/kanna_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::fox_man {

OutPacket FoxManEnterField(const uint32_t character_id,
                           const game::companion::Companion& fox_man,
                           const FoxManLook& look) {
  OutPacket packet(opcode::Server::kFoxManEnterField);
  packet.Encode4(character_id);
  packet.Encode2(look.type);
  packet.Encode2(static_cast<uint16_t>(fox_man.x));
  packet.Encode2(static_cast<uint16_t>(fox_man.y));
  packet.Encode1(fox_man.move_action);
  packet.Encode2(fox_man.foothold);
  packet.Encode1(look.upgraded ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(look.fan_item_id));
  return packet;
}

OutPacket FoxManMove(const uint32_t character_id,
                     const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kFoxManMove);
  packet.Encode4(character_id);
  packet.EncodeBuffer(raw_path);
  return packet;
}

OutPacket FoxManExclResult(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kFoxManExclResult);
  packet.Encode4(character_id);
  return packet;
}

OutPacket FoxManShowChangeEffect(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kFoxManShowChangeEffect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket FoxManModified(const uint32_t character_id, const int32_t fan_item_id,
                         const bool for_owner) {
  OutPacket packet(opcode::Server::kFoxManModified);
  packet.Encode4(character_id);
  packet.Encode1(game::constants::kFoxManModifiedFan);
  packet.Encode4(static_cast<uint32_t>(fan_item_id));
  if (for_owner) {
    packet.Encode1(game::constants::kFoxManModifiedKeepExclRequest);
  }
  return packet;
}

OutPacket FoxManLeaveField(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kFoxManLeaveField);
  packet.Encode4(character_id);
  return packet;
}

}  // namespace lonems::net::packets::fox_man
