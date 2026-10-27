#include "server/channel/reward_box.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/reward_box_repository.h"
#include "game/character/character_data.h"
#include "game/constants/level_constants.h"
#include "game/constants/reward_box_constants.h"
#include "game/item/item.h"
#include "game/reward_box/reward_box.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/reward_box_packet.h"
#include "server/channel/channel_server.h"
#include "user/character_save.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::server {

namespace {

using game::reward_box::RewardBoxItem;
using game::reward_box::RewardBoxType;
using game::reward_box::RewardFailReason;
namespace packets = net::packets::wvs_context;

db::RewardBoxRow ToRow(const RewardBoxItem& item, const uint32_t account_id,
                       const uint8_t world_id) {
  db::RewardBoxRow row;
  row.sn = item.sn;
  row.account_id = account_id;
  row.world_id = world_id;
  row.character_id = item.character_id;
  row.type = static_cast<uint8_t>(item.type);
  row.item_id = item.item_id;
  row.item_count = item.count;
  row.maple_point = item.maple_point;
  row.meso = item.meso;
  row.exp = item.exp;
  row.date_start = item.date_start;
  row.date_end = item.date_end;
  row.description.assign(item.description);
  return row;
}

std::optional<RewardBoxItem> FromRow(const db::RewardBoxRow& row) {
  if (!game::reward_box::IsRewardBoxType(row.type)) {
    return std::nullopt;
  }
  RewardBoxItem item;
  item.sn = row.sn;
  item.date_start = row.date_start;
  item.date_end = row.date_end;
  item.type = static_cast<RewardBoxType>(row.type);
  item.item_id = row.item_id;
  item.count = row.item_count;
  item.maple_point = row.maple_point;
  item.meso = row.meso;
  item.exp = row.exp;
  item.description = row.description.view();
  item.character_id = row.character_id;
  return item;
}

bool CanReceive(const user::User& user) {
  return user.state() == user::UserState::kInField;
}

uint8_t WorldOf(const user::User& user) {
  return user.character_data().world_id();
}

// A claim saves at once, so a crash never keeps the grant without the delete
void SaveNow(ChannelServer& server, user::User& user) {
  const uint64_t save_seq = user.mutable_character_data().TakeSaveSeq();
  user::SaveCharacter(
      server.database(),
      user::CharacterSnapshot{
          .character = std::make_unique<game::character::CharacterData>(
              user.character_data()),
          .key_mapped = user.key_mapped(),
          .save_seq = save_seq});
}

void Restore(ChannelServer& server, const db::RewardBoxRow& row) {
  server.database().Run(row.account_id, [row](db::Connection& connection) {
    return db::RestoreRewardBoxItem(connection, row);
  });
}

// What stops the grant before the row is claimed, nullopt when it fits
std::optional<RewardFailReason> CheckGrant(const user::User& user,
                                           const RewardBoxItem& item) {
  switch (item.type) {
    case RewardBoxType::kGameItem: {
      const user::ItemDelta delta{.item_id = item.item_id, .count = item.count};
      if (user.CanExchangeItems(std::span(&delta, 1))) {
        return RewardFailReason::kInventoryFull;
      }
      return std::nullopt;
    }
    case RewardBoxType::kMeso: {
      const int64_t money = user.character_data().character_stat().money;
      if (item.meso > game::constants::kMaxMoney - money) {
        return RewardFailReason::kFailed;
      }
      return std::nullopt;
    }
    case RewardBoxType::kMaplePoint:
    case RewardBoxType::kExp:
      return std::nullopt;
    case RewardBoxType::kCashItem:
      return RewardFailReason::kFailed;
  }
  return RewardFailReason::kFailed;
}

// The row is claimed. False when the user can no longer take it
bool Grant(user::User& user, const RewardBoxItem& item) {
  switch (item.type) {
    case RewardBoxType::kGameItem: {
      const user::ItemDelta delta{.item_id = item.item_id, .count = item.count};
      return !user.ExchangeItems(std::span(&delta, 1), 0, true);
    }
    case RewardBoxType::kMeso:
      return user.IncMoney(item.meso, true);
    case RewardBoxType::kExp:
      return user.IncExp(item.exp, true);
    case RewardBoxType::kMaplePoint:
      return true;
    case RewardBoxType::kCashItem:
      return false;
  }
  return false;
}

void FinishClaim(ChannelServer& server, user::User& user,
                 const RewardBoxItem& item, const db::RewardBoxRow& row,
                 const db::Result<bool>& claimed) {
  game::reward_box::RewardBox& reward_box = user.mutable_reward_box();
  reward_box.clear_pending_claim();
  if (!claimed) {
    util::LogError("[{}] Reward box {} of character {}: {}", server.name(),
                   item.sn, user.character_id(), claimed.error().message);
    user.socket().SendPacket(
        packets::RewardFailed(item.type, RewardFailReason::kFailed));
    return;
  }
  if (!*claimed) {
    reward_box.Remove(item.sn);
    user.socket().SendPacket(packets::RewardRetry());
    user.socket().SendPacket(packets::RewardBoxList(reward_box));
    return;
  }
  if (!Grant(user, item)) {
    Restore(server, row);
    user.socket().SendPacket(
        packets::RewardFailed(item.type, RewardFailReason::kInventoryFull));
    return;
  }
  reward_box.Remove(item.sn);
  user.socket().SendPacket(packets::RewardReceived(item));
  if (item.type != RewardBoxType::kMaplePoint) {
    SaveNow(server, user);
  }
  util::LogInfo("[{}] Character {} claimed reward box {}.", server.name(),
                user.character_id(), item.sn);
}

void Claim(ChannelServer& server, user::User& user, const uint32_t sn) {
  game::reward_box::RewardBox& reward_box = user.mutable_reward_box();
  if (reward_box.pending_claim()) {
    return;
  }
  const RewardBoxItem* found = reward_box.Find(sn);
  if (found == nullptr) {
    user.socket().SendPacket(packets::RewardRetry());
    return;
  }
  const int64_t now = util::NowUnixMillis();
  if (found->IsExpired(now)) {
    reward_box.Remove(sn);
    user.socket().SendPacket(packets::RewardRetry());
    user.socket().SendPacket(packets::RewardBoxList(reward_box));
    return;
  }
  if (const std::optional<RewardFailReason> refused = CheckGrant(user, *found);
      refused) {
    user.socket().SendPacket(packets::RewardFailed(found->type, *refused));
    return;
  }
  RewardBoxItem item = *found;
  const db::RewardBoxRow row = ToRow(item, user.account_id(), WorldOf(user));
  reward_box.set_pending_claim(sn);
  server.database().Run(
      user.account_id(), server.game_context().get_executor(),
      [row, now](db::Connection& connection) {
        return db::ClaimRewardBoxItem(connection, row, now);
      },
      [&server, weak = user.weak_from_this(), item = std::move(item),
       row](db::Result<bool> claimed) {
        const std::shared_ptr<user::User> locked = weak.lock();
        if (locked == nullptr || !CanReceive(*locked)) {
          if (claimed && *claimed) {
            Restore(server, row);
          }
          return;
        }
        net::RunForClient(server.name(), weak, [&](user::User& receiver) {
          FinishClaim(server, receiver, item, row, claimed);
        });
      });
}

// The claim grants and charges every amount, so only the type's may be set
std::optional<std::string_view> CheckAmount(const RewardBoxItem& item,
                                            const int32_t amount) {
  if (amount <= 0) {
    return "the amount must be above 0";
  }
  const int set = (item.maple_point != 0 ? 1 : 0) + (item.meso != 0 ? 1 : 0) +
                  (item.exp != 0 ? 1 : 0);
  if (set != 1 || item.item_id != 0 || item.count != 0) {
    return "only the amount of the reward's type may be set";
  }
  return std::nullopt;
}

}  // namespace

