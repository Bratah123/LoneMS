#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_FRIEND_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_FRIEND_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"
#include "world/friends/friend.h"

namespace lonems::net::packets::wvs_context {

// One LP 103 pair (CWvsContext::OnLoadAccountIDOfCharacterFriendResult)
struct FriendAccountId {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
};

// LP 101 41's fields
struct FriendNotifyInfo {
  uint32_t friend_id = 0;
  uint32_t friend_account_id = 0;
  bool in_shop = false;
  int32_t channel_id = 0;
  uint8_t alarm = 0;
  // Empty sends no name
  std::string_view name;
};

// LP 101 24's fields
struct FriendInviteInfo {
  bool is_account = false;
  uint32_t inviter_id = 0;
  uint32_t inviter_account_id = 0;
  std::string_view inviter_name;
  world::friends::FriendInviter inviter;
  world::friends::Friend entry;
};

[[nodiscard]] OutPacket LoadFriendDone(
    std::span<const world::friends::Friend> friends);
[[nodiscard]] OutPacket FriendInvite(const FriendInviteInfo& invite);
[[nodiscard]] OutPacket SetFriendDone(std::string_view name);
// The cases with no body: 26-33, 35 and 48
[[nodiscard]] OutPacket FriendResultCode(world::friends::FriendResult result);
// 34, 38, 40 and 44: the client shows StringPool 959 without a text
[[nodiscard]] OutPacket FriendResultUnknown(
    world::friends::FriendResult result);
[[nodiscard]] OutPacket SetMessengerMode(world::friends::MessengerMode mode);
[[nodiscard]] OutPacket SendSingleFriendInfo(
    const world::friends::Friend& entry);
[[nodiscard]] OutPacket DeleteFriendDone(bool is_account, uint32_t id);
[[nodiscard]] OutPacket FriendNotify(const FriendNotifyInfo& notify);
[[nodiscard]] OutPacket IncMaxCountDone(uint8_t friend_max);
[[nodiscard]] OutPacket FriendRequestDeclined(std::string_view name);
[[nodiscard]] OutPacket LoadAccountIdOfCharacterFriendResult(
    std::span<const FriendAccountId> friends);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_FRIEND_PACKET_H_
