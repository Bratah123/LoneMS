#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_FRIEND_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_FRIEND_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"
#include "world/friends/star_friend.h"

namespace lonems::net::packets::wvs_context {

// LP 102 56 (CStarFriend::Reset 0x1725B80). No point info without a friend
[[nodiscard]] OutPacket LoadStarFriendDone(
    std::span<const world::friends::GhFriend> friends,
    std::span<const world::friends::FriendStarPlanetPointInfo> points);
// LP 102 66 (CStarFriend::Insert 0x1729360): appends, never replaces
[[nodiscard]] OutPacket SendSingleStarFriendInfo(
    const world::friends::GhFriend& entry);
// LP 102 67 (CStarFriend::Remove 0x1723990): name and flag must both match
[[nodiscard]] OutPacket DeleteStarFriendDone(
    std::string_view name, world::friends::StarFriendFlag flag);
// LP 102 69 (CFriendListDlg::OnPacket 0x12BEE20)
[[nodiscard]] OutPacket LocalStarFriendListResult(
    std::span<const world::friends::GhFriend> friends);
// LP 102 70 (CStarFriend::UpdateStarPlanetPoint 0x1725110)
[[nodiscard]] OutPacket UpdateStarFriendPointDone(
    const world::friends::FriendStarPlanetPointInfo& point);
// LP 102 71: only the friend's next update time
[[nodiscard]] OutPacket UpdateStarFriendPointFail(uint32_t friend_id);
// LP 102 77: unlocks CP 235, the window opens from the cached friend
[[nodiscard]] OutPacket LoadStarFriendInfoFail(uint32_t character_id,
                                               std::string_view name);
// LP 101 65 (CWvsContext::OnFriendResult 0x1728380): Notice 980 with name
[[nodiscard]] OutPacket SetStarFriendOffline(std::string_view name);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_FRIEND_PACKET_H_