std::optional<std::string_view> CheckRewardBoxItem(const RewardBoxItem& item) {
  if (item.description.size() >
      game::constants::kMaxRewardBoxDescriptionLength) {
    return "the description is too long";
  }
  if (item.date_end != 0 && item.date_end <= item.date_start) {
    return "it ends before it starts";
  }
  switch (item.type) {
    case RewardBoxType::kGameItem: {
      if (item.maple_point != 0 || item.meso != 0 || item.exp != 0) {
        return "an item reward carries no amount";
      }
      const wz::ItemTemplate* item_template =
          wz::ItemInfo::Get().GetItem(item.item_id);
      if (item_template == nullptr) {
        return "the item does not exist";
      }
      if (item.count <= 0 ||
          item.count > game::item::GetSlotMax(*item_template)) {
        return "the count is outside 1 to the item's slotMax";
      }
      return std::nullopt;
    }
    case RewardBoxType::kMaplePoint:
      return CheckAmount(item, item.maple_point);
    case RewardBoxType::kMeso:
      return CheckAmount(item, item.meso);
    case RewardBoxType::kExp:
      return CheckAmount(item, item.exp);
    case RewardBoxType::kCashItem:
      return "cash item rewards are not supported yet";
  }
  return "the type is unknown";
}

void LoadRewardBox(ChannelServer& server, user::User& user) {
  const uint32_t account_id = user.account_id();
  const uint8_t world_id = WorldOf(user);
  const uint32_t character_id = user.character_id();
  const int64_t now = util::NowUnixMillis();
  server.database().Run(
      account_id, server.game_context().get_executor(),
      [=](db::Connection& connection) {
        return db::LoadRewardBox(
            connection, account_id, world_id, character_id, now,
            static_cast<uint32_t>(game::constants::kMaxRewardBoxItems));
      },
      [&server, weak = user.weak_from_this()](
          db::Result<std::vector<db::RewardBoxRow>> rows) {
        if (!rows) {
          util::LogError("[{}] Loading a reward box failed: {}", server.name(),
                         rows.error().message);
          return;
        }
        net::RunForClient(server.name(), weak, [&](user::User& user) {
          if (!CanReceive(user)) {
            return;
          }
          std::vector<RewardBoxItem> items;
          items.reserve(rows->size());
          for (const db::RewardBoxRow& row : *rows) {
            if (std::optional<RewardBoxItem> item = FromRow(row)) {
              items.push_back(std::move(*item));
            }
          }
          user.mutable_reward_box().Set(std::move(items));
          if (!user.reward_box().items().empty()) {
            user.socket().SendPacket(packets::RewardBoxList(user.reward_box()));
          }
        });
      });
}

