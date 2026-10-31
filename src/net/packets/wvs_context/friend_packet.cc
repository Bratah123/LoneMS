#include "net/packets/wvs_context/friend_packet.h"

#include <cstdint>
#include <span>
#include <string_view>

#include "net/opcodes.h"
#include "net/packet.h"
#include "world/friends/friend.h"

namespace lonems::net::packets::wvs_context {

namespace {

using world::friends::Friend;
using world::friends::FriendResult;

// OnFriendResult 0x1728380 u8 before the text, 0 shows StringPool 959
constexpr uint8_t kFriendResultNoText = 0;

OutPacket MakeResult(const FriendResult result) {
  OutPacket packet(opcode::Server::kFriendResult);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

}  // namespace

OutPacket LoadFriendDone(const std::span<const Friend> friends) {
  OutPacket packet = MakeResult(FriendResult::kLoadFriendDone);
  packet.Encode4(static_cast<uint32_t>(friends.size()));
  for (const Friend& entry : friends) {
    entry.Encode(packet);
  }
  return packet;
}

OutPacket FriendInvite(const FriendInviteInfo& invite) {
  OutPacket packet = MakeResult(FriendResult::kInvite);
  packet.Encode1(invite.is_account ? 1 : 0);
  packet.Encode4(invite.inviter_id);
  packet.Encode4(invite.inviter_account_id);
  packet.EncodeStr(invite.inviter_name);
  packet.Encode4(static_cast<uint32_t>(invite.inviter.level));
  packet.Encode4(static_cast<uint32_t>(invite.inviter.job));
  packet.Encode4(static_cast<uint32_t>(invite.inviter.sub_job));
  invite.entry.Encode(packet);
  return packet;
}

OutPacket SetFriendDone(const std::string_view name) {
  OutPacket packet = MakeResult(FriendResult::kSetFriendDone);
  packet.EncodeStr(name);
  return packet;
}

OutPacket FriendResultCode(const FriendResult result) {
  return MakeResult(result);
}

OutPacket FriendResultUnknown(const FriendResult result) {
  OutPacket packet = MakeResult(result);
  packet.Encode1(kFriendResultNoText);
  return packet;
}

OutPacket SetMessengerMode(const world::friends::MessengerMode mode) {
  OutPacket packet = MakeResult(FriendResult::kSetMessengerMode);
  packet.Encode4(static_cast<uint32_t>(mode));
  return packet;
}

OutPacket SendSingleFriendInfo(const Friend& entry) {
  OutPacket packet = MakeResult(FriendResult::kSendSingleFriendInfo);
  entry.Encode(packet);
  return packet;
}

OutPacket DeleteFriendDone(const bool is_account, const uint32_t id) {
  OutPacket packet = MakeResult(FriendResult::kDeleteFriendDone);
  packet.Encode1(is_account ? 1 : 0);
  packet.Encode4(id);
  return packet;
}

OutPacket FriendNotify(const FriendNotifyInfo& notify) {
  OutPacket packet = MakeResult(FriendResult::kNotify);
  packet.Encode4(notify.friend_id);
  packet.Encode4(notify.friend_account_id);
  packet.Encode1(notify.in_shop ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(notify.channel_id));
  packet.Encode1(notify.name.empty() ? 0 : 1);
  packet.Encode1(notify.alarm);
  if (!notify.name.empty()) {
    packet.EncodeStr(notify.name);
  }
  return packet;
}

OutPacket IncMaxCountDone(const uint8_t friend_max) {
  OutPacket packet = MakeResult(FriendResult::kIncMaxCountDone);
  packet.Encode1(friend_max);
  return packet;
}

OutPacket FriendRequestDeclined(const std::string_view name) {
  OutPacket packet = MakeResult(FriendResult::kFriendRequestDeclined);
  packet.EncodeStr(name);
  return packet;
}

OutPacket LoadAccountIdOfCharacterFriendResult(
    const std::span<const FriendAccountId> friends) {
  OutPacket packet(opcode::Server::kLoadAccountIDOfCharacterFriendResult);
  packet.Encode4(static_cast<uint32_t>(friends.size()));
  for (const FriendAccountId& entry : friends) {
    packet.Encode4(entry.character_id);
    packet.Encode4(entry.account_id);
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
