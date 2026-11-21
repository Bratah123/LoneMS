#ifndef LONEMS_DB_FRIEND_REPOSITORY_H_
#define LONEMS_DB_FRIEND_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "db/connection.h"
#include "game/constants/social/friend_constants.h"
#include "util/fixed_string.h"

namespace lonems::db {

inline constexpr size_t kFriendNameColumnSize =
    game::constants::kFriendNameMaxLength;
inline constexpr size_t kFriendGroupColumnSize =
    game::constants::kFriendGroupMaxLength;
inline constexpr size_t kFriendNickColumnSize =
    game::constants::kFriendNickMaxLength;
inline constexpr size_t kFriendMemoColumnSize =
    game::constants::kFriendMemoMaxLength;

using FriendName = FixedString<kFriendNameColumnSize>;
using FriendGroup = FixedString<kFriendGroupColumnSize>;
using FriendNick = FixedString<kFriendNickColumnSize>;
using FriendMemo = FixedString<kFriendMemoColumnSize>;

// One friends row, with the name and account read from characters
struct FriendRow {
  uint32_t friend_id = 0;
  uint32_t friend_account_id = 0;
  FriendName name;
  uint8_t flag = 0;
  int64_t requested_at = 0;
  FriendGroup group;
  FriendMemo memo;

  LONEMS_COLUMNS(friend_id, friend_account_id, name, flag, requested_at, group,
                 memo)
};

// One account_friends row. friend_id is the character shown while offline
struct AccountFriendRow {
  uint32_t friend_account_id = 0;
  uint32_t friend_id = 0;
  FriendName name;
  uint8_t flag = 0;
  int64_t requested_at = 0;
  FriendGroup group;
  FriendNick nick;
  FriendMemo memo;
  uint8_t converted = 0;

  LONEMS_COLUMNS(friend_account_id, friend_id, name, flag, requested_at, group,
                 nick, memo, converted)
};

// The character a name stands for
struct FriendTarget {
  uint32_t id = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  FriendName name;
  uint8_t grade_code = 0;

  LONEMS_COLUMNS(id, account_id, world_id, name, grade_code)
};

struct FriendPeer {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
};

struct FriendLoadRequest {
  uint8_t world_id = 0;
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  // A request written at or before this is gone before the read
  int64_t expired_before = 0;
};

struct FriendLoad {
  std::vector<FriendRow> friends;
  std::vector<AccountFriendRow> account_friends;
  uint8_t messenger_mode = 0;
};

struct FriendRequestWrite {
  uint8_t world_id = 0;
  FriendPeer requester;
  uint8_t requester_max = 0;
  FriendName target_name;
  bool is_account = false;
  FriendGroup group;
  FriendNick nick;
  // What the target's row calls the requester
  FriendNick requester_nick;
  FriendMemo memo;
  int64_t requested_at = 0;
  // The live capacity of an online target, newer than its saved row
  uint32_t online_target_id = 0;
  uint8_t online_target_max = 0;
};

enum class FriendRequestOutcome : uint8_t {
  kCreated,
  kTargetMissing,
  kTargetIsMaster,
  kOwnAccount,
  kAlreadyFriend,
  kAlreadyRequested,
  kAccountAlreadyRequested,
  kTargetRequestedFirst,
  kTargetFull,
  kRequesterFull,
};

struct FriendRequestResult {
  FriendRequestOutcome outcome = FriendRequestOutcome::kTargetMissing;
  FriendTarget target;
};

struct FriendConvertWrite {
  uint8_t world_id = 0;
  FriendPeer requester;
  uint8_t requester_max = 0;
  FriendPeer target;
  FriendNick nick;
  FriendNick requester_nick;
  int64_t requested_at = 0;
};

// What a pair change did. kNothing means another request got there first
enum class FriendPairOutcome : uint8_t {
  kNothing,
  kDone,
  // A conversion ended and the character pair is back
  kRestored,
};

struct FriendCancelResult {
  FriendPairOutcome outcome = FriendPairOutcome::kNothing;
  // kRestored: the two characters of the pair that came back
  uint32_t own_character = 0;
  uint32_t friend_character = 0;
};

// One entry a character deletion changed: repointed, or gone with no id
struct FriendRepoint {
  uint32_t account_id = 0;
  uint32_t friend_account_id = 0;
  uint32_t friend_id = 0;
  FriendName name;
};

[[nodiscard]] Result<FriendLoad> LoadFriends(Connection& connection,
                                             const FriendLoadRequest& request);
[[nodiscard]] Result<FriendRequestResult> CreateFriendRequest(
    Connection& connection, const FriendRequestWrite& request);
// Replaces a character pair with an account request
[[nodiscard]] Result<FriendRequestOutcome> ConvertAccountFriend(
    Connection& connection, const FriendConvertWrite& request);
// The owner must hold an incoming request. Both rows become friends
[[nodiscard]] Result<FriendPairOutcome> AcceptFriend(Connection& connection,
                                                     uint32_t character_id,
                                                     uint32_t friend_id);
[[nodiscard]] Result<FriendPairOutcome> AcceptAccountFriend(
    Connection& connection, uint8_t world_id, uint32_t account_id,
    uint32_t friend_account_id);
// A nonzero requested_at must match. incoming_only keeps own sent requests
[[nodiscard]] Result<FriendPairOutcome> CancelFriendRequest(
    Connection& connection, uint32_t character_id, uint32_t friend_id,
    int64_t requested_at, bool incoming_only);
[[nodiscard]] Result<FriendCancelResult> CancelAccountFriendRequest(
    Connection& connection, uint8_t world_id, uint32_t account_id,
    uint32_t friend_account_id, int64_t requested_at, bool incoming_only);
[[nodiscard]] Status DeleteFriendPair(Connection& connection,
                                      uint32_t character_id,
                                      uint32_t friend_id);
[[nodiscard]] Status DeleteAccountFriendPair(Connection& connection,
                                             uint8_t world_id,
                                             uint32_t account_id,
                                             uint32_t friend_account_id);
// No memo keeps the stored one
[[nodiscard]] Status SetFriendGroup(Connection& connection,
                                    uint32_t character_id, uint32_t friend_id,
                                    const FriendGroup& group,
                                    const std::optional<FriendMemo>& memo);
[[nodiscard]] Status SetAccountFriendGroup(
    Connection& connection, uint8_t world_id, uint32_t account_id,
    uint32_t friend_account_id, const FriendGroup& group,
    const std::optional<FriendMemo>& memo);
[[nodiscard]] Status SetFriendMemo(Connection& connection,
                                   uint32_t character_id, uint32_t friend_id,
                                   const FriendMemo& memo);
[[nodiscard]] Status SetAccountFriendNickMemo(
    Connection& connection, uint8_t world_id, uint32_t account_id,
    uint32_t friend_account_id, const FriendNick& nick, const FriendMemo& memo);
[[nodiscard]] Status SetMessengerMode(Connection& connection,
                                      uint32_t character_id, uint8_t mode);
// After a deletion: each row showing it moves to a sibling, or the pair goes
[[nodiscard]] Result<std::vector<FriendRepoint>> RepointAccountFriends(
    Connection& connection, uint8_t world_id, uint32_t deleted_character_id);

}  // namespace lonems::db

#endif  // LONEMS_DB_FRIEND_REPOSITORY_H_
