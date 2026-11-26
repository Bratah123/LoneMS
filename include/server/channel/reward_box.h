#ifndef LONEMS_SERVER_CHANNEL_REWARD_BOX_H_
#define LONEMS_SERVER_CHANNEL_REWARD_BOX_H_

#include <asio/any_io_executor.hpp>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

#include "db/database.h"
#include "game/reward_box/reward_box.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::db {
struct RewardBoxRow;
}  // namespace lonems::db

namespace lonems::server {

class ChannelServer;

// Why a reward cannot go in the box, nullopt when it can
[[nodiscard]] std::optional<std::string_view> CheckRewardBoxItem(
    const game::reward_box::RewardBoxItem& item);

[[nodiscard]] db::RewardBoxRow ToRewardBoxRow(
    const game::reward_box::RewardBoxItem& item, uint32_t character_id);

// Applies the pending cash charges, then sends the Maple Points (LP 246)
void RefreshCashBalance(ChannelServer& server, user::User& user);

// Drops the expired rows, then sends LP 353 with the rest when there are any
void LoadRewardBox(ChannelServer& server, user::User& user);

// Stores a checked reward for the user and shows it once it is saved
void GiveRewardBox(ChannelServer& server, user::User& user,
                   game::reward_box::RewardBoxItem item);

// CP 919. An accept always answers LP 353, a decline is only logged
void OnRewardRequest(ChannelServer& server, user::User& user, uint32_t sn,
                     game::reward_box::RewardRequestMode mode);

// UserInventory::GiveRewardBox here: CheckRewardBoxItem, then GiveRewardBox
class ChannelRewardBoxGiver final : public game::reward_box::RewardBoxGiver {
 public:
  explicit ChannelRewardBoxGiver(ChannelServer& server) : server_(server) {}

  [[nodiscard]] std::optional<std::string_view> Give(
      user::User& user, game::reward_box::RewardBoxItem item,
      std::optional<game::reward_box::DojangRankingGift> ranking_gift) override;

 private:
  ChannelServer& server_;
};

// Why nothing was stored, or nullopt once the row is written
using RewardBoxStored = std::function<void(std::optional<std::string_view>)>;

// A database write only, so the entry shows from the character's next entry
void StoreRewardBox(db::Database& database, uint32_t character_id,
                    const game::reward_box::RewardBoxItem& item,
                    const asio::any_io_executor& reply_to,
                    RewardBoxStored done);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_REWARD_BOX_H_
