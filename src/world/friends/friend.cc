#include "world/friends/friend.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/constants/social/friend_constants.h"
#include "net/packet.h"
#include "util/ascii.h"

namespace lonems::world::friends {

namespace {

namespace constants = game::constants;

// GW_Friend::Decode 0x6B4B50: each char array holds its text and a NUL
constexpr size_t kNameFieldSize = constants::kFriendNameMaxLength + 1;
constexpr size_t kGroupFieldSize = constants::kFriendGroupMaxLength + 1;
constexpr size_t kNickFieldSize = constants::kFriendNickMaxLength + 1;
constexpr size_t kMemoFieldSize = constants::kFriendMemoMaxLength + 1;

auto Order(const FriendRecord& record) {
  return std::tuple(record.is_account, record.key());
}

template <typename Records>
auto LowerBound(Records& records, const bool is_account, const uint32_t key) {
  return std::ranges::lower_bound(records, std::tuple(is_account, key), {},
                                  Order);
}

}  // namespace

void Friend::Encode(net::OutPacket& packet) const {
  packet.Encode4(friend_id);
  packet.EncodeFixedStr(name, kNameFieldSize);
  packet.Encode1(static_cast<uint8_t>(flag));
  packet.Encode4(static_cast<uint32_t>(channel_id));
  packet.EncodeFixedStr(group, kGroupFieldSize);
  packet.Encode1(constants::kFriendNotMobile);
  packet.Encode4(friend_account_id);
  packet.EncodeFixedStr(nick, kNickFieldSize);
  packet.EncodeFixedStr(memo, kMemoFieldSize);
  packet.Encode4(in_shop ? 1 : 0);
}

FriendRecord* FriendList::Find(const bool is_account, const uint32_t key) {
  const auto found = LowerBound(records_, is_account, key);
  return found != records_.end() && Order(*found) == std::tuple(is_account, key)
             ? &*found
             : nullptr;
}

const FriendRecord* FriendList::Find(const bool is_account,
                                     const uint32_t key) const {
  const auto found = LowerBound(records_, is_account, key);
  return found != records_.end() && Order(*found) == std::tuple(is_account, key)
             ? &*found
             : nullptr;
}

FriendRecord* FriendList::FindByName(const std::string_view name) {
  const auto found =
      std::ranges::find_if(records_, [name](const FriendRecord& record) {
        return util::EqualsIgnoreCase(record.name.view(), name);
      });
  return found == records_.end() ? nullptr : &*found;
}

void FriendList::Insert(FriendRecord record) {
  const auto found = LowerBound(records_, record.is_account, record.key());
  if (found != records_.end() && Order(*found) == Order(record)) {
    *found = std::move(record);
    return;
  }
  records_.insert(found, std::move(record));
}

void FriendList::Erase(const bool is_account, const uint32_t key) {
  const auto found = LowerBound(records_, is_account, key);
  if (found != records_.end() && Order(*found) == std::tuple(is_account, key)) {
    records_.erase(found);
  }
}

size_t FriendList::CountNonRequest() const {
  return static_cast<size_t>(
      std::ranges::count_if(records_, [](const FriendRecord& record) {
        return record.flag != FriendFlag::kRequestReceived;
      }));
}

Friend MakeFriend(const FriendRecord& record,
                  const std::optional<FriendLocation>& location) {
  const bool shown_online = location.has_value() && record.is_friend();
  return Friend{
      .friend_id = record.friend_id,
      .name = record.name.view(),
      .flag = record.flag,
      .channel_id = shown_online ? int32_t{location->channel_id}
                                 : constants::kFriendOfflineChannel,
      .group = record.group.view(),
      .friend_account_id = record.is_account ? record.friend_account_id : 0,
      .nick = record.is_account ? record.nick.view() : std::string_view{},
      .memo = record.memo,
      .in_shop = shown_online && location->cash_shop()};
}

bool SetFriendRequest::Decode(net::InPacket& packet) {
  name = packet.DecodeStr();
  group = packet.DecodeStr();
  memo = packet.DecodeStr();
  is_account = packet.Decode1() != 0;
  if (is_account) {
    nick = packet.DecodeStr();
  }
  return !packet.failed() && packet.remaining() == 0 && !name.empty() &&
         name.size() <= constants::kFriendNameMaxLength &&
         group.size() <= constants::kFriendGroupMaxLength &&
         memo.size() <= constants::kFriendMemoMaxLength &&
         nick.size() <= constants::kFriendNickMaxLength;
}

bool ModifyFriendRequest::Decode(net::InPacket& packet) {
  is_account = packet.Decode1() != 0;
  friend_id = packet.Decode4();
  friend_account_id = packet.Decode4();
  nick = packet.DecodeStr();
  memo = packet.DecodeStr();
  return !packet.failed() && packet.remaining() == 0 &&
         memo.size() <= constants::kFriendMemoMaxLength &&
         (!is_account ||
          (!nick.empty() && nick.size() <= constants::kFriendNickMaxLength));
}

bool ModifyFriendGroupRequest::Decode(net::InPacket& packet) {
  id = packet.Decode4();
  group = packet.DecodeStr();
  return !packet.failed() && packet.remaining() == 0 && !group.empty() &&
         group.size() <= constants::kFriendGroupMaxLength;
}

bool FriendIdRequest::Decode(net::InPacket& packet) {
  id = packet.Decode4();
  return !packet.failed() && packet.remaining() == 0;
}

void FriendChatRecipients::Add(const uint32_t id) {
  if (count < ids.size()) {
    ids[count] = id;
    ++count;
  }
}

bool FriendChatRecipients::Has(const uint32_t id) const {
  return std::ranges::contains(ids | std::views::take(count), id);
}

}  // namespace lonems::world::friends