void GiveRewardBox(ChannelServer& server, user::User& user,
                   RewardBoxItem item) {
  const db::RewardBoxRow row = ToRow(item, user.account_id(), WorldOf(user));
  server.database().Run(
      user.account_id(), server.game_context().get_executor(),
      [row](db::Connection& connection) {
        return db::InsertRewardBoxItem(connection, row);
      },
      [&server, weak = user.weak_from_this(),
       item = std::move(item)](db::Result<uint32_t> sn) mutable {
        if (!sn) {
          util::LogError("[{}] Storing a reward box failed: {}", server.name(),
                         sn.error().message);
          return;
        }
        net::RunForClient(server.name(), weak, [&](user::User& user) {
          if (!CanReceive(user)) {
            return;
          }
          item.sn = *sn;
          if (item.date_start <= util::NowUnixMillis() &&
              user.mutable_reward_box().Add(std::move(item))) {
            user.socket().SendPacket(packets::RewardBoxList(user.reward_box()));
          }
        });
      });
}

void OnRewardRequest(ChannelServer& server, user::User& user, const uint32_t sn,
                     const game::reward_box::RewardRequestMode mode) {
  switch (mode) {
    case game::reward_box::RewardRequestMode::kAccept:
      Claim(server, user, sn);
      return;
    case game::reward_box::RewardRequestMode::kDecline:
      util::LogInfo("[{}] Character {} declined reward box {}, it stays.",
                    server.name(), user.character_id(), sn);
      return;
  }
}

}  // namespace lonems::server
