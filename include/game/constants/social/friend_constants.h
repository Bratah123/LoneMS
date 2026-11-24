#ifndef LONEMS_GAME_CONSTANTS_SOCIAL_FRIEND_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SOCIAL_FRIEND_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// GW_Friend+17 nFlag: is_online 0x1722770, IsAccountFriend 0x781250
enum class FriendFlag : uint8_t {
  kFriend = 0,
  kRequestReceived = 1,
  kRequestSent = 2,
  kUnknownFriendFlag3 = 3,
  kUnknownFriendFlag4 = 4,
  kAccountRequestSent = 5,
  kAccountRequestReceived = 6,
  kAccountFriend = 7,
  kUnknownFriendFlag8 = 8,
};

// CTabFriend::OnSendIncMax 0x13DCF30 -> CharacterData+2635 and case 43's text
inline constexpr uint8_t kFriendMaxIncrease = 5;
inline constexpr int32_t kFriendMaxIncreaseCost = 50'000;
inline constexpr uint8_t kFriendMaxLimit = 100;
// StringPool 7551, the group a group delete moves its members to
inline constexpr std::string_view kDefaultFriendGroup = "Default Group";
// is_online 0x1722770 needs GW_Friend+18 at 0 or more
inline constexpr int32_t kFriendOfflineChannel = -1;
// GW_Friend+39, no mobile client exists for v162
inline constexpr uint8_t kFriendNotMobile = 0;
// OnFriendResult 0x1728380 case 41: nonzero raises the user alarms
inline constexpr uint8_t kFriendNotifyAlarm = 1;
inline constexpr uint8_t kFriendNotifyNoAlarm = 0;
// GW_Friend::Decode 0x6B4B50: the char arrays, each with its NUL
inline constexpr size_t kFriendNameMaxLength = 12;
inline constexpr size_t kFriendGroupMaxLength = 16;
inline constexpr size_t kFriendNickMaxLength = 12;
inline constexpr size_t kFriendMemoMaxLength = 255;

// CTabBlackList::OnAddRequest 0x13E6450 checks no size, so the server caps it
inline constexpr size_t kMaxBlackList = 100;

// Capacity of a new character
inline constexpr uint8_t kDefaultFriendMax = 30;
// Requests a character may hold unanswered
inline constexpr uint32_t kMaxIncomingFriendRequests = 100;
// A list never holds more: every capped entry plus every capped request
inline constexpr size_t kMaxFriendEntries =
    size_t{kFriendMaxLimit} + kMaxIncomingFriendRequests;
// An unanswered request is cancelled, as long as the client's invite fade
inline constexpr std::chrono::seconds kFriendRequestTimeout{180};
inline constexpr std::chrono::seconds kFriendRequestSweepInterval{10};
// One new request per interval, past it LP 101 48
inline constexpr std::chrono::seconds kFriendRequestInterval{1};
// CP 337 and CP 340 budget, so a 100 member group rename passes
inline constexpr int64_t kFriendRequestBurst = 128;
inline constexpr int64_t kFriendRequestRefillPerSecond = 8;
inline constexpr size_t kMaxFriendRequestsInFlight = 4;
inline constexpr size_t kMaxPostedFriendRequests = 8192;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SOCIAL_FRIEND_CONSTANTS_H_
