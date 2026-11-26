#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "account/account.h"
#include "db/connection.h"
#include "db/database.h"
#include "db/star_planet_repository.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "net/packets/wvs_context/friend_packet.h"
#include "net/packets/wvs_context/star_friend_packet.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/friends/star_friend.h"

namespace lonems::world::friends {

namespace {

namespace star_packets = net::packets::wvs_context;

constexpr int64_t kStarFriendPointRefreshMillis =
    std::chrono::duration_cast<std::chrono::milliseconds>(
        kStarFriendPointRefresh)
        .count();

struct StarFriendLoadRows {
  std::vector<db::StarFriendRow> friends;
  std::vector<db::StarFriendPointRow> points;
};

// The point rows of one friend carry its Star Point once per game row
void ApplyStarFriendPoints(StarFriendList& list,
                           const std::vector<db::StarFriendPointRow>& rows) {
  for (const db::StarFriendPointRow& row : rows) {
    StarFriendRecord* record = list.Find(row.friend_id);
    if (record == nullptr) {
      continue;
    }
    if (!record->point) {
      record->point.emplace();
    }
    StarFriendPoint& point = *record->point;
    point.star_point = row.star_point;
    point.max_point[game::constants::kStarPlanetRankIndexTotal] =
        row.star_point;
    if (row.game_id != game::constants::kStarPlanetRankIndexTotal &&
        row.game_id < point.max_point.size()) {
      point.max_point[row.game_id] = static_cast<int32_t>(std::clamp<int64_t>(
          row.high_score, 0, std::numeric_limits<int32_t>::max()));
    }
  }
}

}  // namespace

FriendService::FriendOnline* FriendService::OnlineStarLoaded(
    const uint32_t character_id) {
  FriendOnline* online = Online(character_id);
  return online != nullptr && online->star.loaded() ? online : nullptr;
}

bool FriendService::InStarPlanet(const FriendOnline* online) {
  return online != nullptr && online->on_channel() &&
         online->star.presence.in_star_planet;
}

GhFriend FriendService::MakeGhFriend(const uint32_t friend_id,
                                     const uint32_t friend_account_id,
                                     const std::string_view name,
                                     const StarFriendFlag flag) {
  const FriendOnline* peer = Online(friend_id);
  const bool online = InStarPlanet(peer);
  return GhFriend{.hub_id = world_id_,
                  .name = name,
                  .friend_id = friend_id,
                  .friend_account_id = friend_account_id,
                  .flag = flag,
                  .channel_id = online ? int32_t{peer->location.channel_id}
                                       : kStarFriendOfflineChannel,
                  .online = online};
}

std::optional<FriendStarPlanetPointInfo> FriendService::MakePointInfo(
    StarFriendRecord& record, const int64_t now) {
  if (record.flag != StarFriendFlag::kFriend) {
    return std::nullopt;
  }
  if (const FriendOnline* peer = Online(record.friend_id)) {
    record.point = peer->star.presence.point;
  }
  if (!record.point) {
    return std::nullopt;
  }
  return FriendStarPlanetPointInfo{
      .friend_id = record.friend_id,
      .point = *record.point,
      .next_update_time = now + kStarFriendPointRefreshMillis};
}

void FriendService::SendStarList(FriendOnline& online) {
  const int64_t now = util::NowUnixMillis();
  std::vector<StarFriendRecord>& records = online.star.list.records();
  std::vector<GhFriend> friends;
  std::vector<FriendStarPlanetPointInfo> points;
  friends.reserve(records.size());
  points.reserve(records.size());
  for (StarFriendRecord& record : records) {
    friends.push_back(MakeGhFriend(record.friend_id, record.friend_account_id,
                                   record.name.view(), record.flag));
    if (std::optional<FriendStarPlanetPointInfo> point =
            MakePointInfo(record, now)) {
      points.push_back(*point);
    }
  }
  Send(online, star_packets::LoadStarFriendDone(friends, points));
}

void FriendService::SendStarSingle(const FriendOnline& online,
                                   const StarFriendRecord& record) {
  Send(online, star_packets::SendSingleStarFriendInfo(
                   MakeGhFriend(record.friend_id, record.friend_account_id,
                                record.name.view(), record.flag)));
}

void FriendService::BeginStarLoad(FriendOnline& online) {
  online.star.load_id = next_load_id_++;
  database_.Run(
      online.character_id, context_.get_executor(),
      [character_id = online.character_id](
          db::Connection& connection) -> db::Result<StarFriendLoadRows> {
        StarFriendLoadRows rows;
        {
          auto friends = db::LoadStarFriends(connection, character_id);
          if (!friends) {
            return std::unexpected(std::move(friends.error()));
          }
          rows.friends = std::move(*friends);
        }
        auto points = db::LoadStarFriendPoints(
            connection, character_id,
            std::to_underlying(StarFriendFlag::kFriend));
        if (!points) {
          return std::unexpected(std::move(points.error()));
        }
        rows.points = std::move(*points);
        return rows;
      },
      [this, character_id = online.character_id, load_id = online.star.load_id](
          const db::Result<StarFriendLoadRows>& rows) {
        if (!rows) {
          util::LogError("[Friend] Character {} Star list was not loaded: {}",
                         character_id, rows.error().message);
          return;
        }
        OnStarLoaded(character_id, load_id, rows->friends, rows->points);
      });
}

void FriendService::OnStarLoaded(
    const uint32_t character_id, const uint64_t load_id,
    const std::vector<db::StarFriendRow>& rows,
    const std::vector<db::StarFriendPointRow>& points) {
  FriendOnline* online = Online(character_id);
  if (online == nullptr || online->star.load_id != load_id) {
    return;
  }
  StarFriendList& list = online->star.list;
  list.records().reserve(rows.size());
  for (const db::StarFriendRow& row : rows) {
    if (!IsStarFriendFlag(row.flag)) {
      continue;
    }
    list.Insert(StarFriendRecord{
        .friend_id = row.friend_id,
        .friend_account_id = row.friend_account_id,
        .name =
            util::MakeFixedString<db::kFriendNameColumnSize>(row.name.view()),
        .flag = static_cast<StarFriendFlag>(row.flag),
        .point = std::nullopt});
  }
  ApplyStarFriendPoints(list, points);
  online->star.state = ListState::kLoaded;
  if (online->star.send_on_load) {
    online->star.send_on_load = false;
    SendStarList(*online);
  }
}

void FriendService::OnStarPlanetChanged(const uint32_t character_id,
                                        StarFriendPresence presence) {
  Submit([this, character_id, presence] {
    if (FriendOnline* online = Online(character_id)) {
      online->star.presence = presence;
    }
  });
}

void FriendService::LoadStarFriend(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    FriendOnline* online = Online(character_id);
    if (online == nullptr) {
      return;
    }
    if (online->star.loaded()) {
      SendStarList(*online);
    } else {
      online->star.send_on_load = true;
    }
  });
}

