#ifndef LONEMS_SERVER_CHANNEL_USER_DROP_H_
#define LONEMS_SERVER_CHANNEL_USER_DROP_H_

#include <cstdint>
#include <optional>

#include "game/item/item_slot.h"
#include "user/user_fwd.h"

namespace lonems::server {

class ChannelServer;

// Spawns only once the loss is saved, so a crash can never duplicate it
void DropAfterSave(ChannelServer& server, user::User& user,
                   std::optional<game::item::ItemSlot> item, int32_t meso);

void DropCashItem(ChannelServer& server, user::User& user, int32_t item_id,
                  int32_t position, int64_t sn, int32_t count);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_USER_DROP_H_
