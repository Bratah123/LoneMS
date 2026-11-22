#ifndef LONEMS_NET_PACKETS_FIELD_DECOMPOSER_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_DECOMPOSER_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::game::field {
struct Decomposer;
}  // namespace lonems::game::field

namespace lonems::net::packets::decomposer {

// CPersonalMapObjectPoolCli::OnDecomposerRemoved 0xBB2830 reasons
enum class DecomposerLeaveReason : int32_t {
  kSilent = 0,
  // StringPool 8532, the owner wandered off
  kOwnerLeft = 1,
  // StringPool 8530
  kTakenDown = 2,
  kRemoved = 3,
};

// LP 858, CPersonalMapObjectPoolCli::OnDecomposerCreated 0xBB2730
[[nodiscard]] OutPacket PersonalDecomposerCreated(
    const game::field::Decomposer& decomposer);
// OnDecomposerRemoved 0xBB2830: a reason but 0 closes the dialogs on it
[[nodiscard]] OutPacket DecomposerLeaveField(uint32_t owner_id,
                                             DecomposerLeaveReason reason);

}  // namespace lonems::net::packets::decomposer

#endif  // LONEMS_NET_PACKETS_FIELD_DECOMPOSER_PACKET_H_
