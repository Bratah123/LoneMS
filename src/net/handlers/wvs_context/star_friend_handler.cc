#include <asio/post.hpp>
#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/friend_packet.h"
#include "net/packets/wvs_context/star_friend_packet.h"
#include "server/channel/channel_server.h"
#include "user/social/user_friends.h"
#include "user/user.h"
#include "util/log.h"
#include "world/channel.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/friends/star_friend.h"

namespace lonems::server {

namespace {

using world::friends::FriendResult;
using world::friends::FriendService;
using world::friends::IsStarFriendName;
using world::friends::StarFriendFlag;
using world::friends::StarFriendFollowTarget;
using world::friends::StarFriendRequest;

// CWvsContext::SetFollowBlock 0x16AC010 sends the check box state, 0 or 1
constexpr uint8_t kFollowBlockLast = 1;

void LogDroppedStarFriend(const uint32_t character_id,
                          const StarFriendRequest type) {
  util::LogDebug("[StarFriend] Dropped CP 338 type {} from character {}.",
                 std::to_underlying(type), character_id);
}

void AnswerFollow(const user::User& user, const FriendResult result) {
  user.socket().SendPacket(net::packets::wvs_context::FriendResultCode(result));
}

[[nodiscard]] bool IsStarFriendFollowField(const int32_t field_id) {
  return game::constants::IsStarPlanetField(field_id) &&
         !game::constants::IsStarPlanetGameField(field_id);
}

void MoveToStarFriend(ChannelServer& server, const uint32_t requester_id,
                      const uint32_t target_id,
                      const std::optional<UserLocation>& location) {
  user::User* user = server.FindUser(requester_id);
  if (user == nullptr || user->state() != user::UserState::kInField ||
      user->field() == nullptr) {
    return;
  }
  if (!location || location->character_id != target_id) {
    AnswerFollow(*user, FriendResult::kStarFriendFollowFailNotFound);
    return;
  }
  const game::field::Field& field = *user->field();
  if (location->instanced || !IsStarFriendFollowField(location->field_id) ||
      (location->channel_id == server.channel().channel_id() &&
       location->field_id == field.field_id() && field.instance() == nullptr)) {
    AnswerFollow(*user, FriendResult::kStarFriendFollowFailArea);
    return;
  }
  if (location->channel_id != server.channel().channel_id()) {
    if (server.TransferChannel(
            *user, location->channel_id, std::chrono::steady_clock::now(),
            location->field_id) != TransferChannelResult::kMigrated) {
      AnswerFollow(*user, FriendResult::kStarFriendFollowFailUnknown);
    }
    return;
  }
  const user::User* target = server.FindUser(target_id);
  if (target == nullptr || target->state() != user::UserState::kInField ||
      target->field() == nullptr) {
    AnswerFollow(*user, FriendResult::kStarFriendFollowFailNotFound);
    return;
  }
  const game::field::Field& target_field = *target->field();
  if (target_field.instance() != nullptr ||
      !IsStarFriendFollowField(target_field.field_id()) ||
      &target_field == &field) {
    AnswerFollow(*user, FriendResult::kStarFriendFollowFailArea);
    return;
  }
  if (user->dead() ||
      !server.field_manager().TransferUser(
          *user,
          game::field::TransferTarget{
              .field_id = target_field.field_id(),
              .instance = game::field::kSharedInstance,
              .portal = 0,
              .spawn_position =
                  game::field::FieldPoint{.x = target->position().x,
                                          .y = target->position().y},
              .revive = false,
              .white_fade_in_out = false,
              .overlap_screen = false},
          game::field::FieldClock::now())) {
    AnswerFollow(*user, FriendResult::kStarFriendFollowFailUnknown);
    return;
  }
  util::LogInfo("[StarFriend] Character {} went to friend {} in field {}.",
                requester_id, target_id, location->field_id);
}

void OnFollowVerdict(
    ChannelServer& server, const uint32_t requester_id,
    const std::expected<StarFriendFollowTarget, FriendResult>& verdict) {
  const user::User* user = server.FindUser(requester_id);
  if (user == nullptr || user->state() != user::UserState::kInField) {
    return;
  }
  if (!verdict) {
    AnswerFollow(*user, verdict.error());
    return;
  }
  server.LocateUser(
      verdict->name, [&server, requester_id, target_id = verdict->character_id](
                         const std::optional<UserLocation>& location) {
        MoveToStarFriend(server, requester_id, target_id, location);
      });
}

// CField::SendTransferToStarFriendRequest 0x79CD30: exclusive, always answered
void OnGoToFriend(ChannelServer& server, user::User& client,
                  net::InPacket& packet, FriendService* friends,
                  const bool budget) {
  std::string name(packet.DecodeStr());
  static_cast<void>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  if (!IsStarFriendName(name)) {
    AnswerFollow(client, FriendResult::kStarFriendFollowFailNotFound);
    return;
  }
  if (friends == nullptr || !budget || client.field() == nullptr ||
      !IsStarFriendFollowField(client.field()->field_id())) {
    AnswerFollow(client, FriendResult::kStarFriendFollowFailUnknown);
    return;
  }
  ChannelServer* channel = &server;
  const uint32_t id = client.character_id();
  if (!friends->FollowStarFriend(
          id, std::move(name),
          [channel,
           id](std::expected<StarFriendFollowTarget, FriendResult> verdict) {
            asio::post(channel->game_context(),
                       [channel, id, verdict = std::move(verdict)] {
                         OnFollowVerdict(*channel, id, verdict);
                       });
          })) {
    AnswerFollow(client, FriendResult::kStarFriendFollowFailUnknown);
  }
}

// The client asks again only after an answer moves its next update time
void OnLoadStarFriendPoint(const user::User& client, net::InPacket& packet,
                           FriendService* friends, const bool budget) {
  static_cast<void>(packet.Decode4());
  const uint32_t friend_id = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  if (friends == nullptr || !budget ||
      !friends->LoadStarFriendPoint(client.character_id(), friend_id)) {
    client.socket().SendPacket(
        net::packets::wvs_context::UpdateStarFriendPointFail(friend_id));
  }
}

template <typename Apply>
void WithStarFriendName(net::InPacket& packet, const uint32_t character_id,
                        const StarFriendRequest type, Apply apply) {
  std::string name(packet.DecodeStr());
  if (packet.failed() || !IsStarFriendName(name)) {
    LogDroppedStarFriend(character_id, type);
    return;
  }
  apply(std::move(name));
}

void OnDeleteStarFriend(net::InPacket& packet, FriendService& friends,
                        const uint32_t character_id,
                        const StarFriendRequest type,
                        const StarFriendFlag flag) {
  std::string name(packet.DecodeStr());
  const uint32_t friend_id = packet.Decode4();
  if (packet.failed() || !IsStarFriendName(name)) {
    LogDroppedStarFriend(character_id, type);
    return;
  }
  friends.DeleteStarFriend(character_id, std::move(name), friend_id, flag);
}

void OnSetStarFriends(net::InPacket& packet, FriendService& friends,
                      const uint32_t character_id) {
  const auto count = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || count < 0 ||
      std::cmp_greater(count, world::friends::kStarFriendMax)) {
    LogDroppedStarFriend(character_id, StarFriendRequest::kSetFriends);
    return;
  }
  std::vector<std::string> names;
  names.reserve(static_cast<size_t>(count));
  for (int32_t i = 0; i < count; ++i) {
    std::string name(packet.DecodeStr());
    if (packet.failed() || !IsStarFriendName(name)) {
      LogDroppedStarFriend(character_id, StarFriendRequest::kSetFriends);
      return;
    }
    names.push_back(std::move(name));
  }
  friends.SetStarFriends(character_id, std::move(names));
}

}  // namespace

