#ifndef LONEMS_WORLD_FRIENDS_STAR_FRIEND_H_
#define LONEMS_WORLD_FRIENDS_STAR_FRIEND_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/friend_repository.h"
#include "game/constants/social/friend_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "net/packet.h"

namespace lonems::world::friends {

// CP 338 u8 nType: KMST FriendReq_* up to 19, StarFriend_Req_* minus 4 after
enum class StarFriendRequest : uint8_t {
  kLoadFriend = 0,
  kSetFriend = 1,
  kDeleteFriend = 4,
  kSetBlackList = 17,
  kDeleteBlackList = 18,
  kLoadFriendPointInfo = 19,
  kUpdateOnOffState = 51,
  kGetLocalList = 52,
  kSetFriends = 53,
  kGoToFriend = 54,
  kFollowBlock = 55,
};

// CWvsContext::OnStarFriendResult 0x17294C0, KMST StarFriend_Res_*
enum class StarFriendResult : uint8_t {
  kLoadFriendDone = 56,
  kSendSingleFriendInfo = 66,
  kDeleteFriendDone = 67,
  kLocalFriendListResult = 69,
  kUpdateFriendPointDone = 70,
  kUpdateFriendPointFail = 71,
  kUpdateFriendPointAllDone = 72,
  kLoadFriendInfoFail = 77,
  kFriendInRpgWorld = 78,
};

// GH_Friend+0x19 nFlag, star_friends.flag. CStarFriend::Insert 0x1729360
enum class StarFriendFlag : uint8_t {
  kFriend = 1,
  kBlackList = 2,
};

// CFriendAddDlg refuses at GetStarFriendCount 0x12BAE60 >= 30, per flag
inline constexpr size_t kStarFriendMax = 30;
// CWvsContext::GetStarFriend 0x13D2E00 -> GH_Friend+0x1A of no friend
inline constexpr int32_t kStarFriendOfflineChannel = -2;
// ResetStarPlanetPointNextUpdateTime 0x1723430 -> ftNextUpdateTime + 5 min
inline constexpr std::chrono::minutes kStarFriendPointRefresh{5};
inline constexpr size_t kStarFriendNameMinLength = 4;
inline constexpr std::chrono::seconds kStarFriendRefreshInterval{30};

[[nodiscard]] constexpr bool IsStarFriendName(const std::string_view name) {
  return name.size() >= kStarFriendNameMinLength &&
         name.size() <= game::constants::kFriendNameMaxLength;
}

[[nodiscard]] constexpr bool IsStarFriendFlag(const uint8_t flag) {
  return flag == std::to_underlying(StarFriendFlag::kFriend) ||
         flag == std::to_underlying(StarFriendFlag::kBlackList);
}

// The info window reads max_point[0], the ranking max_point[game]
struct StarFriendPoint {
  int32_t star_point = 0;
  std::array<int32_t, game::constants::kStarPlanetRankIndexCount> max_point{};
};

// FriendStarPlanetPointInfo, raw 56 bytes (Decode 0x6B4B80)
struct FriendStarPlanetPointInfo {
  uint32_t friend_id = 0;
  StarFriendPoint point;
  int64_t next_update_time = 0;

  void Encode(net::OutPacket& packet) const;
};

// GH_Friend, raw 31 bytes (GH_Friend::Decode 0x6B4B70)
struct GhFriend {
  uint32_t hub_id = 0;
  std::string_view name;
  uint32_t friend_id = 0;
  uint32_t friend_account_id = 0;
  StarFriendFlag flag = StarFriendFlag::kFriend;
  int32_t channel_id = kStarFriendOfflineChannel;
  bool online = false;

  void Encode(net::OutPacket& packet) const;
};

// What a channel reports about a user for the Star friend lists
struct StarFriendPresence {
  // is_starplanet_field 0x6A0A80 of the user's field
  bool in_star_planet = false;
  bool game_master = false;
  StarFriendPoint point;
};

// One stored entry. point is the last known one, empty before any
struct StarFriendRecord {
  uint32_t friend_id = 0;
  uint32_t friend_account_id = 0;
  db::FriendName name;
  StarFriendFlag flag = StarFriendFlag::kFriend;
  std::optional<StarFriendPoint> point;
};

// A character's Star friends and Star blacklist, in load order
class StarFriendList {
 public:
  [[nodiscard]] StarFriendRecord* Find(uint32_t friend_id);
  [[nodiscard]] const StarFriendRecord* Find(uint32_t friend_id) const;
  [[nodiscard]] const StarFriendRecord* FindByName(std::string_view name) const;
  // Replaces the entry of the same friend
  void Insert(const StarFriendRecord& record);
  void Erase(uint32_t friend_id);
  [[nodiscard]] size_t Count(StarFriendFlag flag) const;
  [[nodiscard]] std::vector<StarFriendRecord>& records() { return records_; }
  [[nodiscard]] const std::vector<StarFriendRecord>& records() const {
    return records_;
  }

 private:
  std::vector<StarFriendRecord> records_;
};

// Where CP 338 54 goes once the service accepted it
struct StarFriendFollowTarget {
  uint32_t character_id = 0;
  std::string name;
};

}  // namespace lonems::world::friends

#endif  // LONEMS_WORLD_FRIENDS_STAR_FRIEND_H_
