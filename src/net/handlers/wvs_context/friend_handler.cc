#include <chrono>
#include <cstdint>
#include <string>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/social/user_friends.h"
#include "user/user.h"
#include "util/log.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"

namespace lonems::server {

namespace {

using world::friends::FriendIdRequest;
using world::friends::FriendInviter;
using world::friends::FriendRequest;
using world::friends::FriendService;
using world::friends::MessengerMode;

FriendInviter MakeInviter(const user::User& client) {
  const game::character::CharacterStat& stat =
      client.character_data().character_stat();
  return FriendInviter{
      .level = stat.level, .job = stat.job, .sub_job = stat.sub_job};
}

void LogDropped(const uint32_t character_id, const FriendRequest type) {
  util::LogDebug("[Friend] Dropped CP 337 type {} from character {}.",
                 std::to_underlying(type), character_id);
}

template <typename Apply>
void WithId(net::InPacket& packet, const uint32_t character_id,
            const FriendRequest type, Apply apply) {
  FriendIdRequest request;
  if (request.Decode(packet)) {
    apply(request.id);
  } else {
    LogDropped(character_id, type);
  }
}

void OnModifyGroup(net::InPacket& packet, FriendService& friends,
                   const uint32_t character_id, const bool is_account) {
  world::friends::ModifyFriendGroupRequest request;
  if (request.Decode(packet)) {
    friends.ModifyFriendGroup(character_id, is_account, request.id,
                              std::move(request.group));
  } else {
    LogDropped(character_id, is_account
                                 ? FriendRequest::kModifyAccountFriendGroup
                                 : FriendRequest::kModifyFriendGroup);
  }
}

}  // namespace

// CP 337: no sender is exclusive, so a dropped request locks nothing
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFriendRequest) {
  const auto type = static_cast<FriendRequest>(packet.Decode1());
  FriendService* friends = server.friend_service();
  if (packet.failed() || friends == nullptr || client.field() == nullptr ||
      !client.friends().TryFriendRequest(std::chrono::steady_clock::now())) {
    return;
  }
  const uint32_t id = client.character_id();
  switch (type) {
    case FriendRequest::kLoadFriend:
      friends->LoadFriend(id);
      return;
    case FriendRequest::kSetFriend: {
      world::friends::SetFriendRequest request;
      if (request.Decode(packet)) {
        friends->SetFriend(id, std::move(request), MakeInviter(client));
      } else {
        LogDropped(id, type);
      }
      return;
    }
    case FriendRequest::kAcceptFriend:
    case FriendRequest::kAcceptAccountFriend:
      WithId(packet, id, type, [&](const uint32_t target) {
        friends->AcceptFriend(id, type == FriendRequest::kAcceptAccountFriend,
                              target);
      });
      return;
    case FriendRequest::kDeleteFriend:
    case FriendRequest::kDeleteAccountFriend:
      WithId(packet, id, type, [&](const uint32_t target) {
        friends->DeleteFriend(id, type == FriendRequest::kDeleteAccountFriend,
                              target);
      });
      return;
    case FriendRequest::kRefuseFriend:
    case FriendRequest::kRefuseAccountFriend:
      WithId(packet, id, type, [&](const uint32_t target) {
        friends->RefuseFriend(id, type == FriendRequest::kRefuseAccountFriend,
                              target);
      });
      return;
    case FriendRequest::kIncMaxCount:
      if (packet.remaining() == 0 && client.friends().IncFriendMax()) {
        friends->OnFriendMaxChanged(id,
                                    client.character_data().ex().friend_max);
      }
      return;
    case FriendRequest::kConvertAccountFriend:
      WithId(packet, id, type, [&](const uint32_t target) {
        friends->ConvertAccountFriend(id, target, MakeInviter(client));
      });
      return;
    case FriendRequest::kModifyFriend: {
      world::friends::ModifyFriendRequest request;
      if (request.Decode(packet)) {
        friends->ModifyFriend(id, std::move(request));
      } else {
        LogDropped(id, type);
      }
      return;
    }
    case FriendRequest::kModifyFriendGroup:
      OnModifyGroup(packet, *friends, id, false);
      return;
    case FriendRequest::kModifyAccountFriendGroup:
      OnModifyGroup(packet, *friends, id, true);
      return;
    case FriendRequest::kSetOffline:
      friends->SetMessengerMode(id, MessengerMode::kOffline);
      return;
    case FriendRequest::kSetOnline:
      friends->SetMessengerMode(id, MessengerMode::kOnline);
      return;
  }
  util::LogDebug("[Friend] Character {} sent unknown CP 337 type {}.", id,
                 std::to_underlying(type));
}

// CWvsContext::Update 0x16BCEE0 step: empty, at most one a second
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kLoadAccountIDOfCharacterFriendRequest) {
  FriendService* friends = server.friend_service();
  if (friends != nullptr && client.field() != nullptr &&
      client.friends().TryFriendRequest(std::chrono::steady_clock::now())) {
    friends->LoadAccountIds(client.character_id());
  }
}

}  // namespace lonems::server