void FriendService::RefreshStarFriend(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    FriendOnline* online = OnlineStarLoaded(character_id);
    const FriendClock::time_point now = FriendClock::now();
    if (online == nullptr ||
        now - online->star.last_refresh < kStarFriendRefreshInterval) {
      return;
    }
    online->star.last_refresh = now;
    SendStarList(*online);
  });
}

void FriendService::SetStarFriend(const uint32_t character_id, std::string name,
                                  const StarFriendFlag flag) {
  SubmitClientRequest([this, character_id, name = std::move(name), flag] {
    FriendOnline* online = OnlineStarLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const auto refuse = [this, online](const FriendResult result) {
      Send(*online, star_packets::FriendResultCode(result));
    };
    if (util::EqualsIgnoreCase(name, online->name)) {
      refuse(FriendResult::kStarFriendUnknownUser);
      return;
    }
    const StarFriendRecord* existing = online->star.list.FindByName(name);
    if (existing != nullptr && existing->flag == flag) {
      refuse(FriendResult::kStarFriendSetFriendAlreadySet);
      return;
    }
    if (online->star.list.Count(flag) >= kStarFriendMax) {
      refuse(flag == StarFriendFlag::kFriend
                 ? FriendResult::kStarFriendSetFriendFullMe
                 : FriendResult::kStarFriendBlockedListFull);
      return;
    }
    const std::optional<StarFriendRecord> replaced =
        existing == nullptr ? std::nullopt : std::optional(*existing);
    if (const FriendOnline* peer = OnlineByName(name)) {
      if (peer->star.presence.game_master) {
        refuse(FriendResult::kStarFriendSetFriendMaster);
        return;
      }
      if (flag == StarFriendFlag::kFriend && !InStarPlanet(peer)) {
        Send(*online, star_packets::SetStarFriendOffline(peer->name));
        return;
      }
      AddStarFriend(
          *online,
          StarFriendRecord{
              .friend_id = peer->character_id,
              .friend_account_id = peer->account_id,
              .name =
                  util::MakeFixedString<db::kFriendNameColumnSize>(peer->name),
              .flag = flag,
              .point = peer->star.presence.point},
          replaced);
      return;
    }
    database_.Run(
        character_id, context_.get_executor(),
        [name](db::Connection& connection) {
          return db::FindStarFriendTarget(connection, name);
        },
        [this, character_id, flag](
            const db::Result<std::optional<db::StarFriendTargetRow>>& found) {
          FriendOnline* owner = OnlineStarLoaded(character_id);
          if (owner == nullptr) {
            return;
          }
          if (!found) {
            util::LogError("[Friend] A Star friend lookup failed: {}",
                           found.error().message);
            Send(*owner, star_packets::FriendResultUnknown(
                             FriendResult::kStarFriendSetFriendUnknown));
            return;
          }
          const std::optional<db::StarFriendTargetRow>& target = *found;
          if (!target || target->world_id != world_id_ ||
              target->character_id == character_id) {
            Send(*owner, star_packets::FriendResultCode(
                             FriendResult::kStarFriendUnknownUser));
            return;
          }
          if ((target->grade_code & account::kGradeCodeAdmin) != 0) {
            Send(*owner, star_packets::FriendResultCode(
                             FriendResult::kStarFriendSetFriendMaster));
            return;
          }
          if (flag == StarFriendFlag::kFriend) {
            Send(*owner,
                 star_packets::SetStarFriendOffline(target->name.view()));
            return;
          }
          const StarFriendRecord* current =
              owner->star.list.Find(target->character_id);
          if (current != nullptr && current->flag == flag) {
            Send(*owner, star_packets::FriendResultCode(
                             FriendResult::kStarFriendSetFriendAlreadySet));
            return;
          }
          if (owner->star.list.Count(flag) >= kStarFriendMax) {
            Send(*owner, star_packets::FriendResultCode(
                             FriendResult::kStarFriendBlockedListFull));
            return;
          }
          AddStarFriend(
              *owner,
              StarFriendRecord{
                  .friend_id = target->character_id,
                  .friend_account_id = target->account_id,
                  .name = util::MakeFixedString<db::kFriendNameColumnSize>(
                      target->name.view()),
                  .flag = flag,
                  .point = std::nullopt},
              current == nullptr ? std::nullopt : std::optional(*current));
        });
  });
}

