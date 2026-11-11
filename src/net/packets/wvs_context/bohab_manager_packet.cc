#include "net/packets/wvs_context/bohab_manager_packet.h"

#include <cstdint>

#include "game/character/character_data.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

// 0x16D842E: nonzero decodes a CharacterData, 0 skips to SetExclRequestSent
constexpr uint8_t kBohabManagerSuccess = 1;
constexpr uint8_t kBohabManagerFail = 0;

}  // namespace

OutPacket BohabManagerCharacterDataResult(
    const game::character::CharacterData& character) {
  OutPacket packet(opcode::Server::kBohabManagerCharacterDataResult);
  packet.Encode1(kBohabManagerSuccess);
  character.Encode(packet, game::character::dbchar::kCoreAura);
  return packet;
}

OutPacket BohabManagerCharacterDataFailed() {
  OutPacket packet(opcode::Server::kBohabManagerCharacterDataResult);
  packet.Encode1(kBohabManagerFail);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
