#ifndef LONEMS_NET_PACKETS_TRUNK_DLG_TRUNK_PACKET_H_
#define LONEMS_NET_PACKETS_TRUNK_DLG_TRUNK_PACKET_H_

#include <cstdint>

#include "game/constants/item/trunk_constants.h"
#include "net/packet.h"
#include "world/trunk/trunk.h"

namespace lonems::net::packets::trunk_dlg {

// CTrunkDlg::SetTrunkDlg 0xDA2D80. Never while a CTrunkDlg is open
[[nodiscard]] OutPacket OpenTrunkDlg(int32_t npc_template_id,
                                     const world::trunk::Trunk& trunk);

// A success with the bits it changed. Answers one request, never more
[[nodiscard]] OutPacket TrunkItems(game::constants::TrunkResult result,
                                   const world::trunk::Trunk& trunk,
                                   uint64_t flags);

// A refusal: every result CTrunkDlg::OnPacket 0xDA2E90 reads no body for
[[nodiscard]] OutPacket TrunkRefused(game::constants::TrunkResult result);

}  // namespace lonems::net::packets::trunk_dlg

#endif  // LONEMS_NET_PACKETS_TRUNK_DLG_TRUNK_PACKET_H_
