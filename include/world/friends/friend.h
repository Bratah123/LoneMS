#ifndef LONEMS_WORLD_FRIENDS_FRIEND_H_
#define LONEMS_WORLD_FRIENDS_FRIEND_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "db/friend_repository.h"
#include "game/constants/social/friend_constants.h"
#include "net/packet.h"
#include "world/friends/star_friend.h"

namespace lonems::world::friends {

using game::constants::FriendFlag;

// CP 337 u8 nType, KMST FriendReq_*. 8, 9 and 17 on have no sender
enum class FriendRequest : uint8_t {
  kLoadFriend = 0,
  kSetFriend = 1,
  kAcceptFriend = 2,
  kAcceptAccountFriend = 3,
  kDeleteFriend = 4,
  kDeleteAccountFriend = 5,
  kRefuseFriend = 6,
  kRefuseAccountFriend = 7,
  kIncMaxCount = 10,
  kConvertAccountFriend = 11,
  kModifyFriend = 12,
  kModifyFriendGroup = 13,
  kModifyAccountFriendGroup = 14,
  kSetOffline = 15,
  kSetOnline = 16,
};

// CWvsContext::OnFriendResult 0x1728380, KMST FriendRes_* minus 3 to 44
enum class FriendResult : uint8_t {
  kLoadFriendDone = 21,
  kNotifyChangeFriendInfo = 23,
  kInvite = 24,
  kSetFriendDone = 25,
  kSetFriendFullMe = 26,
  kSetFriendFullOther = 27,
  kSetFriendAlreadySet = 28,
  kSetFriendAlreadyRequested = 29,
  kSetFriendReady = 30,
  kSetFriendCantSelf = 31,
  kSetFriendMaster = 32,
  kSetFriendUnknownUser = 33,
  kSetFriendUnknown = 34,
  kSetFriendRemainCharacterFriend = 35,
  kSetMessengerMode = 36,
  kSendSingleFriendInfo = 37,
  kAcceptFriendUnknown = 38,
  kDeleteFriendDone = 39,
  kDeleteFriendUnknown = 40,
  kNotify = 41,
  kIncMaxCountDone = 43,
  kIncMaxCountUnknown = 44,
  // StringPool 455, a repeat too soon. The client name is not known
  kFriendRequestTooSoon = 48,
  kSetFriendBlockedBehavior = 49,
  // StringPool 12308, GMS only. The client name is not known
  kFriendRequestDeclined = 50,
  kStarFriendSetFriendFullMe = 57,
  kStarFriendBlockedListFull = 58,
  kStarFriendSetFriendAlreadySet = 60,
  kStarFriendSetFriendAlreadyRequested = 61,
  kStarFriendUnknownUser = 62,
  kStarFriendSetFriendUnknown = 63,
  kStarFriendSetFriendMaster = 64,
  kStarFriendSetFriendOffline = 65,
  kStarFriendDeleteFriendUnknown = 68,
  kStarFriendFollowFailArea = 73,
  kStarFriendFollowFailBlocked = 74,
  kStarFriendFollowFailNotFound = 75,
  kStarFriendFollowFailUnknown = 76,
};

// CWvsContext+31140 KMST m_nMessengerMode, the values the senders guard
enum class MessengerMode : uint32_t {
  kOnline = 0,
  kOffline = 1,
};

// GW_Friend, raw 317 bytes (GW_Friend::Decode 0x6B4B50)
struct Friend {
  uint32_t friend_id = 0;
  std::string_view name;
  FriendFlag flag = FriendFlag::kFriend;
  int32_t channel_id = game::constants::kFriendOfflineChannel;
  std::string_view group;
  uint32_t friend_account_id = 0;
  std::string_view nick;
  std::string_view memo;
  bool in_shop = false;

  void Encode(net::OutPacket& packet) const;
};

// One stored entry of a character's list
struct FriendRecord {
  uint32_t friend_id = 0;
  // Character entries keep it for LP 103, the wire carries it on account ones
  uint32_t friend_account_id = 0;
  db::FriendName name;
  bool is_account = false;
  bool converted = false;
  FriendFlag flag = FriendFlag::kFriend;
  int64_t requested_at = 0;
  db::FriendGroup group;
  db::FriendNick nick;
  std::string memo;

