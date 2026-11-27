#include "server/channel/reward_box.h"

#include <asio/any_io_executor.hpp>
#include <asio/post.hpp>
#include <chrono>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/cash_shop_repository.h"
#include "db/reward_box_repository.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/instance/dojang_constants.h"
#include "game/constants/item/reward_box_constants.h"
#include "game/item/item.h"
#include "game/quest/quest_demand.h"
#include "game/reward_box/reward_box.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/broadcast_packet.h"
#include "net/packets/wvs_context/reward_box_packet.h"
#include "server/channel/channel_server.h"
#include "user/character_save.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/quest_info.h"

namespace lonems::server {

namespace {

using game::reward_box::RewardBoxItem;
using game::reward_box::RewardBoxType;
using game::reward_box::RewardFailReason;
namespace packets = net::packets::wvs_context;

}  // namespace

db::RewardBoxRow ToRewardBoxRow(const RewardBoxItem& item,
                                const uint32_t character_id) {
  db::RewardBoxRow row;
  row.sn = item.sn;
  row.character_id = character_id;
  row.type = std::to_underlying(item.type);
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

namespace {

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
  return item;
}

bool CanReceive(const user::User& user) {
  return user.state() == user::UserState::kInField;
}

// A claim saves at once, so a crash never keeps the grant without the delete
void SaveNow(ChannelServer& server, user::User& user) {
  const uint64_t edit_seq = user.save().BeginSave();
  user::SaveCharacter(
      server.database(), server.game_context().get_executor(),
      user.save().SnapshotCharacterData(std::chrono::steady_clock::now()),
      [weak = user.weak_from_this(), edit_seq](const bool committed) {
        if (const std::shared_ptr<user::User> locked = weak.lock()) {
          locked->save().FinishSave(edit_seq, committed);
        }
      });
}

void Restore(ChannelServer& server, const db::RewardBoxRow& row) {
  server.database().Run(row.character_id, [row](db::Connection& connection) {
    return db::RestoreRewardBoxItem(connection, row);
  });
}

// What stops the grant before the row is claimed, nullopt when it fits
std::optional<RewardFailReason> CheckGrant(const user::User& user,
                                           const RewardBoxItem& item) {
  switch (item.type) {
    case RewardBoxType::kGameItem: {
      const user::ItemDelta delta{.item_id = item.item_id, .count = item.count};
      if (user.inventory().CanExchangeItems(std::span(&delta, 1))) {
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
    case RewardBoxType::kExp:
      if (user.character_data().character_stat().level >=
          game::character::kMaxLevel) {
        return RewardFailReason::kFailed;
      }
      return std::nullopt;
    case RewardBoxType::kMaplePoint:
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
      return !user.inventory().ExchangeItems(std::span(&delta, 1), 0, true);
    }
    case RewardBoxType::kMeso:
      return user.inventory().IncMoney(item.meso, true);
    case RewardBoxType::kExp:
      return user.stat().IncExp(item.exp, true);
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
  game::reward_box::RewardBox& reward_box =
      user.inventory().mutable_reward_box();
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
  } else {
    RefreshCashBalance(server, user);
  }
  util::LogInfo("[{}] Character {} claimed reward box {}.", server.name(),
                user.character_id(), item.sn);
}

void Claim(ChannelServer& server, user::User& user, const uint32_t sn) {
  game::reward_box::RewardBox& reward_box =
      user.inventory().mutable_reward_box();
  if (reward_box.pending_claim()) {
    user.socket().SendPacket(packets::RewardRetry());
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
  const db::RewardBoxRow row = ToRewardBoxRow(item, user.character_id());
  reward_box.set_pending_claim(sn);
  server.database().Run(
      row.character_id, server.game_context().get_executor(),
      [row, account_id = user.account_id(), now,
       attempt =
           db::RewardBoxWriteAttempt{}](db::Connection& connection) mutable {
        return db::ClaimRewardBoxItem(connection, row, account_id, now,
                                      attempt);
      },
      [&server, weak = user.weak_from_this(), item = std::move(item),
       row](db::Result<bool> claimed) {
        const std::shared_ptr<user::User> locked = weak.lock();
        if (locked != nullptr) {
          locked->inventory().mutable_reward_box().clear_pending_claim();
        }
        if (locked == nullptr || !CanReceive(*locked)) {
          // A Maple Point claim's charge is already saved, so it stays claimed
          if (claimed && *claimed && item.type != RewardBoxType::kMaplePoint) {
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
  if (item.description.size() > db::kRewardBoxDescriptionLength) {
    return "the description is too long";
  }
  if (item.date_start < 0 || item.date_end < 0) {
    return "a date is before 1970";
  }
  // CUIRewardBox_DrawEntry 0x11B8050 cannot draw a start or an end alone
  if ((item.date_start == 0) != (item.date_end == 0)) {
    return "it needs both a start and an end, or neither";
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

void RefreshCashBalance(ChannelServer& server, user::User& user) {
  if (user.save().save_in_flight()) {
    user.inventory().set_cash_refresh_pending(true);
    return;
  }
  user.inventory().set_cash_refresh_pending(false);
  const uint32_t account_id = user.account_id();
  server.database().Run(
      user.character_id(), server.game_context().get_executor(),
      [account_id, sealed = user.account().sealed_cash_charges()](
          db::Connection& connection) {
        return db::RefreshAccountCash(connection, account_id, sealed,
                                      util::NowUnixMillis());
      },
      [&server, weak = user.weak_from_this(),
       generation = user.account().cash_save_generation()](
          const db::Result<db::CashBalanceSnapshot>& result) {
        net::RunForClient(server.name(), weak, [&](user::User& receiver) {
          if (receiver.state() != user::UserState::kInField) {
            return;
          }
          if (!result) {
            util::LogError("[{}] Cash of account {}: {}", server.name(),
                           receiver.account_id(), result.error().message);
            return;
          }
          if (receiver.account().cash_save_generation() != generation) {
            receiver.inventory().set_cash_refresh_pending(true);
            return;
          }
          receiver.mutable_account().ForgetCashCharges(result->applied);
          receiver.inventory().SetCashBalance(result->balance);
        });
      });
}

void LoadRewardBox(ChannelServer& server, user::User& user) {
  const uint32_t character_id = user.character_id();
  const int64_t now = util::NowUnixMillis();
  // Keyed by character like every reward box write, so they run in order
  server.database().Run(
      character_id, server.game_context().get_executor(),
      [=](db::Connection& connection) {
        return db::LoadRewardBox(
            connection, character_id, now,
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
            } else {
              util::LogWarn("[{}] Reward box {} has unknown type {}.",
                            server.name(), row.sn, row.type);
            }
          }
          user.inventory().mutable_reward_box().Set(std::move(items));
          if (!user.inventory().reward_box().items().empty()) {
            user.socket().SendPacket(
                packets::RewardBoxList(user.inventory().reward_box()));
          }
        });
      });
}

void GiveRewardBox(ChannelServer& server, user::User& user,
                   RewardBoxItem item) {
  const db::RewardBoxRow row = ToRewardBoxRow(item, user.character_id());
  server.database().Run(
      row.character_id, server.game_context().get_executor(),
      [row, attempt = db::RewardBoxWriteAttempt{}](
          db::Connection& connection) mutable {
        return db::InsertRewardBoxItem(connection, row, attempt);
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
          const int64_t now = util::NowUnixMillis();
          if (item.date_start <= now && !item.IsExpired(now) &&
              user.inventory().mutable_reward_box().Add(std::move(item))) {
            user.socket().SendPacket(
                packets::RewardBoxList(user.inventory().reward_box()));
          }
        });
      });
}

namespace {

void DeliverDojangGift(ChannelServer& server, user::User& user,
                       const RewardBoxItem& item,
                       const game::reward_box::DojangRankingGift gift) {
  const auto row = ToRewardBoxRow(item, user.character_id());
  user.inventory().mutable_reward_box().set_dojang_gift_pending(true);
  server.database().Run(
      row.character_id, server.game_context().get_executor(),
      [row, gift](db::Connection& connection) {
        return db::StoreDojangRankingGift(connection, row, gift.week,
                                          gift.place);
      },
      [&server, gift, weak = user.weak_from_this(),
       character_id = row.character_id](const db::Result<bool>& stored) {
        if (!stored) {
          util::LogError("[Dojang] Ranked gift for {} failed: {}", character_id,
                         stored.error().message);
        }
        net::RunForClient(server.name(), weak, [&](user::User& receiver) {
          receiver.inventory().mutable_reward_box().set_dojang_gift_pending(
              false);
          if (!CanReceive(receiver)) {
            return;
          }
          if (!stored || !*stored) {
            receiver.socket().SendPacket(
                packets::BroadcastNotice("The Mu Lung Dojo gift could not be "
                                         "delivered. Please try again."));
            return;
          }
          LoadRewardBox(server, receiver);
          const auto& data = receiver.character_data();
          const auto week = util::ParseInt32(
              data.GetQuestEx(game::constants::kDojangEntryRecord,
                              game::constants::kDojangRankWeekKey));
          const auto* quest = wz::QuestInfo::Get().GetQuest(gift.quest_id);
          const int64_t now = util::NowUnixMillis();
          if (week != gift.week || quest == nullptr ||
              !game::quest::CanStartAgain(*quest, data, now)) {
            return;
          }
          const user::QuestRequest request{
              .npc_template_id = quest->start_demand().npc(),
              .show_complete_effect = false};
          if (receiver.quests().StartQuest(*quest, request, now).result !=
                  user::QuestActResult::kDone ||
              receiver.quests().CompleteQuest(*quest, request, now).result !=
                  user::QuestActResult::kDone) {
            return;
          }
          receiver.socket().SendPacket(packets::BroadcastNotice(
              "A gift has arrived from Mu Lung Dojo."));
        });
      });
}

}  // namespace

std::optional<std::string_view> ChannelRewardBoxGiver::Give(
    user::User& user, RewardBoxItem item,
    const std::optional<game::reward_box::DojangRankingGift> ranking_gift) {
  if (const std::optional<std::string_view> error = CheckRewardBoxItem(item);
      error) {
    return error;
  }
  if (ranking_gift) {
    if (user.inventory().reward_box().dojang_gift_pending()) {
      return "a Mu Lung Dojo gift is already being delivered";
    }
    DeliverDojangGift(server_, user, item, *ranking_gift);
    return std::nullopt;
  }
  GiveRewardBox(server_, user, std::move(item));
  return std::nullopt;
}

void StoreRewardBox(db::Database& database, const uint32_t character_id,
                    const RewardBoxItem& item,
                    const asio::any_io_executor& reply_to,
                    RewardBoxStored done) {
  if (const std::optional<std::string_view> error = CheckRewardBoxItem(item);
      error) {
    asio::post(reply_to, [done = std::move(done), error] { done(error); });
    return;
  }
  database.Run(
      character_id, reply_to,
      [row = ToRewardBoxRow(item, character_id),
       attempt =
           db::RewardBoxWriteAttempt{}](db::Connection& connection) mutable {
        return db::InsertRewardBoxItem(connection, row, attempt);
      },
      [character_id, done = std::move(done)](const db::Result<uint32_t>& sn) {
        if (sn) {
          done(std::nullopt);
        } else if (sn.error().IsNoReferencedRow()) {
          util::LogWarn("[RewardBox] Character {} does not exist, not stored.",
                        character_id);
          done("the character does not exist");
        } else {
          util::LogError("[RewardBox] Storing a reward for {} failed: {}",
                         character_id, sn.error().message);
          done("the database write failed");
        }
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
