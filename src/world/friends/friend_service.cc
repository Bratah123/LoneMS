#include "world/friends/friend_service.h"

#include <algorithm>
#include <asio/error_code.hpp>
#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "db/friend_repository.h"
#include "game/constants/social/friend_constants.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/wvs_context/friend_packet.h"
#include "net/packets/wvs_context/star_friend_packet.h"
#include "util/ascii.h"
#include "util/fixed_string.h"
#include "util/log.h"
#include "util/time.h"
#include "world/friends/friend.h"
#include "world/friends/star_friend.h"

namespace lonems::world::friends {

namespace {

namespace packets = net::packets::wvs_context;
namespace constants = game::constants;

constexpr int64_t kFriendRequestTimeoutMillis =
    std::chrono::duration_cast<std::chrono::milliseconds>(
        constants::kFriendRequestTimeout)
        .count();

std::string MakeNameKey(const std::string_view name) {
  std::string key(name);
  std::ranges::transform(key, key.begin(), util::ToLowerAscii);
  return key;
}

db::FriendGroup MakeGroup(const std::string_view group) {
  return util::MakeFixedString<db::kFriendGroupColumnSize>(
      group.empty() ? constants::kDefaultFriendGroup : group);
}

bool IsExpired(const FriendRecord& record, const int64_t now) {
  return record.requested_at != 0 &&
         now - record.requested_at >= kFriendRequestTimeoutMillis;
}

FriendResult ResultOf(const db::FriendRequestOutcome outcome) {
  switch (outcome) {
    case db::FriendRequestOutcome::kTargetMissing:
      return FriendResult::kSetFriendUnknownUser;
    case db::FriendRequestOutcome::kTargetIsMaster:
      return FriendResult::kSetFriendMaster;
    case db::FriendRequestOutcome::kOwnAccount:
      return FriendResult::kSetFriendCantSelf;
    case db::FriendRequestOutcome::kAlreadyFriend:
      return FriendResult::kSetFriendAlreadySet;
    case db::FriendRequestOutcome::kAlreadyRequested:
      return FriendResult::kSetFriendRemainCharacterFriend;
    case db::FriendRequestOutcome::kAccountAlreadyRequested:
      return FriendResult::kSetFriendAlreadyRequested;
    case db::FriendRequestOutcome::kTargetRequestedFirst:
      return FriendResult::kSetFriendReady;
    case db::FriendRequestOutcome::kTargetFull:
      return FriendResult::kSetFriendFullOther;
    case db::FriendRequestOutcome::kRequesterFull:
      return FriendResult::kSetFriendFullMe;
    case db::FriendRequestOutcome::kCreated:
      break;
  }
  return FriendResult::kSetFriendUnknownUser;
}

FriendRecord MakeRecord(const db::FriendRow& row) {
  return FriendRecord{.friend_id = row.friend_id,
                      .friend_account_id = row.friend_account_id,
                      .name = row.name,
                      .is_account = false,
                      .converted = false,
                      .flag = static_cast<FriendFlag>(row.flag),
                      .requested_at = row.requested_at,
                      .group = row.group,
                      .nick = {},
                      .memo = std::string(row.memo.view())};
}

FriendRecord MakeRecord(const db::AccountFriendRow& row) {
  return FriendRecord{.friend_id = row.friend_id,
                      .friend_account_id = row.friend_account_id,
                      .name = row.name,
                      .is_account = true,
                      .converted = row.converted != 0,
                      .flag = static_cast<FriendFlag>(row.flag),
                      .requested_at = row.requested_at,
                      .group = row.group,
                      .nick = row.nick,
                      .memo = std::string(row.memo.view())};
}

}  // namespace

FriendService::FriendService(asio::io_context& context, db::Database& database,
                             const uint8_t world_id)
    : context_(context),
      database_(database),
      world_id_(world_id),
      sweep_timer_(context) {}

void FriendService::RegisterChannel(const uint8_t channel_id,
                                    FriendMailbox& mailbox) {
  if (mailboxes_.size() <= channel_id) {
    mailboxes_.resize(size_t{channel_id} + 1, nullptr);
  }
  mailboxes_[channel_id] = &mailbox;
}

void FriendService::Start() { ScheduleSweep(); }

// A post made on the context's thread is queued behind the first hop
void FriendService::Drain() {
  std::promise<void> drained;
  asio::post(context_, [this, &drained] {
    stopped_ = true;
    sweep_timer_.cancel();
    asio::post(context_, [&drained] { drained.set_value(); });
  });
  drained.get_future().wait();
}

void FriendService::Submit(std::function<void()> request) {
  asio::post(context_, std::move(request));
}

bool FriendService::SubmitClientRequest(std::function<void()> request) {
  if (posted_client_requests_.fetch_add(1, std::memory_order_relaxed) >=
      constants::kMaxPostedFriendRequests) {
    posted_client_requests_.fetch_sub(1, std::memory_order_relaxed);
    util::LogWarn("[Friend] World {} dropped a request: too many posted.",
                  world_id_);
    return false;
  }
  asio::post(context_, [this, request = std::move(request)] {
    posted_client_requests_.fetch_sub(1, std::memory_order_relaxed);
    request();
  });
  return true;
}

void FriendService::ScheduleSweep() {
  sweep_timer_.expires_after(constants::kFriendRequestSweepInterval);
  sweep_timer_.async_wait([this](const asio::error_code& error) {
    if (error || stopped_) {
      return;
    }
    SweepExpiredRequests();
    ScheduleSweep();
  });
}

// Outgoing entries end their pair, an incoming one only when its sender is away
void FriendService::SweepExpiredRequests() {
  const int64_t now = util::NowUnixMillis();
  for (auto& [character_id, online] : online_) {
    if (!online.loaded()) {
      continue;
    }
    for (const FriendRecord& record : online.list.records()) {
      if (!IsExpired(record, now) ||
          (!record.is_outgoing() && !record.is_incoming())) {
        continue;
      }
      if (const FriendOnline* peer = PeerOf(record);
          record.is_incoming() && peer != nullptr && peer->loaded()) {
        continue;
      }
      const PairChange pair{.is_account = record.is_account,
                            .own_character = online.character_id,
                            .own_account = online.account_id,
                            .friend_character = record.friend_id,
                            .friend_account = record.friend_account_id,
                            .requested_at = record.requested_at};
      database_.Run(
          uint64_t{world_id_} + 3, context_.get_executor(),
          [world_id = world_id_, pair](db::Connection& connection)
              -> db::Result<db::FriendCancelResult> {
            if (pair.is_account) {
              return db::CancelAccountFriendRequest(
                  connection, world_id, pair.own_account, pair.friend_account,
                  pair.requested_at, false);
            }
            auto outcome = db::CancelFriendRequest(
                connection, pair.own_character, pair.friend_character,
                pair.requested_at, false);
            if (!outcome) {
              return std::unexpected(std::move(outcome.error()));
            }
            return db::FriendCancelResult{.outcome = *outcome};
          },
          [this, pair](const db::Result<db::FriendCancelResult>& result) {
            if (!result) {
              util::LogError("[Friend] An expired request was not removed: {}",
                             result.error().message);
              return;
            }
            FinishCancel(pair, *result, false);
          });
    }
  }
}

FriendService::FriendOnline* FriendService::Online(
    const uint32_t character_id) {
  const auto found = online_.find(character_id);
  return found == online_.end() ? nullptr : &found->second;
}

FriendService::FriendOnline* FriendService::OnlineLoaded(
    const uint32_t character_id) {
  FriendOnline* online = Online(character_id);
  return online != nullptr && online->loaded() ? online : nullptr;
}

FriendService::FriendOnline* FriendService::OnlineByAccount(
    const uint32_t account_id) {
  const auto found = online_by_account_.find(account_id);
  return found == online_by_account_.end() ? nullptr : Online(found->second);
}

FriendService::FriendOnline* FriendService::PeerOf(const FriendRecord& record) {
  return SideOf(record.is_account, record.friend_id, record.friend_account_id);
}

FriendService::FriendOnline* FriendService::SideOf(const bool is_account,
                                                   const uint32_t character_id,
                                                   const uint32_t account_id) {
  FriendOnline* side =
      is_account ? OnlineByAccount(account_id) : Online(character_id);
  return side != nullptr && side->loaded() ? side : nullptr;
}

FriendService::FriendOnline* FriendService::OnlineByName(
    const std::string_view name) {
  const auto named = online_by_name_.find(MakeNameKey(name));
  return named == online_by_name_.end() ? nullptr : Online(named->second);
}

std::optional<FriendLocation> FriendService::VisibleLocation(
    const FriendOnline& online) {
  if (online.messenger_mode == MessengerMode::kOffline) {
    return std::nullopt;
  }
  return online.location;
}

Friend FriendService::MakeEntry(const FriendRecord& record) {
  const FriendOnline* peer = record.is_account
                                 ? OnlineByAccount(record.friend_account_id)
                                 : Online(record.friend_id);
  return MakeFriend(record,
                    peer == nullptr ? std::nullopt : VisibleLocation(*peer));
}

bool FriendService::Holds(const FriendOnline& online,
                          const FriendOnline& other) {
  const FriendRecord* own = online.list.Find(false, other.character_id);
  const FriendRecord* account = online.list.Find(true, other.account_id);
  return (own != nullptr && own->is_friend()) ||
         (account != nullptr && account->is_friend());
}

void FriendService::EraseOnline(const uint32_t character_id) {
  const auto found = online_.find(character_id);
  if (found == online_.end()) {
    return;
  }
  if (const auto account = online_by_account_.find(found->second.account_id);
      account != online_by_account_.end() && account->second == character_id) {
    online_by_account_.erase(account);
  }
  if (const auto named = online_by_name_.find(MakeNameKey(found->second.name));
      named != online_by_name_.end() && named->second == character_id) {
    online_by_name_.erase(named);
  }
  online_.erase(found);
}

void FriendService::Deliver(
    const FriendOnline& online,
    const std::shared_ptr<const net::OutPacket>& packet) {
  const uint8_t channel_id = online.location.channel_id;
  if (!online.on_channel() || channel_id >= mailboxes_.size() ||
      mailboxes_[channel_id] == nullptr) {
    return;
  }
  mailboxes_[channel_id]->Post(
      FriendDelivery{.character_id = online.character_id, .packet = packet});
}

void FriendService::Send(const FriendOnline& online, net::OutPacket packet) {
  Deliver(online, std::make_shared<const net::OutPacket>(std::move(packet)));
}

void FriendService::SendSingle(const FriendOnline& online,
                               const FriendRecord& record) {
  Send(online, packets::SendSingleFriendInfo(MakeEntry(record)));
}

void FriendService::SendList(const FriendOnline& online) {
  if (!online.on_channel()) {
    return;
  }
  const std::span records = std::span(online.list.records())
                                .first(std::min(online.list.records().size(),
                                                constants::kMaxFriendEntries));
  std::vector<Friend> entries;
  entries.reserve(records.size());
  for (const FriendRecord& record : records) {
    entries.push_back(MakeEntry(record));
  }
  Send(online, packets::SetMessengerMode(online.messenger_mode));
  Send(online, packets::LoadFriendDone(entries));
}

void FriendService::Notify(const FriendOnline& online, const bool shown_online,
                           const uint8_t alarm) {
  const int32_t channel_id = shown_online ? int32_t{online.location.channel_id}
                                          : constants::kFriendOfflineChannel;
  const bool in_shop = shown_online && online.location.cash_shop();
  const auto character_packet =
      std::make_shared<const net::OutPacket>(packets::FriendNotify(
          packets::FriendNotifyInfo{.friend_id = online.character_id,
                                    .friend_account_id = 0,
                                    .in_shop = in_shop,
                                    .channel_id = channel_id,
                                    .alarm = alarm,
                                    .name = {}}));
  const auto account_packet = std::make_shared<const net::OutPacket>(
      packets::FriendNotify(packets::FriendNotifyInfo{
          .friend_id = online.character_id,
          .friend_account_id = online.account_id,
          .in_shop = in_shop,
          .channel_id = channel_id,
          .alarm = alarm,
          .name = shown_online ? std::string_view(online.name)
                               : std::string_view{}}));
  for (const FriendRecord& record : online.list.records()) {
    if (!record.is_friend()) {
      continue;
    }
    const FriendOnline* peer = PeerOf(record);
    if (peer == nullptr || !Holds(*peer, online)) {
      continue;
    }
    Deliver(*peer, record.is_account ? account_packet : character_packet);
  }
}

FriendChatRecipients FriendService::Recipients(const FriendOnline& speaker) {
  FriendChatRecipients recipients;
  for (const FriendRecord& record : speaker.list.records()) {
    if (!record.is_friend()) {
      continue;
    }
    const FriendOnline* peer = PeerOf(record);
    if (peer != nullptr && peer->on_channel() &&
        peer->messenger_mode == MessengerMode::kOnline &&
        Holds(*peer, speaker)) {
      recipients.Add(peer->character_id);
    }
  }
  return recipients;
}

void FriendService::OnUserEnter(FriendCharacter character) {
  Submit([this, character = std::move(character)] {
    FriendOnline* online = Online(character.character_id);
    if (online != nullptr) {
      online->location = FriendLocation{.channel_id = character.channel_id,
                                        .place = FriendPlace::kChannel};
      online->friend_max = character.friend_max;
      online->star.presence = character.star_planet;
      if (online->loaded()) {
        SendList(*online);
        if (online->messenger_mode == MessengerMode::kOnline) {
          Notify(*online, true, constants::kFriendNotifyAlarm);
        }
      }
      return;
    }
    FriendOnline entry;
    entry.character_id = character.character_id;
    entry.account_id = character.account_id;
    entry.name = character.name;
    entry.location.channel_id = character.channel_id;
    entry.friend_max = character.friend_max;
    entry.star.presence = character.star_planet;
    online_by_account_.insert_or_assign(character.account_id,
                                        character.character_id);
    online_by_name_.insert_or_assign(MakeNameKey(character.name),
                                     character.character_id);
    FriendOnline& inserted =
        online_.insert_or_assign(character.character_id, std::move(entry))
            .first->second;
    BeginLoad(inserted);
    BeginStarLoad(inserted);
  });
}

void FriendService::BeginLoad(FriendOnline& online) {
  online.load_id = next_load_id_++;
  const db::FriendLoadRequest request{
      .world_id = world_id_,
      .character_id = online.character_id,
      .account_id = online.account_id,
      .expired_before = util::NowUnixMillis() - kFriendRequestTimeoutMillis};
  database_.Run(
      uint64_t{world_id_} + 3, context_.get_executor(),
      [request](db::Connection& connection) {
        return db::LoadFriends(connection, request);
      },
      [this, character_id = online.character_id,
       load_id = online.load_id](const db::Result<db::FriendLoad>& load) {
        if (!load) {
          util::LogError("[Friend] Character {} list was not loaded: {}",
                         character_id, load.error().message);
          return;
        }
        OnLoaded(character_id, load_id, *load);
      });
}

void FriendService::OnLoaded(const uint32_t character_id,
                             const uint64_t load_id,
                             const db::FriendLoad& load) {
  FriendOnline* online = Online(character_id);
  if (online == nullptr || online->load_id != load_id) {
    return;
  }
  online->list.Reserve(load.friends.size() + load.account_friends.size());
  for (const db::FriendRow& row : load.friends) {
    online->list.Insert(MakeRecord(row));
  }
  for (const db::AccountFriendRow& row : load.account_friends) {
    online->list.Insert(MakeRecord(row));
  }
  online->messenger_mode = static_cast<MessengerMode>(load.messenger_mode);
  online->state = ListState::kLoaded;
  ShowOwnCharacter(*online);
  SendList(*online);
  if (online->messenger_mode == MessengerMode::kOnline) {
    Notify(*online, true,
           online->location.cash_shop() ? constants::kFriendNotifyNoAlarm
                                        : constants::kFriendNotifyAlarm);
  }
}

void FriendService::ShowOwnCharacter(const FriendOnline& online) {
  for (const FriendRecord& record : online.list.records()) {
    FriendOnline* peer = PeerOf(record);
    if (peer == nullptr) {
      continue;
    }
    FriendRecord* shown = peer->list.Find(
        record.is_account,
        record.is_account ? online.account_id : online.character_id);
    if (shown == nullptr) {
      continue;
    }
    if (shown->friend_id == online.character_id) {
      if (shown->name.view() != online.name) {
        shown->name.assign(online.name);
        SendSingle(*peer, *shown);
      }
    } else if (record.is_account && !shown->converted) {
      shown->friend_id = online.character_id;
      shown->name.assign(online.name);
    }
  }
}

void FriendService::OnUserMigrate(const uint32_t character_id,
                                  const bool cash_shop) {
  Submit([this, character_id, cash_shop] {
    FriendOnline* online = Online(character_id);
    if (online == nullptr) {
      return;
    }
    online->location.place =
        cash_shop ? FriendPlace::kCashShop : FriendPlace::kInTransit;
    if (cash_shop && online->loaded() &&
        online->messenger_mode == MessengerMode::kOnline) {
      Notify(*online, true, constants::kFriendNotifyNoAlarm);
    }
  });
}

void FriendService::OnUserLeave(const uint32_t character_id) {
  Submit([this, character_id] {
    const FriendOnline* online = OnlineLoaded(character_id);
    if (online != nullptr && online->messenger_mode == MessengerMode::kOnline) {
      Notify(*online, false, constants::kFriendNotifyNoAlarm);
    }
    EraseOnline(character_id);
  });
}

void FriendService::OnFriendMaxChanged(const uint32_t character_id,
                                       const uint8_t friend_max) {
  Submit([this, character_id, friend_max] {
    if (FriendOnline* online = Online(character_id)) {
      online->friend_max = friend_max;
    }
  });
}

void FriendService::OnCharacterDeleted(const uint32_t character_id) {
  Submit([this, character_id] {
    for (auto& [id, online] : online_) {
      if (online.loaded() && online.list.Find(false, character_id) != nullptr) {
        online.list.Erase(false, character_id);
        Send(online, packets::DeleteFriendDone(false, character_id));
      }
      if (const StarFriendRecord* star = online.star.list.Find(character_id)) {
        const StarFriendRecord removed = *star;
        online.star.list.Erase(character_id);
        Send(online,
             packets::DeleteStarFriendDone(removed.name.view(), removed.flag));
      }
    }
    database_.Run(
        uint64_t{world_id_} + 3, context_.get_executor(),
        [world_id = world_id_, character_id](db::Connection& connection) {
          return db::RepointAccountFriends(connection, world_id, character_id);
        },
        [this, character_id](
            const db::Result<std::vector<db::FriendRepoint>>& repoints) {
          if (!repoints) {
            util::LogError("[Friend] Character {} was not repointed: {}",
                           character_id, repoints.error().message);
            return;
          }
          ApplyRepoints(*repoints);
        });
  });
}

void FriendService::ApplyRepoints(
    const std::vector<db::FriendRepoint>& repoints) {
  for (const db::FriendRepoint& repoint : repoints) {
    FriendOnline* owner = SideOf(true, 0, repoint.account_id);
    if (owner == nullptr) {
      continue;
    }
    FriendRecord* record = owner->list.Find(true, repoint.friend_account_id);
    if (record == nullptr) {
      continue;
    }
    if (repoint.friend_id == 0) {
      owner->list.Erase(true, repoint.friend_account_id);
      Send(*owner, packets::DeleteFriendDone(true, repoint.friend_account_id));
      continue;
    }
    record->friend_id = repoint.friend_id;
    record->name = repoint.name;
    record->converted = false;
    SendSingle(*owner, *record);
  }
}

void FriendService::LoadFriend(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    if (const FriendOnline* online = OnlineLoaded(character_id)) {
      SendList(*online);
    }
  });
}