void FriendService::AddStarFriend(
    FriendOnline& online, const StarFriendRecord& record,
    const std::optional<StarFriendRecord>& replaced) {
  online.star.list.Insert(record);
  database_.Run(
      online.character_id, context_.get_executor(),
      [character_id = online.character_id, friend_id = record.friend_id,
       flag = record.flag](db::Connection& connection) {
        return db::UpsertStarFriend(connection, character_id, friend_id,
                                    std::to_underlying(flag));
      },
      [this, character_id = online.character_id, record,
       replaced](const db::Status& status) {
        if (!status) {
          util::LogError("[Friend] Character {} Star friend {} not saved: {}",
                         character_id, record.friend_id,
                         status.error().message);
        }
        FinishStarAdd(character_id, record, replaced, status.has_value());
      });
}

void FriendService::FinishStarAdd(
    const uint32_t character_id, const StarFriendRecord& record,
    const std::optional<StarFriendRecord>& replaced, const bool written) {
  FriendOnline* online = OnlineStarLoaded(character_id);
  if (online == nullptr) {
    return;
  }
  const StarFriendRecord* stored = online->star.list.Find(record.friend_id);
  if (!written) {
    if (stored != nullptr && stored->flag == record.flag) {
      if (replaced) {
        online->star.list.Insert(*replaced);
      } else {
        online->star.list.Erase(record.friend_id);
      }
    }
    Send(*online, star_packets::FriendResultUnknown(
                      FriendResult::kStarFriendSetFriendUnknown));
    return;
  }
  if (replaced) {
    Send(*online, star_packets::DeleteStarFriendDone(replaced->name.view(),
                                                     replaced->flag));
  }
  SendStarSingle(*online, stored != nullptr ? *stored : record);
}

