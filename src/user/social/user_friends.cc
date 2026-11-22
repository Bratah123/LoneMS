#include "user/social/user_friends.h"

#include <chrono>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/social/friend_constants.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/friend_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/rate_limit.h"
#include "world/friends/friend.h"

namespace lonems::user {

namespace {

using util::TakeRequestBudget;

}  // namespace

bool UserFriends::TryFriendRequest(
    const std::chrono::steady_clock::time_point now) {
  return TakeRequestBudget(
      {.burst = game::constants::kFriendRequestBurst,
       .refill_per_second = game::constants::kFriendRequestRefillPerSecond},
      friend_request_budget_, friend_request_refilled_, now);
}

bool UserFriends::IncFriendMax() const {
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  const int32_t raised =
      int32_t{ex.friend_max} + game::constants::kFriendMaxIncrease;
  if (std::cmp_greater(raised, game::constants::kFriendMaxLimit) ||
      user_.character_data().character_stat().money <
          game::constants::kFriendMaxIncreaseCost ||
      !user_.inventory().IncMoney(
          -int64_t{game::constants::kFriendMaxIncreaseCost}, false)) {
    user_.socket().SendPacket(net::packets::wvs_context::FriendResultUnknown(
        world::friends::FriendResult::kIncMaxCountUnknown));
    return false;
  }
  ex.friend_max = static_cast<uint8_t>(raised);
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::IncMaxCountDone(ex.friend_max));
  return true;
}

UserFriends::UserFriends(User& user) : user_(user) {}

}  // namespace lonems::user
