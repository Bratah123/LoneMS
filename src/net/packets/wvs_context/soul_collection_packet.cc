#include "net/packets/wvs_context/soul_collection_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

OutPacket ChangeSoulCollectionResult(const int32_t page,
                                     const int32_t set_soul) {
  OutPacket packet(opcode::Server::kChangeSoulCollectionResult);
  packet.Encode4(static_cast<uint32_t>(page));
  packet.Encode4(static_cast<uint32_t>(set_soul));
  return packet;
}

OutPacket SelectSoulCollectionResult() {
  return OutPacket(opcode::Server::kSelectSoulCollectionResult);
}

}  // namespace lonems::net::packets::wvs_context
