#ifndef LONEMS_SERVER_CHANNEL_MINI_ROOM_SHOP_ENTRUSTED_SHOP_H_
#define LONEMS_SERVER_CHANNEL_MINI_ROOM_SHOP_ENTRUSTED_SHOP_H_

#include <cstdint>
#include <memory>

#include "db/connection.h"
#include "game/constants/social/mini_room_constants.h"

namespace lonems::game::mini_room {
struct EntrustedShopSnapshot;
}  // namespace lonems::game::mini_room

namespace lonems::user {

class User;

}  // namespace lonems::user

namespace lonems::server {

class ChannelServer;

[[nodiscard]] db::Status WriteShop(
    db::Connection& connection,
    const game::mini_room::EntrustedShopSnapshot& shop);

void RetryStoreWrite(
    ChannelServer& server, uint64_t shard_key,
    std::shared_ptr<const game::mini_room::EntrustedShopSnapshot> shop);

// CP 140: may this account open a Hired Merchant. Answers LP 71
void CheckEntrustedShop(ChannelServer& server, user::User& user,
                        int16_t position);

// npc:openStoreBank. Loads the account's store, then LP 1089
void OpenStoreBank(ChannelServer& server, user::User& user,
                   int32_t npc_template_id);

// CP 141
void OnStoreBankRequest(ChannelServer& server, user::User& user,
                        game::constants::StoreBankRequest request);

// Startup: this channel's Hired Merchants closed with the last run
void CloseEntrustedShopsAtStart(ChannelServer& server);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_MINI_ROOM_SHOP_ENTRUSTED_SHOP_H_
