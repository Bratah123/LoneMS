#include "world/friends/star_friend.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include "game/constants/social/friend_constants.h"
#include "net/packet.h"
#include "util/ascii.h"
#include "util/time.h"

namespace lonems::world::friends {

namespace {

// GH_Friend::Decode 0x6B4B70: sFriendName is char[13] with its NUL
constexpr size_t kGhFriendNameFieldSize =
    game::constants::kFriendNameMaxLength + 1;

}  // namespace

void FriendStarPlanetPointInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(friend_id);
  packet.Encode4(static_cast<uint32_t>(point.star_point));
  for (const int32_t max_point : point.max_point) {
    packet.Encode4(static_cast<uint32_t>(max_point));
  }
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(next_update_time)));
}

void GhFriend::Encode(net::OutPacket& packet) const {
  packet.Encode4(hub_id);
  packet.EncodeFixedStr(name, kGhFriendNameFieldSize);
  packet.Encode4(friend_id);
  packet.Encode4(friend_account_id);
  packet.Encode1(std::to_underlying(flag));
  packet.Encode4(static_cast<uint32_t>(channel_id));
  packet.Encode1(online ? 1 : 0);
}

StarFriendRecord* StarFriendList::Find(const uint32_t friend_id) {
  const auto found =
      std::ranges::find(records_, friend_id, &StarFriendRecord::friend_id);
  return found == records_.end() ? nullptr : &*found;
}

const StarFriendRecord* StarFriendList::Find(const uint32_t friend_id) const {
  const auto found =
      std::ranges::find(records_, friend_id, &StarFriendRecord::friend_id);
  return found == records_.end() ? nullptr : &*found;
}

const StarFriendRecord* StarFriendList::FindByName(
    const std::string_view name) const {
  const auto found =
      std::ranges::find_if(records_, [name](const StarFriendRecord& record) {
        return util::EqualsIgnoreCase(record.name.view(), name);
      });
  return found == records_.end() ? nullptr : &*found;
}

void StarFriendList::Insert(const StarFriendRecord& record) {
  if (StarFriendRecord* found = Find(record.friend_id)) {
    *found = record;
    return;
  }
  records_.push_back(record);
}

void StarFriendList::Erase(const uint32_t friend_id) {
  std::erase_if(records_, [friend_id](const StarFriendRecord& record) {
    return record.friend_id == friend_id;
  });
}

size_t StarFriendList::Count(const StarFriendFlag flag) const {
  return static_cast<size_t>(
      std::ranges::count(records_, flag, &StarFriendRecord::flag));
}

}  // namespace lonems::world::friends