  [[nodiscard]] bool is_friend() const {
    return flag == FriendFlag::kFriend || flag == FriendFlag::kAccountFriend;
  }
  [[nodiscard]] bool is_incoming() const {
    return flag == FriendFlag::kRequestReceived ||
           flag == FriendFlag::kAccountRequestReceived;
  }
  [[nodiscard]] bool is_outgoing() const {
    return flag == FriendFlag::kRequestSent ||
           flag == FriendFlag::kAccountRequestSent;
  }
  // The id that names the entry: account id for an account entry
  [[nodiscard]] uint32_t key() const {
    return is_account ? friend_account_id : friend_id;
  }
};

// A character's entries, sorted by (is account, key)
class FriendList {
 public:
  void Reserve(size_t count) { records_.reserve(count); }
  [[nodiscard]] FriendRecord* Find(bool is_account, uint32_t key);
  [[nodiscard]] const FriendRecord* Find(bool is_account, uint32_t key) const;
  [[nodiscard]] FriendRecord* FindByName(std::string_view name);
  void Insert(FriendRecord record);
  void Erase(bool is_account, uint32_t key);
  // CTabFriend::GetNonRequestFriendCount 0x13D6F80 counts every nFlag != 1
  [[nodiscard]] size_t CountNonRequest() const;
  [[nodiscard]] std::vector<FriendRecord>& records() { return records_; }
  [[nodiscard]] const std::vector<FriendRecord>& records() const {
    return records_;
  }

 private:
  std::vector<FriendRecord> records_;
};

enum class FriendPlace : uint8_t {
  kChannel,
  kCashShop,
  // Between a channel and its destination, found by no one
  kInTransit,
};

// Where a friend is, as far as the service knows
struct FriendLocation {
  // The last channel, kept while in the cash shop
  uint8_t channel_id = 0;
  FriendPlace place = FriendPlace::kChannel;

  [[nodiscard]] bool cash_shop() const {
    return place == FriendPlace::kCashShop;
  }
  [[nodiscard]] bool in_transit() const {
    return place == FriendPlace::kInTransit;
  }
};

// What a channel reports when a user enters
struct FriendCharacter {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  std::string name;
  uint8_t channel_id = 0;
  uint8_t friend_max = 0;
  StarFriendPresence star_planet;
};

// LP 101 24's fields of the requester
struct FriendInviter {
  int32_t level = 0;
  int32_t job = 0;
  int32_t sub_job = 0;
};

// Builds the wire struct. A friend is shown online only by the location
[[nodiscard]] Friend MakeFriend(const FriendRecord& record,
                                const std::optional<FriendLocation>& location);

// CField::SendSetFriendMsg 0x79D130 checks a nick only when it is not empty
struct SetFriendRequest {
  std::string name;
  std::string group;
  std::string memo;
  bool is_account = false;
  std::string nick;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CField::SendModifyFriendMsg 0x79D530
struct ModifyFriendRequest {
  bool is_account = false;
  uint32_t friend_id = 0;
  uint32_t friend_account_id = 0;
  std::string nick;
  std::string memo;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CField::SendModifyFriendGroupMsg 0x79D6D0 and the account twin 0x79D7C0
struct ModifyFriendGroupRequest {
  uint32_t id = 0;
  std::string group;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// The u32 of the accept, delete, refuse and convert types
struct FriendIdRequest {
  uint32_t id = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// The character ids a friend chat line goes to
struct FriendChatRecipients {
  std::array<uint32_t, game::constants::kFriendMaxLimit> ids{};
  size_t count = 0;

  void Add(uint32_t id);
  [[nodiscard]] bool Has(uint32_t id) const;
};

// The accepted entries of a list: character entries and account entries
struct FriendIds {
  std::array<uint32_t, game::constants::kFriendMaxLimit> character_ids{};
  size_t character_count = 0;
  std::array<uint32_t, game::constants::kFriendMaxLimit> account_ids{};
  size_t account_count = 0;
};

}  // namespace lonems::world::friends

#endif  // LONEMS_WORLD_FRIENDS_FRIEND_H_
