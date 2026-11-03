#ifndef LONEMS_SERVER_CHANNEL_MINI_ROOM_H_
#define LONEMS_SERVER_CHANNEL_MINI_ROOM_H_

#include <cstdint>
#include <optional>

#include "game/constants/mini_room_constants.h"
#include "game/mini_room/mini_room_pool.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::server {

class ChannelServer;

// One transaction for every character and store a room change touched
void SaveMiniRoom(ChannelServer& server, const game::field::Field& field,
                  std::optional<game::mini_room::MiniRoomSave> save);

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

#endif  // LONEMS_SERVER_CHANNEL_MINI_ROOM_H_