void FriendService::DeleteStarFriend(const uint32_t character_id,
                                     std::string name, const uint32_t friend_id,
                                     const StarFriendFlag flag) {
  SubmitClientRequest([this, character_id, name = std::move(name), friend_id,
                       flag] {
    FriendOnline* online = OnlineStarLoaded(character_id);
    if (online == nullptr) {
      return;
    }
    const StarFriendRecord* record = online->star.list.Find(friend_id);
    if (record == nullptr || record->flag != flag ||
        !util::EqualsIgnoreCase(record->name.view(), name)) {
      Send(*online, star_packets::FriendResultUnknown(
                        FriendResult::kStarFriendDeleteFriendUnknown));
      return;
    }
    const StarFriendRecord removed = *record;
    online->star.list.Erase(friend_id);
    database_.Run(
        character_id, context_.get_executor(),
        [character_id, friend_id](db::Connection& connection) {
          return db::DeleteStarFriend(connection, character_id, friend_id);
        },
        [this, character_id, removed](const db::Status& status) {
          FriendOnline* owner = OnlineStarLoaded(character_id);
          if (!status) {
            util::LogError(
                "[Friend] Character {} Star friend {} not deleted: {}",
                character_id, removed.friend_id, status.error().message);
            if (owner != nullptr &&
                owner->star.list.Find(removed.friend_id) == nullptr) {
              owner->star.list.Insert(removed);
            }
            if (owner != nullptr) {
              Send(*owner, star_packets::FriendResultUnknown(
                               FriendResult::kStarFriendDeleteFriendUnknown));
            }
            return;
          }
          if (owner != nullptr) {
            Send(*owner, star_packets::DeleteStarFriendDone(removed.name.view(),
                                                            removed.flag));
          }
        });
  });
}

bool FriendService::LoadStarFriendPoint(const uint32_t character_id,
                                        const uint32_t friend_id) {
  return SubmitClientRequest([this, character_id, friend_id] {
    FriendOnline* online = Online(character_id);
    if (online == nullptr) {
      return;
    }
    StarFriendRecord* record =
        online->star.loaded() ? online->star.list.Find(friend_id) : nullptr;
    std::optional<FriendStarPlanetPointInfo> point =
        record == nullptr ? std::nullopt
                          : MakePointInfo(*record, util::NowUnixMillis());
    Send(*online, point ? star_packets::UpdateStarFriendPointDone(*point)
                        : star_packets::UpdateStarFriendPointFail(friend_id));
  });
}

void FriendService::GetLocalStarFriendList(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    FriendOnline* online = OnlineStarLoaded(character_id);
    if (online == nullptr || !online->loaded()) {
      return;
    }
    std::vector<GhFriend> friends;
    friends.reserve(online->list.records().size());
    for (const FriendRecord& buddy : online->list.records()) {
      if (!buddy.is_friend() || buddy.friend_id == 0 || buddy.name.empty() ||
          online->star.list.Find(buddy.friend_id) != nullptr) {
        continue;
      }
      friends.push_back(MakeGhFriend(buddy.friend_id, buddy.friend_account_id,
                                     buddy.name.view(),
                                     StarFriendFlag::kFriend));
    }
    Send(*online, star_packets::LocalStarFriendListResult(friends));
  });
}

