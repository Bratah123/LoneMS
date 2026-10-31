#include "db/friend_repository.h"

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/statements.h"
#include "game/constants/friend_constants.h"
#include "util/fixed_string.h"

namespace lonems::db {

namespace {

using game::constants::FriendFlag;
namespace constants = game::constants;

// A converted pair's two rows while the account request is unanswered
constexpr uint8_t kConverted = 1;
constexpr uint8_t kNotConverted = 0;
constexpr int64_t kNotRequested = 0;
// accounts.grade_code bit 0x1, KMST CWvsContext::IsAdminAccount 0x6CC930
constexpr uint8_t kGradeCodeAdmin = 0x1;
// A converting pair's own two rows, seen by the sibling check
constexpr int64_t kConvertedPairRows = 2;

[[nodiscard]] constexpr uint8_t Value(const FriendFlag flag) {
  return static_cast<uint8_t>(flag);
}

template <typename Row>
Status ReadAll(Rows& rows, std::vector<Row>& out) {
  for (;;) {
    Row row;
    auto found = rows.NextRow(row);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return {};
    }
    out.push_back(row);
  }
}

struct StoredFriend {
  uint8_t flag = 0;
  int64_t requested_at = 0;
  FriendGroup group;
  FriendMemo memo;
};

Result<std::optional<StoredFriend>> FindFriend(Connection& connection,
                                               const uint32_t character_id,
                                               const uint32_t friend_id) {
  auto rows = connection.statement(StatementId::kSelectFriendRow)
                  .Query(character_id, friend_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  StoredFriend row;
  auto found = rows->Next(row.flag, row.requested_at, row.group, row.memo);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(row) : std::nullopt;
}

struct StoredAccountFriend {
  uint32_t friend_id = 0;
  uint8_t flag = 0;
  int64_t requested_at = 0;
  FriendGroup group;
  FriendMemo memo;
  uint8_t converted = 0;
};

Result<std::optional<StoredAccountFriend>> FindAccountFriend(
    Connection& connection, const uint8_t world_id, const uint32_t account_id,
    const uint32_t friend_account_id) {
  auto rows = connection.statement(StatementId::kSelectAccountFriendRow)
                  .Query(account_id, world_id, friend_account_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  StoredAccountFriend row;
  auto found = rows->Next(row.friend_id, row.flag, row.requested_at, row.group,
                          row.memo, row.converted);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(row) : std::nullopt;
}

Result<std::optional<FriendTarget>> FindTarget(Connection& connection,
                                               const FriendName& name) {
  auto rows =
      connection.statement(StatementId::kSelectFriendTarget).Query(name);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  FriendTarget target;
  auto found = rows->NextRow(target);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(target) : std::nullopt;
}

Result<int64_t> CountFriendsBetweenAccounts(Connection& connection,
                                            const uint8_t world_id,
                                            const uint32_t account_id,
                                            const uint32_t friend_account_id) {
  auto rows = connection.statement(StatementId::kCountFriendsBetweenAccounts)
                  .Query(account_id, world_id, friend_account_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  int64_t count = 0;
  auto found = rows->Next(count);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return count;
}

struct AccountEntryCount {
  int64_t entries = 0;
  int64_t requests = 0;
};

Result<AccountEntryCount> CountAccountEntries(Connection& connection,
                                              const uint8_t world_id,
                                              const uint32_t account_id) {
  auto rows = connection.statement(StatementId::kCountAccountFriendEntries)
                  .Query(account_id, world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  AccountEntryCount count;
  auto found = rows->Next(count.entries, count.requests);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return count;
}

struct FriendCapacity {
  uint32_t character_id = 0;
  uint8_t friend_max = 0;
  int64_t entries = 0;
  int64_t requests = 0;

  LONEMS_COLUMNS(character_id, friend_max, entries, requests)
};

struct CapacityCheck {
  uint8_t world_id = 0;
  uint32_t account_id = 0;
  // Zero checks every character of the account
  uint32_t only_character = 0;
  // Already holds the pair's slot, so a conversion adds nothing to it
  uint32_t except_character = 0;
  uint32_t live_character = 0;
  uint8_t live_max = 0;
  bool check_requests = false;
};

// The entries that show in a character's list count against its capacity
Result<bool> HasRoom(Connection& connection, const CapacityCheck& check) {
  std::vector<FriendCapacity> capacities;
  {
    auto rows = connection.statement(StatementId::kSelectFriendCapacities)
                    .Query(check.account_id, check.world_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    if (auto status = ReadAll<FriendCapacity>(*rows, capacities); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  auto account =
      CountAccountEntries(connection, check.world_id, check.account_id);
  if (!account) {
    return std::unexpected(std::move(account.error()));
  }
  return std::ranges::none_of(capacities, [&](const FriendCapacity& capacity) {
    if ((check.only_character != 0 &&
         capacity.character_id != check.only_character) ||
        capacity.character_id == check.except_character) {
      return false;
    }
    const uint8_t friend_max = capacity.character_id == check.live_character
                                   ? check.live_max
                                   : capacity.friend_max;
    return capacity.entries + account->entries >= friend_max ||
           (check.check_requests &&
            capacity.requests + account->requests >=
                int64_t{constants::kMaxIncomingFriendRequests});
  });
}

Status UpsertFriend(Connection& connection, const uint32_t character_id,
                    const uint32_t friend_id, const uint8_t flag,
                    const int64_t requested_at, const FriendGroup& group,
                    const FriendMemo& memo) {
  return connection.statement(StatementId::kUpsertFriend)
      .Execute(character_id, friend_id, flag, requested_at, group, memo);
}

struct AccountFriendWrite {
  uint8_t world_id = 0;
  uint32_t account_id = 0;
  uint32_t friend_account_id = 0;
  uint32_t friend_id = 0;
  uint8_t flag = 0;
  FriendGroup group;
  FriendNick nick;
  FriendMemo memo;
  uint8_t converted = 0;
  int64_t requested_at = 0;
};

Status UpsertAccountFriend(Connection& connection,
                           const AccountFriendWrite& row) {
  return connection.statement(StatementId::kUpsertAccountFriend)
      .Execute(row.account_id, row.world_id, row.friend_account_id,
               row.friend_id, row.flag, row.group, row.nick, row.memo,
               row.converted, row.requested_at);
}

Status WriteCharacterPair(Connection& connection,
                          const FriendRequestWrite& request,
                          const FriendTarget& target) {
  if (auto status =
          UpsertFriend(connection, request.requester.character_id, target.id,
                       Value(FriendFlag::kRequestSent), request.requested_at,
                       request.group, request.memo);
      !status) {
    return status;
  }
  return UpsertFriend(connection, target.id, request.requester.character_id,
                      Value(FriendFlag::kRequestReceived), request.requested_at,
                      util::MakeFixedString<kFriendGroupColumnSize>(
                          constants::kDefaultFriendGroup),
                      {});
}

Status WriteAccountPair(Connection& connection,
                        const FriendRequestWrite& request,
                        const FriendTarget& target) {
  if (auto status = UpsertAccountFriend(
          connection,
          AccountFriendWrite{.world_id = request.world_id,
                             .account_id = request.requester.account_id,
                             .friend_account_id = target.account_id,
                             .friend_id = target.id,
                             .flag = Value(FriendFlag::kAccountRequestSent),
                             .group = request.group,
                             .nick = request.nick,
                             .memo = request.memo,
                             .converted = kNotConverted,
                             .requested_at = request.requested_at});
      !status) {
    return status;
  }
  return UpsertAccountFriend(
      connection,
      AccountFriendWrite{.world_id = request.world_id,
                         .account_id = target.account_id,
                         .friend_account_id = request.requester.account_id,
                         .friend_id = request.requester.character_id,
                         .flag = Value(FriendFlag::kAccountRequestReceived),
                         .group = util::MakeFixedString<kFriendGroupColumnSize>(
                             constants::kDefaultFriendGroup),
                         .nick = request.requester_nick,
                         .memo = {},
                         .converted = kNotConverted,
                         .requested_at = request.requested_at});
}

// Nullopt lets the request through. A rerun finds its own rows as kCreated
Result<std::optional<FriendRequestOutcome>> CheckCharacterRequest(
    Connection& connection, const FriendRequestWrite& request,
    const FriendTarget& target) {
  auto own = FindFriend(connection, request.requester.character_id, target.id);
  if (!own) {
    return std::unexpected(std::move(own.error()));
  }
  if (own->has_value()) {
    const StoredFriend& row = **own;
    if (row.flag == Value(FriendFlag::kFriend)) {
      return FriendRequestOutcome::kAlreadyFriend;
    }
    if (row.flag == Value(FriendFlag::kRequestReceived)) {
      return FriendRequestOutcome::kTargetRequestedFirst;
    }
    return row.requested_at == request.requested_at
               ? FriendRequestOutcome::kCreated
               : FriendRequestOutcome::kAlreadyRequested;
  }
  if (target.account_id == request.requester.account_id) {
    return std::nullopt;
  }
  auto account =
      FindAccountFriend(connection, request.world_id,
                        request.requester.account_id, target.account_id);
  if (!account) {
    return std::unexpected(std::move(account.error()));
  }
  if (!account->has_value()) {
    return std::nullopt;
  }
  if (account->value().flag == Value(FriendFlag::kAccountFriend)) {
    return FriendRequestOutcome::kAlreadyFriend;
  }
  return account->value().flag == Value(FriendFlag::kAccountRequestSent)
             ? FriendRequestOutcome::kAccountAlreadyRequested
             : FriendRequestOutcome::kTargetRequestedFirst;
}

Result<std::optional<FriendRequestOutcome>> CheckAccountRequest(
    Connection& connection, const FriendRequestWrite& request,
    const FriendTarget& target) {
  auto own = FindAccountFriend(connection, request.world_id,
                               request.requester.account_id, target.account_id);
  if (!own) {
    return std::unexpected(std::move(own.error()));
  }
  if (own->has_value()) {
    const StoredAccountFriend& row = **own;
    if (row.flag == Value(FriendFlag::kAccountFriend)) {
      return FriendRequestOutcome::kAlreadyFriend;
    }
    if (row.flag == Value(FriendFlag::kAccountRequestReceived)) {
      return FriendRequestOutcome::kTargetRequestedFirst;
    }
    return row.requested_at == request.requested_at
               ? FriendRequestOutcome::kCreated
               : FriendRequestOutcome::kAccountAlreadyRequested;
  }
  auto forward = CountFriendsBetweenAccounts(connection, request.world_id,
                                             request.requester.account_id,
                                             target.account_id);
  if (!forward) {
    return std::unexpected(std::move(forward.error()));
  }
  return *forward != 0 ? std::optional(FriendRequestOutcome::kAlreadyFriend)
                       : std::nullopt;
}

Result<std::optional<FriendRequestOutcome>> CheckRoom(
    Connection& connection, const FriendRequestWrite& request,
    const FriendTarget& target) {
  auto target_room = HasRoom(
      connection,
      CapacityCheck{.world_id = request.world_id,
                    .account_id = target.account_id,
                    .only_character = request.is_account ? 0 : target.id,
                    .except_character = 0,
                    .live_character = request.online_target_id,
                    .live_max = request.online_target_max,
                    .check_requests = true});
  if (!target_room) {
    return std::unexpected(std::move(target_room.error()));
  }
  if (!*target_room) {
    return FriendRequestOutcome::kTargetFull;
  }
  if (!request.is_account) {
    return std::nullopt;
  }
  auto own_room =
      HasRoom(connection,
              CapacityCheck{.world_id = request.world_id,
                            .account_id = request.requester.account_id,
                            .only_character = 0,
                            .except_character = 0,
                            .live_character = request.requester.character_id,
                            .live_max = request.requester_max,
                            .check_requests = false});
  if (!own_room) {
    return std::unexpected(std::move(own_room.error()));
  }
  return *own_room ? std::nullopt
                   : std::optional(FriendRequestOutcome::kRequesterFull);
}

Result<FriendCancelResult> RestoreConvertedPair(
    Connection& connection, const uint8_t world_id, const uint32_t account_id,
    const uint32_t friend_account_id, const StoredAccountFriend& own) {
  const uint32_t peer_account = friend_account_id;
  const uint32_t peer_friend = account_id;
  auto peer =
      FindAccountFriend(connection, world_id, peer_account, peer_friend);
  if (!peer) {
    return std::unexpected(std::move(peer.error()));
  }
  if (auto status = DeleteAccountFriendPair(connection, world_id, account_id,
                                            friend_account_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (!peer->has_value()) {
    return FriendCancelResult{.outcome = FriendPairOutcome::kDone};
  }
  const StoredAccountFriend& other = **peer;
  if (auto status = UpsertFriend(connection, other.friend_id, own.friend_id,
                                 Value(FriendFlag::kFriend), kNotRequested,
                                 own.group, own.memo);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status = UpsertFriend(connection, own.friend_id, other.friend_id,
                                 Value(FriendFlag::kFriend), kNotRequested,
                                 other.group, other.memo);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return FriendCancelResult{.outcome = FriendPairOutcome::kRestored,
                            .own_character = other.friend_id,
                            .friend_character = own.friend_id};
}

// Runs inside the caller's transaction
Result<FriendCancelResult> CancelAccountRequest(
    Connection& connection, const uint8_t world_id, const uint32_t account_id,
    const uint32_t friend_account_id, const int64_t requested_at,
    const bool incoming_only) {
  auto own =
      FindAccountFriend(connection, world_id, account_id, friend_account_id);
  if (!own) {
    return std::unexpected(std::move(own.error()));
  }
  if (!own->has_value() ||
      own->value().flag == Value(FriendFlag::kAccountFriend) ||
      (incoming_only &&
       own->value().flag != Value(FriendFlag::kAccountRequestReceived)) ||
      (requested_at != kNotRequested &&
       own->value().requested_at != requested_at)) {
    return FriendCancelResult{};
  }
  if (own->value().converted == kConverted) {
    return RestoreConvertedPair(connection, world_id, account_id,
                                friend_account_id, **own);
  }
  if (auto status = DeleteAccountFriendPair(connection, world_id, account_id,
                                            friend_account_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return FriendCancelResult{.outcome = FriendPairOutcome::kDone};
}

Status CancelExpired(Connection& connection, const FriendLoadRequest& request) {
  struct Expired {
    uint32_t id = 0;
    int64_t requested_at = 0;

    LONEMS_COLUMNS(id, requested_at)
  };
  std::vector<Expired> friends;
  {
    auto rows = connection.statement(StatementId::kSelectExpiredFriends)
                    .Query(request.character_id, request.expired_before);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    if (auto status = ReadAll<Expired>(*rows, friends); !status) {
      return status;
    }
  }
  for (const Expired& expired : friends) {
    if (auto canceled =
            CancelFriendRequest(connection, request.character_id, expired.id,
                                expired.requested_at, false);
        !canceled) {
      return std::unexpected(std::move(canceled.error()));
    }
  }
  std::vector<Expired> accounts;
  {
    auto rows = connection.statement(StatementId::kSelectExpiredAccountFriends)
                    .Query(request.account_id, request.world_id,
                           request.expired_before);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    if (auto status = ReadAll<Expired>(*rows, accounts); !status) {
      return status;
    }
  }
  for (const Expired& expired : accounts) {
    if (auto canceled = CancelAccountRequest(connection, request.world_id,
                                             request.account_id, expired.id,
                                             expired.requested_at, false);
        !canceled) {
      return std::unexpected(std::move(canceled.error()));
    }
  }
  return {};
}

struct FirstCharacter {
  uint32_t id = 0;
  FriendName name;

  LONEMS_COLUMNS(id, name)
};

Result<std::optional<FirstCharacter>> FindFirstCharacter(
    Connection& connection, const uint8_t world_id, const uint32_t account_id) {
  auto rows = connection.statement(StatementId::kSelectFirstCharacterOfAccount)
                  .Query(account_id, world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  FirstCharacter character;
  auto found = rows->NextRow(character);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(character) : std::nullopt;
}

// An account friend whose shown character no longer exists
Status RepairDangling(Connection& connection, const FriendLoadRequest& request,
                      std::vector<AccountFriendRow>& rows) {
  for (auto row = rows.begin(); row != rows.end();) {
    if (!row->name.empty()) {
      ++row;
      continue;
    }
    auto first = FindFirstCharacter(connection, request.world_id,
                                    row->friend_account_id);
    if (!first) {
      return std::unexpected(std::move(first.error()));
    }
    if (!first->has_value()) {
      if (auto status = DeleteAccountFriendPair(connection, request.world_id,
                                                request.account_id,
                                                row->friend_account_id);
          !status) {
        return status;
      }
      row = rows.erase(row);
      continue;
    }
    if (auto status = connection.statement(StatementId::kRepointAccountFriend)
                          .Execute(first->value().id, request.world_id,
                                   row->friend_account_id);
        !status) {
      return status;
    }
    row->friend_id = first->value().id;
    row->name = first->value().name;
    row->converted = kNotConverted;
    ++row;
  }
  return {};
}

}  // namespace

Result<FriendLoad> LoadFriends(Connection& connection,
                               const FriendLoadRequest& request) {
  return connection.Transaction([&] -> Result<FriendLoad> {
    if (auto status = CancelExpired(connection, request); !status) {
      return std::unexpected(std::move(status.error()));
    }
    FriendLoad load;
    {
      auto rows = connection.statement(StatementId::kSelectFriends)
                      .Query(request.character_id);
      if (!rows) {
        return std::unexpected(std::move(rows.error()));
      }
      if (auto status = ReadAll<FriendRow>(*rows, load.friends); !status) {
        return std::unexpected(std::move(status.error()));
      }
    }
    {
      auto rows = connection.statement(StatementId::kSelectAccountFriends)
                      .Query(request.account_id, request.world_id);
      if (!rows) {
        return std::unexpected(std::move(rows.error()));
      }
      if (auto status = ReadAll<AccountFriendRow>(*rows, load.account_friends);
          !status) {
        return std::unexpected(std::move(status.error()));
      }
    }
    if (auto status = RepairDangling(connection, request, load.account_friends);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status =
            connection.statement(StatementId::kUpdateAccountFriendShown)
                .Execute(request.character_id, request.world_id,
                         request.account_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    auto rows = connection.statement(StatementId::kSelectMessengerMode)
                    .Query(request.character_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    auto found = rows->Next(load.messenger_mode);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    return load;
  });
}

Result<FriendRequestResult> CreateFriendRequest(
    Connection& connection, const FriendRequestWrite& request) {
  return connection.Transaction([&] -> Result<FriendRequestResult> {
    auto found = FindTarget(connection, request.target_name);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!found->has_value() || found->value().world_id != request.world_id) {
      return FriendRequestResult{};
    }
    FriendRequestResult result{.outcome = FriendRequestOutcome::kCreated,
                               .target = **found};
    const FriendTarget& target = result.target;
    if ((target.grade_code & kGradeCodeAdmin) != 0) {
      result.outcome = FriendRequestOutcome::kTargetIsMaster;
      return result;
    }
    if (request.is_account &&
        target.account_id == request.requester.account_id) {
      result.outcome = FriendRequestOutcome::kOwnAccount;
      return result;
    }
    auto refused = request.is_account
                       ? CheckAccountRequest(connection, request, target)
                       : CheckCharacterRequest(connection, request, target);
    if (!refused) {
      return std::unexpected(std::move(refused.error()));
    }
    if (refused->has_value()) {
      result.outcome = **refused;
      return result;
    }
    auto full = CheckRoom(connection, request, target);
    if (!full) {
      return std::unexpected(std::move(full.error()));
    }
    if (full->has_value()) {
      result.outcome = **full;
      return result;
    }
    auto status = request.is_account
                      ? WriteAccountPair(connection, request, target)
                      : WriteCharacterPair(connection, request, target);
    if (!status) {
      return std::unexpected(std::move(status.error()));
    }
    return result;
  });
}

Result<FriendRequestOutcome> ConvertAccountFriend(
    Connection& connection, const FriendConvertWrite& request) {
  return connection.Transaction([&] -> Result<FriendRequestOutcome> {
    const FriendPeer& own = request.requester;
    const FriendPeer& peer = request.target;
    if (own.account_id == peer.account_id) {
      return FriendRequestOutcome::kOwnAccount;
    }
    auto account = FindAccountFriend(connection, request.world_id,
                                     own.account_id, peer.account_id);
    if (!account) {
      return std::unexpected(std::move(account.error()));
    }
    if (account->has_value()) {
      return account->value().requested_at == request.requested_at
                 ? FriendRequestOutcome::kCreated
                 : FriendRequestOutcome::kAccountAlreadyRequested;
    }
    auto own_row = FindFriend(connection, own.character_id, peer.character_id);
    if (!own_row) {
      return std::unexpected(std::move(own_row.error()));
    }
    auto peer_row = FindFriend(connection, peer.character_id, own.character_id);
    if (!peer_row) {
      return std::unexpected(std::move(peer_row.error()));
    }
    if (!own_row->has_value() || !peer_row->has_value() ||
        own_row->value().flag != Value(FriendFlag::kFriend)) {
      return FriendRequestOutcome::kTargetMissing;
    }
    auto between = CountFriendsBetweenAccounts(connection, request.world_id,
                                               own.account_id, peer.account_id);
    if (!between) {
      return std::unexpected(std::move(between.error()));
    }
    auto reverse = CountFriendsBetweenAccounts(connection, request.world_id,
                                               peer.account_id, own.account_id);
    if (!reverse) {
      return std::unexpected(std::move(reverse.error()));
    }
    if (*between + *reverse != kConvertedPairRows) {
      return FriendRequestOutcome::kAlreadyFriend;
    }
    auto peer_room =
        HasRoom(connection, CapacityCheck{.world_id = request.world_id,
                                          .account_id = peer.account_id,
                                          .only_character = 0,
                                          .except_character = peer.character_id,
                                          .live_character = 0,
                                          .live_max = 0,
                                          .check_requests = true});
    if (!peer_room) {
      return std::unexpected(std::move(peer_room.error()));
    }
    if (!*peer_room) {
      return FriendRequestOutcome::kTargetFull;
    }
    auto own_room =
        HasRoom(connection, CapacityCheck{.world_id = request.world_id,
                                          .account_id = own.account_id,
                                          .only_character = 0,
                                          .except_character = own.character_id,
                                          .live_character = 0,
                                          .live_max = 0,
                                          .check_requests = false});
    if (!own_room) {
      return std::unexpected(std::move(own_room.error()));
    }
    if (!*own_room) {
      return FriendRequestOutcome::kRequesterFull;
    }
    if (auto status =
            DeleteFriendPair(connection, own.character_id, peer.character_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status = UpsertAccountFriend(
            connection,
            AccountFriendWrite{.world_id = request.world_id,
                               .account_id = own.account_id,
                               .friend_account_id = peer.account_id,
                               .friend_id = peer.character_id,
                               .flag = Value(FriendFlag::kAccountRequestSent),
                               .group = own_row->value().group,
                               .nick = request.nick,
                               .memo = own_row->value().memo,
                               .converted = kConverted,
                               .requested_at = request.requested_at});
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status = UpsertAccountFriend(
            connection,
            AccountFriendWrite{
                .world_id = request.world_id,
                .account_id = peer.account_id,
                .friend_account_id = own.account_id,
                .friend_id = own.character_id,
                .flag = Value(FriendFlag::kAccountRequestReceived),
                .group = peer_row->value().group,
                .nick = request.requester_nick,
                .memo = peer_row->value().memo,
                .converted = kConverted,
                .requested_at = request.requested_at});
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return FriendRequestOutcome::kCreated;
  });
}

Result<FriendPairOutcome> AcceptFriend(Connection& connection,
                                       const uint32_t character_id,
                                       const uint32_t friend_id) {
  return connection.Transaction([&] -> Result<FriendPairOutcome> {
    auto own = FindFriend(connection, character_id, friend_id);
    if (!own) {
      return std::unexpected(std::move(own.error()));
    }
    if (!own->has_value()) {
      return FriendPairOutcome::kNothing;
    }
    if (own->value().flag == Value(FriendFlag::kFriend)) {
      return FriendPairOutcome::kDone;
    }
    if (own->value().flag != Value(FriendFlag::kRequestReceived)) {
      return FriendPairOutcome::kNothing;
    }
    Statement& update = connection.statement(StatementId::kUpdateFriendFlag);
    const uint8_t flag = Value(FriendFlag::kFriend);
    if (auto status = update.Execute(flag, character_id, friend_id); !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status = update.Execute(flag, friend_id, character_id); !status) {
      return std::unexpected(std::move(status.error()));
    }
    return FriendPairOutcome::kDone;
  });
}

Result<FriendPairOutcome> AcceptAccountFriend(
    Connection& connection, const uint8_t world_id, const uint32_t account_id,
    const uint32_t friend_account_id) {
  return connection.Transaction([&] -> Result<FriendPairOutcome> {
    auto own =
        FindAccountFriend(connection, world_id, account_id, friend_account_id);
    if (!own) {
      return std::unexpected(std::move(own.error()));
    }
    if (!own->has_value()) {
      return FriendPairOutcome::kNothing;
    }
    if (own->value().flag == Value(FriendFlag::kAccountFriend)) {
      return FriendPairOutcome::kDone;
    }
    if (own->value().flag != Value(FriendFlag::kAccountRequestReceived)) {
      return FriendPairOutcome::kNothing;
    }
    Statement& update =
        connection.statement(StatementId::kUpdateAccountFriendFlag);
    const uint8_t flag = Value(FriendFlag::kAccountFriend);
    if (auto status =
            update.Execute(flag, account_id, world_id, friend_account_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    if (auto status =
            update.Execute(flag, friend_account_id, world_id, account_id);
        !status) {
      return std::unexpected(std::move(status.error()));
    }
    return FriendPairOutcome::kDone;
  });
}

Result<FriendPairOutcome> CancelFriendRequest(Connection& connection,
                                              const uint32_t character_id,
                                              const uint32_t friend_id,
                                              const int64_t requested_at,
                                              const bool incoming_only) {
  auto own = FindFriend(connection, character_id, friend_id);
  if (!own) {
    return std::unexpected(std::move(own.error()));
  }
  if (!own->has_value() || own->value().flag == Value(FriendFlag::kFriend) ||
      (incoming_only &&
       own->value().flag != Value(FriendFlag::kRequestReceived)) ||
      (requested_at != kNotRequested &&
       own->value().requested_at != requested_at)) {
    return FriendPairOutcome::kNothing;
  }
  if (auto status = DeleteFriendPair(connection, character_id, friend_id);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return FriendPairOutcome::kDone;
}

Result<FriendCancelResult> CancelAccountFriendRequest(
    Connection& connection, const uint8_t world_id, const uint32_t account_id,
    const uint32_t friend_account_id, const int64_t requested_at,
    const bool incoming_only) {
  return connection.Transaction([&] -> Result<FriendCancelResult> {
    return CancelAccountRequest(connection, world_id, account_id,
                                friend_account_id, requested_at, incoming_only);
  });
}

Status DeleteFriendPair(Connection& connection, const uint32_t character_id,
                        const uint32_t friend_id) {
  return connection.statement(StatementId::kDeleteFriendPair)
      .Execute(character_id, friend_id, friend_id, character_id);
}

Status DeleteAccountFriendPair(Connection& connection, const uint8_t world_id,
                               const uint32_t account_id,
                               const uint32_t friend_account_id) {
  return connection.statement(StatementId::kDeleteAccountFriendPair)
      .Execute(world_id, account_id, friend_account_id, friend_account_id,
               account_id);
}

Status SetFriendGroup(Connection& connection, const uint32_t character_id,
                      const uint32_t friend_id, const FriendGroup& group,
                      const std::optional<FriendMemo>& memo) {
  return connection.Transaction([&] -> Status {
    if (auto status = connection.statement(StatementId::kUpdateFriendGroup)
                          .Execute(group, character_id, friend_id);
        !status || !memo) {
      return status;
    }
    return SetFriendMemo(connection, character_id, friend_id, *memo);
  });
}

Status SetAccountFriendGroup(Connection& connection, const uint8_t world_id,
                             const uint32_t account_id,
                             const uint32_t friend_account_id,
                             const FriendGroup& group,
                             const std::optional<FriendMemo>& memo) {
  return connection.Transaction([&] -> Status {
    if (auto status =
            connection.statement(StatementId::kUpdateAccountFriendGroup)
                .Execute(group, account_id, world_id, friend_account_id);
        !status || !memo) {
      return status;
    }
    return connection.statement(StatementId::kUpdateAccountFriendMemo)
        .Execute(*memo, account_id, world_id, friend_account_id);
  });
}

Status SetFriendMemo(Connection& connection, const uint32_t character_id,
                     const uint32_t friend_id, const FriendMemo& memo) {
  return connection.statement(StatementId::kUpdateFriendMemo)
      .Execute(memo, character_id, friend_id);
}

Status SetAccountFriendNickMemo(Connection& connection, const uint8_t world_id,
                                const uint32_t account_id,
                                const uint32_t friend_account_id,
                                const FriendNick& nick,
                                const FriendMemo& memo) {
  return connection.statement(StatementId::kUpdateAccountFriendNickMemo)
      .Execute(nick, memo, account_id, world_id, friend_account_id);
}

Status SetMessengerMode(Connection& connection, const uint32_t character_id,
                        const uint8_t mode) {
  return connection.statement(StatementId::kUpsertMessengerMode)
      .Execute(character_id, mode);
}

Result<std::vector<FriendRepoint>> RepointAccountFriends(
    Connection& connection, const uint8_t world_id,
    const uint32_t deleted_character_id) {
  return connection.Transaction([&] -> Result<std::vector<FriendRepoint>> {
    struct Showing {
      uint32_t account_id = 0;
      uint32_t friend_account_id = 0;

      LONEMS_COLUMNS(account_id, friend_account_id)
    };
    std::vector<Showing> showing;
    {
      auto rows =
          connection.statement(StatementId::kSelectAccountFriendsShowing)
              .Query(world_id, deleted_character_id);
      if (!rows) {
        return std::unexpected(std::move(rows.error()));
      }
      if (auto status = ReadAll<Showing>(*rows, showing); !status) {
        return std::unexpected(std::move(status.error()));
      }
    }
    std::vector<FriendRepoint> changed;
    changed.reserve(showing.size());
    for (const Showing& row : showing) {
      FriendRepoint repoint{.account_id = row.account_id,
                            .friend_account_id = row.friend_account_id,
                            .friend_id = 0,
                            .name = {}};
      auto first =
          FindFirstCharacter(connection, world_id, row.friend_account_id);
      if (!first) {
        return std::unexpected(std::move(first.error()));
      }
      if (first->has_value()) {
        repoint.friend_id = first->value().id;
        repoint.name = first->value().name;
        if (auto status =
                connection.statement(StatementId::kRepointAccountFriend)
                    .Execute(repoint.friend_id, world_id,
                             row.friend_account_id);
            !status) {
          return std::unexpected(std::move(status.error()));
        }
      } else if (auto status = DeleteAccountFriendPair(connection, world_id,
                                                       row.account_id,
                                                       row.friend_account_id);
                 !status) {
        return std::unexpected(std::move(status.error()));
      }
      changed.push_back(repoint);
    }
    return changed;
  });
}

}  // namespace lonems::db
