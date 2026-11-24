#include "net/packets/wvs_context/black_list_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_records.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

OutPacket MakeResult(const BlackListResult result) {
  OutPacket packet(opcode::Server::kBlackList);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

}  // namespace

OutPacket BlackListLoadDone(
    const std::span<const game::character::BlackListTarget> targets) {
  OutPacket packet = MakeResult(BlackListResult::kLoadDone);
  packet.Encode2(static_cast<uint16_t>(targets.size()));
  for (const game::character::BlackListTarget& target : targets) {
    packet.EncodeStr(target.target_ign.view());
  }
  return packet;
}

OutPacket BlackListRequestDone(const BlackListResult result,
                               const std::string_view target_ign) {
  OutPacket packet = MakeResult(result);
  packet.EncodeStr(target_ign);
  return packet;
}

OutPacket BlackListFailed(const BlackListResult result) {
  return MakeResult(result);
}

}  // namespace lonems::net::packets::wvs_context