void FriendService::LoadAccountIds(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    const FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    std::vector<packets::FriendAccountId> friends;
    friends.reserve(online->list.records().size());
    for (const FriendRecord& record : online->list.records()) {
      if (record.flag == FriendFlag::kFriend) {
        friends.push_back({.character_id = record.friend_id,
                           .account_id = record.friend_account_id});
      }
    }
    Send(*online, packets::LoadAccountIdOfCharacterFriendResult(friends));
  });
}

void FriendService::SetFriend(const uint32_t character_id,
                              SetFriendRequest request,
                              const FriendInviter inviter) {
  SubmitClientRequest([this, character_id, request = std::move(request),
                       inviter] {
    FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const FriendRecord* record = online->list.FindByName(request.name);
    if (record == nullptr || !record->is_friend()) {
      NewRequest(*online, request, inviter);
      return;
    }
    const db::FriendGroup group = MakeGroup(request.group);
    if (request.is_account && !record->is_account && record->group == group) {
      Convert(*online, *record, request.nick, inviter);
      return;
    }
    MoveGroup(*online, *record, group.view(), request.memo);
  });
}

void FriendService::MoveGroup(FriendOnline& online, const FriendRecord& record,
                              const std::string_view group,
                              const std::string_view memo) {
  const db::FriendGroup stored_group = MakeGroup(group);
  std::optional<db::FriendMemo> stored_memo;
  if (!memo.empty()) {
    stored_memo = util::MakeFixedString<db::kFriendMemoColumnSize>(memo);
  }
  const PairChange pair{.is_account = record.is_account,
                        .own_character = online.character_id,
                        .own_account = online.account_id,
                        .friend_character = record.friend_id,
                        .friend_account = record.friend_account_id,
                        .requested_at = 0};
  database_.Run(
      uint64_t{world_id_} + 3, context_.get_executor(),
      [world_id = world_id_, pair, stored_group,
       stored_memo](db::Connection& connection) {
        return pair.is_account
                   ? db::SetAccountFriendGroup(
                         connection, world_id, pair.own_account,
                         pair.friend_account, stored_group, stored_memo)
                   : db::SetFriendGroup(connection, pair.own_character,
                                        pair.friend_character, stored_group,
                                        stored_memo);
      },
      [this, pair, stored_group, stored_memo](const db::Status& status) {
        FriendOnline* owner = OnlineLoaded(pair.own_character);
        if (owner == nullptr) {
          return;
        }
        FriendRecord* changed = owner->list.Find(
            pair.is_account,
            pair.is_account ? pair.friend_account : pair.friend_character);
        if (!status || changed == nullptr) {
          Send(*owner,
               packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
          return;
        }
        changed->group = stored_group;
        if (stored_memo) {
          changed->memo = std::string(stored_memo->view());
        }
        SendSingle(*owner, *changed);
      });
}

bool FriendService::TakeNewRequestSlot(FriendOnline& online,
                                       const std::string_view name) {
  const FriendClock::time_point now = FriendClock::now();
  if (now - online.last_new_request < constants::kFriendRequestInterval ||
      online.in_flight_count >= online.in_flight.size()) {
    Send(online,
         packets::FriendResultCode(FriendResult::kFriendRequestTooSoon));
    return false;
  }
  online.last_new_request = now;
  const std::span in_flight =
      std::span(online.in_flight).first(online.in_flight_count);
  if (std::ranges::any_of(in_flight, [name](const db::FriendName& target) {
        return util::EqualsIgnoreCase(target.view(), name);
      })) {
    Send(online, packets::FriendResultCode(
                     FriendResult::kSetFriendRemainCharacterFriend));
    return false;
  }
  online.in_flight[online.in_flight_count].assign(name);
  ++online.in_flight_count;
  return true;
}

void FriendService::ReleaseInFlight(const uint32_t character_id,
                                    const db::FriendName& name) {
  FriendOnline* online = Online(character_id);
  if (online == nullptr) {
    return;
  }
  const std::span in_flight =
      std::span(online->in_flight).first(online->in_flight_count);
  const auto found = std::ranges::find(in_flight, name);
  if (found != in_flight.end()) {
    --online->in_flight_count;
    *found = online->in_flight[online->in_flight_count];
  }
}

void FriendService::RefuseNewRequest(const uint32_t character_id,
                                     const db::FriendRequestOutcome outcome) {
  if (const FriendOnline* online = OnlineLoaded(character_id)) {
    Send(*online, packets::FriendResultCode(ResultOf(outcome)));
  }
}

void FriendService::NewRequest(FriendOnline& online,
                               const SetFriendRequest& request,
                               const FriendInviter inviter) {
  if (util::EqualsIgnoreCase(request.name, online.name)) {
    Send(online, packets::FriendResultCode(FriendResult::kSetFriendCantSelf));
    return;
  }
  if (online.list.CountNonRequest() >= online.friend_max) {
    Send(online, packets::FriendResultCode(FriendResult::kSetFriendFullMe));
    return;
  }
  if (!TakeNewRequestSlot(online, request.name)) {
    return;
  }
  db::FriendRequestWrite write{
      .world_id = world_id_,
      .requester = {.character_id = online.character_id,
                    .account_id = online.account_id},
      .requester_max = online.friend_max,
      .target_name =
          util::MakeFixedString<db::kFriendNameColumnSize>(request.name),
      .is_account = request.is_account,
      .group = MakeGroup(request.group),
      .nick = util::MakeFixedString<db::kFriendNickColumnSize>(
          request.nick.empty() ? request.name : request.nick),
      .requester_nick =
          util::MakeFixedString<db::kFriendNickColumnSize>(online.name),
      .memo = util::MakeFixedString<db::kFriendMemoColumnSize>(request.memo),
      .requested_at = util::NowUnixMillis(),
      .online_target_id = 0,
      .online_target_max = 0};
  if (const auto named = online_by_name_.find(MakeNameKey(request.name));
      named != online_by_name_.end()) {
    if (const FriendOnline* target = Online(named->second)) {
      write.online_target_id = target->character_id;
      write.online_target_max = target->friend_max;
    }
  }
  database_.Run(
      uint64_t{world_id_} + 3, context_.get_executor(),
      [write](db::Connection& connection) {
        return db::CreateFriendRequest(connection, write);
      },
      [this, write, inviter, requester_name = online.name](
          const db::Result<db::FriendRequestResult>& result) {
        const uint32_t character_id = write.requester.character_id;
        ReleaseInFlight(character_id, write.target_name);
        if (!result) {
          util::LogError("[Friend] A request of {} failed: {}", character_id,
                         result.error().message);
          if (const FriendOnline* own = OnlineLoaded(character_id)) {
            Send(*own,
                 packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
          }
          return;
        }
        if (result->outcome != db::FriendRequestOutcome::kCreated) {
          RefuseNewRequest(character_id, result->outcome);
          return;
        }
        AddRequestPair(write, result->target, inviter, requester_name);
      });
}

void FriendService::AddRequestPair(const db::FriendRequestWrite& write,
                                   const db::FriendTarget& target,
                                   const FriendInviter inviter,
                                   const std::string_view requester_name) {
  if (FriendOnline* own = OnlineLoaded(write.requester.character_id)) {
    FriendRecord record{.friend_id = target.id,
                        .friend_account_id = target.account_id,
                        .name = target.name,
                        .is_account = write.is_account,
                        .converted = false,
                        .flag = write.is_account
                                    ? FriendFlag::kAccountRequestSent
                                    : FriendFlag::kRequestSent,
                        .requested_at = write.requested_at,
                        .group = write.group,
                        .nick = write.nick,
                        .memo = std::string(write.memo.view())};
    Send(*own, packets::SetFriendDone(target.name.view()));
    SendSingle(*own, record);
    own->list.Insert(std::move(record));
  }
  FriendOnline* peer = SideOf(write.is_account, target.id, target.account_id);
  if (peer == nullptr) {
    return;
  }
  FriendRecord record{
      .friend_id = write.requester.character_id,
      .friend_account_id = write.requester.account_id,
      .name = util::MakeFixedString<db::kFriendNameColumnSize>(requester_name),
      .is_account = write.is_account,
      .converted = false,
      .flag = write.is_account ? FriendFlag::kAccountRequestReceived
                               : FriendFlag::kRequestReceived,
      .requested_at = write.requested_at,
      .group = MakeGroup({}),
      .nick = write.requester_nick,
      .memo = {}};
  Send(*peer, packets::FriendInvite(packets::FriendInviteInfo{
                  .is_account = write.is_account,
                  .inviter_id = write.requester.character_id,
                  .inviter_account_id = write.requester.account_id,
                  .inviter_name = requester_name,
                  .inviter = inviter,
                  .entry = MakeFriend(record, std::nullopt)}));
  peer->list.Insert(std::move(record));
}

void FriendService::AcceptFriend(const uint32_t character_id,
                                 const bool is_account, const uint32_t id) {
  SubmitClientRequest([this, character_id, is_account, id] {
    FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const FriendRecord* record = online->list.Find(is_account, id);
    if (record == nullptr || !record->is_incoming() ||
        IsExpired(*record, util::NowUnixMillis())) {
      Send(*online,
           packets::FriendResultUnknown(FriendResult::kAcceptFriendUnknown));
      return;
    }
    // A received account request already counts in CountNonRequest
    const size_t after_accept =
        online->list.CountNonRequest() + (is_account ? 0 : 1);
    if (after_accept > online->friend_max) {
      Send(*online, packets::FriendResultCode(FriendResult::kSetFriendFullMe));
      return;
    }
    const PairChange pair{.is_account = is_account,
                          .own_character = character_id,
                          .own_account = online->account_id,
                          .friend_character = record->friend_id,
                          .friend_account = record->friend_account_id,
                          .requested_at = 0};
    database_.Run(
        uint64_t{world_id_} + 3, context_.get_executor(),
        [world_id = world_id_, pair](db::Connection& connection) {
          return pair.is_account
                     ? db::AcceptAccountFriend(connection, world_id,
                                               pair.own_account,
                                               pair.friend_account)
                     : db::AcceptFriend(connection, pair.own_character,
                                        pair.friend_character);
        },
        [this, pair](const db::Result<db::FriendPairOutcome>& outcome) {
          if (outcome && *outcome == db::FriendPairOutcome::kDone) {
            ApplyAccept(pair);
          } else if (const FriendOnline* own =
                         OnlineLoaded(pair.own_character)) {
            Send(*own, packets::FriendResultUnknown(
                           FriendResult::kAcceptFriendUnknown));
          }
        });
  });
}

void FriendService::ApplyAccept(const PairChange& pair) {
  const FriendFlag flag =
      pair.is_account ? FriendFlag::kAccountFriend : FriendFlag::kFriend;
  const auto accept = [this, flag, is_account = pair.is_account](
                          FriendOnline* online, const uint32_t key) {
    if (online == nullptr) {
      return;
    }
    FriendRecord* record = online->list.Find(is_account, key);
    if (record == nullptr) {
      return;
    }
    record->flag = flag;
    record->requested_at = 0;
    record->converted = false;
    SendSingle(*online, *record);
  };
  accept(SideOf(pair.is_account, pair.own_character, pair.own_account),
         pair.is_account ? pair.friend_account : pair.friend_character);
  accept(SideOf(pair.is_account, pair.friend_character, pair.friend_account),
         pair.is_account ? pair.own_account : pair.own_character);
}

void FriendService::DeleteFriend(const uint32_t character_id,
                                 const bool is_account, const uint32_t id) {
  SubmitClientRequest([this, character_id, is_account, id] {
    const FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const FriendRecord* record = online->list.Find(is_account, id);
    if (record == nullptr) {
      Send(*online,
           packets::FriendResultUnknown(FriendResult::kDeleteFriendUnknown));
      return;
    }
    const PairChange pair{.is_account = is_account,
                          .own_character = character_id,
                          .own_account = online->account_id,
                          .friend_character = record->friend_id,
                          .friend_account = record->friend_account_id,
                          .requested_at = 0};
    database_.Run(
        uint64_t{world_id_} + 3, context_.get_executor(),
        [world_id = world_id_, pair](db::Connection& connection) {
          return pair.is_account
                     ? db::DeleteAccountFriendPair(connection, world_id,
                                                   pair.own_account,
                                                   pair.friend_account)
                     : db::DeleteFriendPair(connection, pair.own_character,
                                            pair.friend_character);
        },
        [this, pair](const db::Status& status) {
          if (!status) {
            if (const FriendOnline* own = OnlineLoaded(pair.own_character)) {
              Send(*own, packets::FriendResultUnknown(
                             FriendResult::kDeleteFriendUnknown));
            }
            return;
          }
          const auto remove = [this, is_account = pair.is_account](
                                  FriendOnline* online, const uint32_t key) {
            if (online != nullptr &&
                online->list.Find(is_account, key) != nullptr) {
              online->list.Erase(is_account, key);
              Send(*online, packets::DeleteFriendDone(is_account, key));
            }
          };
          remove(SideOf(pair.is_account, pair.own_character, pair.own_account),
                 pair.is_account ? pair.friend_account : pair.friend_character);
          remove(SideOf(pair.is_account, pair.friend_character,
                        pair.friend_account),
                 pair.is_account ? pair.own_account : pair.own_character);
        });
  });
}

void FriendService::RefuseFriend(const uint32_t character_id,
                                 const bool is_account, const uint32_t id) {
  SubmitClientRequest([this, character_id, is_account, id] {
    const FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const FriendRecord* record = online->list.Find(is_account, id);
    if (record == nullptr || !record->is_incoming()) {
      return;
    }
    const PairChange pair{.is_account = is_account,
                          .own_character = character_id,
                          .own_account = online->account_id,
                          .friend_character = record->friend_id,
                          .friend_account = record->friend_account_id,
                          .requested_at = 0};
    database_.Run(
        uint64_t{world_id_} + 3, context_.get_executor(),
        [world_id = world_id_, pair](
            db::Connection& connection) -> db::Result<db::FriendCancelResult> {
          if (pair.is_account) {
            return db::CancelAccountFriendRequest(connection, world_id,
                                                  pair.own_account,
                                                  pair.friend_account, 0, true);
          }
          auto outcome = db::CancelFriendRequest(
              connection, pair.own_character, pair.friend_character, 0, true);
          if (!outcome) {
            return std::unexpected(std::move(outcome.error()));
          }
          return db::FriendCancelResult{.outcome = *outcome};
        },
        [this, pair](const db::Result<db::FriendCancelResult>& result) {
          if (!result) {
            util::LogError("[Friend] A refusal of {} failed: {}",
                           pair.own_character, result.error().message);
            return;
          }
          FinishCancel(pair, *result, true);
        });
  });
}

bool FriendService::EndRequest(FriendOnline& online, const PairChange& pair,
                               const uint32_t key,
                               const uint32_t restored_character) {
  const FriendRecord* found = online.list.Find(pair.is_account, key);
  if (found == nullptr || (!found->is_incoming() && !found->is_outgoing()) ||
      (pair.requested_at != 0 && found->requested_at != pair.requested_at)) {
    return false;
  }
  FriendRecord record = *found;
  online.list.Erase(pair.is_account, key);
  Send(online, packets::DeleteFriendDone(pair.is_account, key));
  if (restored_character != online.character_id) {
    return true;
  }
  record.is_account = false;
  record.converted = false;
  record.flag = FriendFlag::kFriend;
  record.requested_at = 0;
  record.nick = {};
  SendSingle(online, record);
  online.list.Insert(std::move(record));
  return true;
}

void FriendService::FinishCancel(const PairChange& pair,
                                 const db::FriendCancelResult& result,
                                 const bool refused) {
  FriendOnline* own =
      SideOf(pair.is_account, pair.own_character, pair.own_account);
  FriendOnline* peer =
      SideOf(pair.is_account, pair.friend_character, pair.friend_account);
  const std::string refuser_name = own == nullptr ? std::string() : own->name;
  bool ended = false;
  if (own != nullptr) {
    ended = EndRequest(
        *own, pair,
        pair.is_account ? pair.friend_account : pair.friend_character,
        result.own_character);
  }
  if (peer == nullptr) {
    return;
  }
  if (refused && ended && !refuser_name.empty()) {
    Send(*peer, packets::FriendRequestDeclined(refuser_name));
  }
  EndRequest(*peer, pair,
             pair.is_account ? pair.own_account : pair.own_character,
             result.friend_character);
}

void FriendService::Convert(FriendOnline& online, const FriendRecord& record,
                            const std::string_view nick,
                            const FriendInviter inviter) {
  if (record.is_account || !record.is_friend()) {
    Send(online, packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
    return;
  }
  if (!TakeNewRequestSlot(online, record.name.view())) {
    return;
  }
  const PairChange pair{.is_account = false,
                        .own_character = online.character_id,
                        .own_account = online.account_id,
                        .friend_character = record.friend_id,
                        .friend_account = record.friend_account_id,
                        .requested_at = util::NowUnixMillis()};
  const db::FriendConvertWrite write{
      .world_id = world_id_,
      .requester = {.character_id = pair.own_character,
                    .account_id = pair.own_account},
      .requester_max = online.friend_max,
      .target = {.character_id = pair.friend_character,
                 .account_id = pair.friend_account},
      .nick = util::MakeFixedString<db::kFriendNickColumnSize>(
          nick.empty() ? record.name.view() : nick),
      .requester_nick =
          util::MakeFixedString<db::kFriendNickColumnSize>(online.name),
      .requested_at = pair.requested_at};
  database_.Run(
      uint64_t{world_id_} + 3, context_.get_executor(),
      [write](db::Connection& connection) {
        return db::ConvertAccountFriend(connection, write);
      },
      [this, pair, write, inviter, record, requester_name = online.name](
          const db::Result<db::FriendRequestOutcome>& outcome) {
        ReleaseInFlight(pair.own_character, record.name);
        if (!outcome) {
          util::LogError("[Friend] A conversion of {} failed: {}",
                         pair.own_character, outcome.error().message);
          if (const FriendOnline* own = OnlineLoaded(pair.own_character)) {
            Send(*own,
                 packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
          }
          return;
        }
        if (*outcome != db::FriendRequestOutcome::kCreated) {
          RefuseNewRequest(pair.own_character, *outcome);
          return;
        }
        ApplyConvert(pair, record, write.nick.view(), inviter, requester_name);
      });
}

// A client must never hold a character and an account entry of one id
void FriendService::ApplyConvert(const PairChange& pair,
                                 const FriendRecord& own_record,
                                 const std::string_view nick,
                                 const FriendInviter inviter,
                                 const std::string_view requester_name) {
  if (FriendOnline* own = OnlineLoaded(pair.own_character)) {
    own->list.Erase(false, pair.friend_character);
    Send(*own, packets::DeleteFriendDone(false, pair.friend_character));
    FriendRecord record = own_record;
    record.is_account = true;
    record.converted = true;
    record.flag = FriendFlag::kAccountRequestSent;
    record.requested_at = pair.requested_at;
    record.nick.assign(nick);
    SendSingle(*own, record);
    own->list.Insert(std::move(record));
  }
  FriendOnline* peer = SideOf(true, 0, pair.friend_account);
  if (peer == nullptr) {
    return;
  }
  FriendRecord record{
      .friend_id = pair.own_character,
      .friend_account_id = pair.own_account,
      .name = util::MakeFixedString<db::kFriendNameColumnSize>(requester_name),
      .is_account = true,
      .converted = true,
      .flag = FriendFlag::kAccountRequestReceived,
      .requested_at = pair.requested_at,
      .group = MakeGroup({}),
      .nick = util::MakeFixedString<db::kFriendNickColumnSize>(requester_name),
      .memo = {}};
  if (const FriendRecord* old = peer->list.Find(false, pair.own_character);
      old != nullptr && peer->character_id == pair.friend_character) {
    record.group = old->group;
    record.memo = old->memo;
    peer->list.Erase(false, pair.own_character);
    Send(*peer, packets::DeleteFriendDone(false, pair.own_character));
  }
  Send(*peer, packets::FriendInvite(packets::FriendInviteInfo{
                  .is_account = true,
                  .inviter_id = pair.own_character,
                  .inviter_account_id = pair.own_account,
                  .inviter_name = requester_name,
                  .inviter = inviter,
                  .entry = MakeFriend(record, std::nullopt)}));
  peer->list.Insert(std::move(record));
}

void FriendService::ConvertAccountFriend(const uint32_t character_id,
                                         const uint32_t friend_id,
                                         const FriendInviter inviter) {
  SubmitClientRequest([this, character_id, friend_id, inviter] {
    FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const FriendRecord* record = online->list.Find(false, friend_id);
    if (record == nullptr) {
      Send(*online,
           packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
      return;
    }
    Convert(*online, *record, {}, inviter);
  });
}

void FriendService::ModifyFriend(const uint32_t character_id,
                                 ModifyFriendRequest request) {
  SubmitClientRequest([this, character_id, request = std::move(request)] {
    const FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const uint32_t key =
        request.is_account ? request.friend_account_id : request.friend_id;
    if (online->list.Find(request.is_account, key) == nullptr) {
      Send(*online,
           packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
      return;
    }
    const db::FriendNick nick =
        util::MakeFixedString<db::kFriendNickColumnSize>(request.nick);
    const db::FriendMemo memo =
        util::MakeFixedString<db::kFriendMemoColumnSize>(request.memo);
    database_.Run(
        uint64_t{world_id_} + 3, context_.get_executor(),
        [world_id = world_id_, is_account = request.is_account, character_id,
         account_id = online->account_id, key, nick,
         memo](db::Connection& connection) {
          return is_account
                     ? db::SetAccountFriendNickMemo(connection, world_id,
                                                    account_id, key, nick, memo)
                     : db::SetFriendMemo(connection, character_id, key, memo);
        },
        [this, is_account = request.is_account, character_id, key, nick,
         memo](const db::Status& status) {
          FriendOnline* owner = OnlineLoaded(character_id);
          if (owner == nullptr) {
            return;
          }
          FriendRecord* record = owner->list.Find(is_account, key);
          if (!status || record == nullptr) {
            Send(*owner,
                 packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
            return;
          }
          if (is_account) {
            record->nick = nick;
          }
          record->memo = std::string(memo.view());
          SendSingle(*owner, *record);
        });
  });
}

void FriendService::ModifyFriendGroup(const uint32_t character_id,
                                      const bool is_account, const uint32_t id,
                                      std::string group) {
  SubmitClientRequest(
      [this, character_id, is_account, id, group = std::move(group)] {
        FriendOnline* online = OnlineLoaded(character_id);
        if (online == nullptr) {
          return;
        }
        const FriendRecord* record = online->list.Find(is_account, id);
        if (record == nullptr) {
          Send(*online,
               packets::FriendResultUnknown(FriendResult::kSetFriendUnknown));
          return;
        }
        MoveGroup(*online, *record, group, {});
      });
}

void FriendService::SetMessengerMode(const uint32_t character_id,
                                     const MessengerMode mode) {
  SubmitClientRequest([this, character_id, mode] {
    FriendOnline* online = OnlineLoaded(character_id);
    if (online == nullptr || online->messenger_mode == mode) {
      return;
    }
    online->messenger_mode = mode;
    database_.Run(uint64_t{world_id_} + 3,
                  [character_id, mode](db::Connection& connection) {
                    return db::SetMessengerMode(connection, character_id,
                                                std::to_underlying(mode));
                  });
    Send(*online, packets::SetMessengerMode(mode));
    const bool shown_online = mode == MessengerMode::kOnline;
    Notify(*online, shown_online,
           shown_online ? constants::kFriendNotifyAlarm
                        : constants::kFriendNotifyNoAlarm);
  });
}

void FriendService::Chat(const uint32_t character_id,
                         const FriendChatRecipients ids, std::string text) {
  SubmitClientRequest([this, character_id, ids, text = std::move(text)] {
    const FriendOnline* speaker = OnlineLoaded(character_id);
    if (speaker == nullptr) {
      return;
    }
    const FriendChatRecipients recipients = Recipients(*speaker);
    const auto packet = std::make_shared<const net::OutPacket>(
        net::packets::field::GroupMessage(
            net::packets::field::GroupMessageType::kFriend, speaker->name,
            text));
    for (const uint32_t id :
         std::span(recipients.ids).first(recipients.count)) {
      if (const FriendOnline* peer = Online(id);
          peer != nullptr && ids.Has(id)) {
        Deliver(*peer, packet);
      }
    }
  });
}

void FriendService::GetFriendChatRecipients(
    const uint32_t character_id,
    std::function<void(FriendChatRecipients)> reply) {
  SubmitClientRequest([this, character_id, reply = std::move(reply)] {
    const FriendOnline* speaker = OnlineLoaded(character_id);
    reply(speaker == nullptr ? FriendChatRecipients{} : Recipients(*speaker));
  });
}

bool FriendService::GetFriendIds(const uint32_t character_id,
                                 std::function<void(FriendIds)> reply) {
  return SubmitClientRequest([this, character_id, reply = std::move(reply)] {
    FriendIds ids;
    if (const FriendOnline* online = OnlineLoaded(character_id)) {
      for (const FriendRecord& record : online->list.records()) {
        if (!record.is_friend()) {
          continue;
        }
        if (record.is_account && ids.account_count < ids.account_ids.size()) {
          ids.account_ids[ids.account_count++] = record.friend_account_id;
        } else if (!record.is_account &&
                   ids.character_count < ids.character_ids.size()) {
          ids.character_ids[ids.character_count++] = record.friend_id;
        }
      }
    }
    reply(ids);
  });
}

void FriendService::SendFriendChat(const uint32_t character_id,
                                   const FriendChatRecipients ids,
                                   std::string text) {
  SubmitClientRequest([this, character_id, ids, text = std::move(text)] {
    const FriendOnline* speaker = Online(character_id);
    if (speaker == nullptr) {
      return;
    }
    const auto packet = std::make_shared<const net::OutPacket>(
        net::packets::field::GroupMessage(
            net::packets::field::GroupMessageType::kFriend, speaker->name,
            text));
    for (const uint32_t id : std::span(ids.ids).first(ids.count)) {
      if (const FriendOnline* peer = Online(id)) {
        Deliver(*peer, packet);
      }
    }
  });
}

bool FriendService::Whisper(const uint32_t character_id, std::string target,
                            std::string text, const bool is_admin) {
  return SubmitClientRequest([this, character_id, target = std::move(target),
                              text = std::move(text), is_admin] {
    const FriendOnline* sender = Online(character_id);
    if (sender == nullptr) {
      return;
    }
    FriendOnline* peer = OnlineByName(target);
    const bool delivered = peer != nullptr && peer->on_channel();
    if (delivered) {
      peer->last_whisper_from = character_id;
      Send(*peer,
           net::packets::field::WhisperMessage(
               sender->name, sender->location.channel_id, is_admin, text));
    }
    Send(*sender, net::packets::field::WhisperResult(
                      net::packets::field::WhisperType::kWhisperResult,
                      delivered ? std::string_view(peer->name)
                                : std::string_view(target),
                      delivered));
  });
}

bool FriendService::FindCharacter(
    const uint32_t character_id, std::string target,
    const net::packets::field::WhisperType reply) {
  return SubmitClientRequest(
      [this, character_id, target = std::move(target), reply] {
        using net::packets::field::WhisperFindResult;
        const FriendOnline* asker = Online(character_id);
        if (asker == nullptr) {
          return;
        }
        const FriendOnline* peer = OnlineByName(target);
        if (peer == nullptr || peer->location.in_transit()) {
          Send(*asker, net::packets::field::WhisperFound(
                           reply, target, WhisperFindResult::kNotFound));
          return;
        }
        if (peer->location.cash_shop()) {
          Send(*asker, net::packets::field::WhisperFound(
                           reply, peer->name, WhisperFindResult::kCashShop));
          return;
        }
        const uint8_t channel_id = peer->location.channel_id;
        if (channel_id != asker->location.channel_id) {
          Send(*asker,
               net::packets::field::WhisperFound(
                   reply, peer->name, WhisperFindResult::kChannel, channel_id));
          return;
        }
        mailboxes_[channel_id]->Post(FriendFind{.requester_id = character_id,
                                                .target_id = peer->character_id,
                                                .target_name = peer->name,
                                                .reply = reply});
      });
}

void FriendService::RefuseWhisper(const uint32_t character_id,
                                  std::string sender) {
  SubmitClientRequest([this, character_id, sender = std::move(sender)] {
    FriendOnline* online = Online(character_id);
    const FriendOnline* peer = OnlineByName(sender);
    if (online == nullptr || peer == nullptr ||
        online->last_whisper_from != peer->character_id) {
      return;
    }
    online->last_whisper_from = 0;
    Send(*peer, net::packets::field::WhisperBlocked(online->name));
  });
}

void FriendService::Describe(
    const uint32_t character_id, std::string name,
    std::function<void(std::vector<std::string>)> reply) {
  SubmitClientRequest(
      [this, character_id, name = std::move(name), reply = std::move(reply)] {
        uint32_t id = character_id;
        if (!name.empty()) {
          const FriendOnline* named = OnlineByName(name);
          id = named == nullptr ? 0 : named->character_id;
        }
        std::vector<std::string> lines;
        if (const FriendOnline* online = OnlineLoaded(id)) {
          lines.reserve(online->list.records().size() + 1);
          lines.push_back(std::format("{}: {} / {} entries", online->name,
                                      online->list.CountNonRequest(),
                                      online->friend_max));
          for (const FriendRecord& record : online->list.records()) {
            lines.push_back(
                std::format("{} flag {} channel {} group {}",
                            record.name.view(), std::to_underlying(record.flag),
                            MakeEntry(record).channel_id, record.group.view()));
          }
        }
        reply(std::move(lines));
      });
}

}  // namespace lonems::world::friends
