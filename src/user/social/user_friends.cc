#include "user/social/user_friends.h"

#include <algorithm>
#include <chrono>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/constants/social/friend_constants.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/black_list_packet.h"
#include "net/packets/wvs_context/friend_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/rate_limit.h"
#include "world/friends/friend.h"

namespace lonems::user {

namespace {

namespace wvs_context = net::packets::wvs_context;
using util::TakeRequestBudget;
using wvs_context::BlackListResult;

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

bool UserFriends::BeginBlackListInsert(const std::string_view target_ign) {
  if (black_list_insert_pending_ ||
      util::EqualsIgnoreCase(
          target_ign, user_.character_data().character_stat().character_name) ||
      user_.character_data().records().black_list.size() >=
          game::constants::kMaxBlackList ||
      IsBlackListed(target_ign)) {
    RefuseBlackListRequest();
    return false;
  }
  black_list_insert_pending_ = true;
  return true;
}

void UserFriends::FinishBlackListInsert(const BlackListResult result,
                                        const std::string_view target_ign) {
  black_list_insert_pending_ = false;
  if (!user_.in_field()) {
    return;
  }
  if (result != BlackListResult::kInsertDone) {
    user_.socket().SendPacket(wvs_context::BlackListFailed(result));
    return;
  }
  std::vector<game::character::BlackListTarget>& targets =
      user_.mutable_character_data().mutable_records().black_list;
  if (targets.size() >= game::constants::kMaxBlackList ||
      IsBlackListed(target_ign)) {
    RefuseBlackListRequest();
    return;
  }
  game::character::BlackListTarget& added = targets.emplace_back();
  added.target_ign.assign(target_ign);
  user_.MarkDirty();
  user_.socket().SendPacket(wvs_context::BlackListRequestDone(
      BlackListResult::kInsertDone, added.target_ign.view()));
}

void UserFriends::DeleteBlackList(const std::string_view target_ign) const {
  std::vector<game::character::BlackListTarget>& targets =
      user_.mutable_character_data().mutable_records().black_list;
  const auto found = std::ranges::find_if(
      targets, [target_ign](const game::character::BlackListTarget& target) {
        return util::EqualsIgnoreCase(target.target_ign.view(), target_ign);
      });
  if (found == targets.end()) {
    user_.socket().SendPacket(
        wvs_context::BlackListFailed(BlackListResult::kNotOnList));
    return;
  }
  const game::character::RecordName removed = found->target_ign;
  targets.erase(found);
  user_.MarkDirty();
  user_.socket().SendPacket(wvs_context::BlackListRequestDone(
      BlackListResult::kDeleteDone, removed.view()));
}

void UserFriends::RefuseBlackListRequest() const {
  user_.socket().SendPacket(
      wvs_context::BlackListFailed(BlackListResult::kRequestFailed));
}

bool UserFriends::IsBlackListed(const std::string_view target_ign) const {
  return std::ranges::any_of(
      user_.character_data().records().black_list,
      [target_ign](const game::character::BlackListTarget& target) {
        return util::EqualsIgnoreCase(target.target_ign.view(), target_ign);
      });
}

UserFriends::UserFriends(User& user) : user_(user) {}

}  // namespace lonems::user
