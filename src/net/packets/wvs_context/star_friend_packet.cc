#include "net/packets/wvs_context/star_friend_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"
#include "world/friends/friend.h"
#include "world/friends/star_friend.h"

namespace lonems::net::packets::wvs_context {

namespace {

using world::friends::FriendResult;
using world::friends::FriendStarPlanetPointInfo;
using world::friends::GhFriend;
using world::friends::StarFriendResult;

OutPacket MakeStarFriendResult(const StarFriendResult result) {
  OutPacket packet(opcode::Server::kStarFriendResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

void EncodeGhFriends(OutPacket& packet, const std::span<const GhFriend> list) {
  packet.Encode4(static_cast<uint32_t>(list.size()));
  for (const GhFriend& entry : list) {
    entry.Encode(packet);
  }
}

}  // namespace

OutPacket LoadStarFriendDone(
    const std::span<const GhFriend> friends,
    const std::span<const FriendStarPlanetPointInfo> points) {
  OutPacket packet = MakeStarFriendResult(StarFriendResult::kLoadFriendDone);
  EncodeGhFriends(packet, friends);
  if (friends.empty()) {
    return packet;
  }
  packet.Encode4(static_cast<uint32_t>(points.size()));
  for (const FriendStarPlanetPointInfo& point : points) {
    point.Encode(packet);
  }
  return packet;
}

OutPacket SendSingleStarFriendInfo(const GhFriend& entry) {
  OutPacket packet =
      MakeStarFriendResult(StarFriendResult::kSendSingleFriendInfo);
  entry.Encode(packet);
  return packet;
}

OutPacket DeleteStarFriendDone(const std::string_view name,
                               const world::friends::StarFriendFlag flag) {
  OutPacket packet = MakeStarFriendResult(StarFriendResult::kDeleteFriendDone);
  packet.EncodeStr(name);
  packet.Encode1(std::to_underlying(flag));
  return packet;
}

OutPacket LocalStarFriendListResult(const std::span<const GhFriend> friends) {
  OutPacket packet =
      MakeStarFriendResult(StarFriendResult::kLocalFriendListResult);
  EncodeGhFriends(packet, friends);
  return packet;
}

OutPacket UpdateStarFriendPointDone(const FriendStarPlanetPointInfo& point) {
  OutPacket packet =
      MakeStarFriendResult(StarFriendResult::kUpdateFriendPointDone);
  packet.Encode4(point.friend_id);
  point.Encode(packet);
  return packet;
}

OutPacket UpdateStarFriendPointFail(const uint32_t friend_id) {
  OutPacket packet =
      MakeStarFriendResult(StarFriendResult::kUpdateFriendPointFail);
  packet.Encode4(friend_id);
  return packet;
}

OutPacket LoadStarFriendInfoFail(const uint32_t character_id,
                                 const std::string_view name) {
  OutPacket packet =
      MakeStarFriendResult(StarFriendResult::kLoadFriendInfoFail);
  packet.Encode4(character_id);
  packet.EncodeStr(name);
  return packet;
}

OutPacket SetStarFriendOffline(const std::string_view name) {
  OutPacket packet(opcode::Server::kFriendResult);
  packet.Encode1(std::to_underlying(FriendResult::kStarFriendSetFriendOffline));
  packet.EncodeStr(name);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