void FriendService::SetStarFriends(const uint32_t character_id,
                                   std::vector<std::string> names) {
  SubmitClientRequest([this, character_id, names = std::move(names)] {
    FriendOnline* online = OnlineStarLoaded(character_id);
    if (online == nullptr || !online->loaded()) {
      return;
    }
    StarFriendList& list = online->star.list;
    std::vector<uint32_t> added;
    bool full = false;
    for (const std::string& name : names) {
      if (list.Count(StarFriendFlag::kFriend) >= kStarFriendMax) {
        full = true;
        break;
      }
      const FriendRecord* buddy = online->list.FindByName(name);
      if (buddy == nullptr || !buddy->is_friend() || buddy->friend_id == 0 ||
          buddy->friend_id == character_id ||
          list.Find(buddy->friend_id) != nullptr) {
        continue;
      }
      list.Insert(
          StarFriendRecord{.friend_id = buddy->friend_id,
                           .friend_account_id = buddy->friend_account_id,
                           .name = buddy->name,
                           .flag = StarFriendFlag::kFriend,
                           .point = std::nullopt});
      added.push_back(buddy->friend_id);
    }
    if (full) {
      Send(*online, star_packets::FriendResultCode(
                        FriendResult::kStarFriendSetFriendFullMe));
    }
    if (added.empty()) {
      return;
    }
    database_.Run(
        character_id, context_.get_executor(),
        [character_id, added](db::Connection& connection)
            -> db::Result<std::vector<db::StarFriendPointRow>> {
          for (const uint32_t friend_id : added) {
            if (db::Status status = db::UpsertStarFriend(
                    connection, character_id, friend_id,
                    std::to_underlying(StarFriendFlag::kFriend));
                !status) {
              return std::unexpected(std::move(status.error()));
            }
          }
          return db::LoadStarFriendPoints(
              connection, character_id,
              std::to_underlying(StarFriendFlag::kFriend));
        },
        [this, character_id,
         added](const db::Result<std::vector<db::StarFriendPointRow>>& points) {
          FriendOnline* owner = OnlineStarLoaded(character_id);
          if (owner == nullptr) {
            return;
          }
          if (!points) {
            util::LogError("[Friend] Character {} Star friends not saved: {}",
                           character_id, points.error().message);
            for (const uint32_t friend_id : added) {
              owner->star.list.Erase(friend_id);
            }
            Send(*owner, star_packets::FriendResultUnknown(
                             FriendResult::kStarFriendSetFriendUnknown));
            return;
          }
          ApplyStarFriendPoints(owner->star.list, *points);
          for (const uint32_t friend_id : added) {
            if (const StarFriendRecord* record =
                    owner->star.list.Find(friend_id)) {
              SendStarSingle(*owner, *record);
            }
          }
        });
  });
}

void FriendService::SetStarFriendFollowBlock(const uint32_t character_id,
                                             const bool blocked) {
  SubmitClientRequest([this, character_id, blocked] {
    if (FriendOnline* online = Online(character_id)) {
      online->star.follow_blocked = blocked;
    }
  });
}

bool FriendService::FollowStarFriend(const uint32_t character_id,
                                     std::string name,
                                     StarFriendFollowReply reply) {
  return SubmitClientRequest(
      [this, character_id, name = std::move(name), reply = std::move(reply)] {
        const FriendOnline* online = OnlineStarLoaded(character_id);
        if (online == nullptr) {
          reply(std::unexpected(FriendResult::kStarFriendFollowFailUnknown));
          return;
        }
        const StarFriendRecord* record = online->star.list.FindByName(name);
        const FriendOnline* peer =
            record == nullptr || record->flag != StarFriendFlag::kFriend
                ? nullptr
                : Online(record->friend_id);
        if (!InStarPlanet(peer)) {
          reply(std::unexpected(FriendResult::kStarFriendFollowFailNotFound));
          return;
        }
        const StarFriendRecord* back = peer->star.list.Find(character_id);
        if (peer->star.follow_blocked ||
            (back != nullptr && back->flag == StarFriendFlag::kBlackList)) {
          reply(std::unexpected(FriendResult::kStarFriendFollowFailBlocked));
          return;
        }
        reply(StarFriendFollowTarget{.character_id = peer->character_id,
                                     .name = peer->name});
      });
}

}  // namespace lonems::world::friends