// Only type 54 is exclusive, every other type may be dropped
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kStarFriendRequest) {
  const auto type = static_cast<StarFriendRequest>(packet.Decode1());
  if (packet.failed()) {
    return;
  }
  FriendService* friends = server.friend_service();
  const bool budget =
      client.friends().TryFriendRequest(std::chrono::steady_clock::now());
  if (type == StarFriendRequest::kGoToFriend) {
    OnGoToFriend(server, client, packet, friends, budget);
    return;
  }
  const uint32_t id = client.character_id();
  if (type == StarFriendRequest::kLoadFriendPointInfo) {
    OnLoadStarFriendPoint(client, packet, friends, budget);
    return;
  }
  if (friends == nullptr || !budget || client.field() == nullptr) {
    return;
  }
  switch (type) {
    case StarFriendRequest::kLoadFriend:
      friends->LoadStarFriend(id);
      return;
    case StarFriendRequest::kSetFriend:
    case StarFriendRequest::kSetBlackList:
      WithStarFriendName(packet, id, type, [&](std::string name) {
        friends->SetStarFriend(id, std::move(name),
                               type == StarFriendRequest::kSetFriend
                                   ? StarFriendFlag::kFriend
                                   : StarFriendFlag::kBlackList);
      });
      return;
    case StarFriendRequest::kDeleteFriend:
      OnDeleteStarFriend(packet, *friends, id, type, StarFriendFlag::kFriend);
      return;
    case StarFriendRequest::kDeleteBlackList:
      OnDeleteStarFriend(packet, *friends, id, type,
                         StarFriendFlag::kBlackList);
      return;
    case StarFriendRequest::kUpdateOnOffState:
      friends->RefreshStarFriend(id);
      return;
    case StarFriendRequest::kGetLocalList:
      friends->GetLocalStarFriendList(id);
      return;
    case StarFriendRequest::kSetFriends:
      OnSetStarFriends(packet, *friends, id);
      return;
    case StarFriendRequest::kFollowBlock: {
      const uint8_t blocked = packet.Decode1();
      if (packet.failed() || blocked > kFollowBlockLast) {
        LogDroppedStarFriend(id, type);
        return;
      }
      friends->SetStarFriendFollowBlock(id, blocked != 0);
      return;
    }
    case StarFriendRequest::kGoToFriend:
    case StarFriendRequest::kLoadFriendPointInfo:
      return;
  }
  util::LogDebug("[StarFriend] Character {} sent unknown CP 338 type {}.", id,
                 std::to_underlying(type));
}

}  // namespace lonems::server
