#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_REWARD_BOX_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_REWARD_BOX_PACKET_H_

#include "game/reward_box/reward_box.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnRewardResult 0x16EE3B0 mode 9 replaces the whole list
[[nodiscard]] OutPacket RewardBoxList(
    const game::reward_box::RewardBox& reward_box);

// Modes 11-15: the received popup, and the client drops the entry
[[nodiscard]] OutPacket RewardReceived(
    const game::reward_box::RewardBoxItem& item);

// Modes 20-24: the failed popup, the entry stays
[[nodiscard]] OutPacket RewardFailed(game::reward_box::RewardBoxType type,
                                     game::reward_box::RewardFailReason reason);

// A request for an entry the server does not have
[[nodiscard]] OutPacket RewardRetry();

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_REWARD_BOX_PACKET_H_
