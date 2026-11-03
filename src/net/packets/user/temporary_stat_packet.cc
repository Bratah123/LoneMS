#include "net/packets/user/temporary_stat_packet.h"

#include <cstdint>

#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user_remote {

namespace {

// CUserRemote::OnSetTemporaryStat 0x1568E20: u16 delay after DecodeForRemote
constexpr uint16_t kRemoteTemporaryStatSetDelay = 0;

}  // namespace

OutPacket UserTemporaryStatSet(const uint32_t character_id,
                               const game::stat::SecondaryStat& secondary_stat,
                               const game::stat::TemporaryStats& temporary) {
  OutPacket packet(opcode::Server::kUserTemporaryStatSet);
  packet.Encode4(character_id);
  secondary_stat.EncodeForRemote(packet, temporary);
  packet.Encode2(kRemoteTemporaryStatSetDelay);
  return packet;
}

OutPacket UserTemporaryStatReset(
    const uint32_t character_id,
    const game::stat::CharacterTemporaryStatFlag& flag) {
  OutPacket packet(opcode::Server::kUserTemporaryStatReset);
  packet.Encode4(character_id);
  flag.Encode(packet);
  game::stat::EncodeTemporaryStatResetTrailer(packet, flag);
  return packet;
}

}  // namespace lonems::net::packets::user_remote
