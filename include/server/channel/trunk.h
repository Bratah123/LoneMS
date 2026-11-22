#ifndef LONEMS_SERVER_CHANNEL_TRUNK_H_
#define LONEMS_SERVER_CHANNEL_TRUNK_H_

#include <cstdint>
#include <optional>

#include "user/inventory/user_trunk.h"
#include "user/user_fwd.h"

namespace lonems::server {

class ChannelServer;

// npc:openTrunk, for the NPC the user last talked to. Loads, then sends LP 1087
void OpenTrunk(ChannelServer& server, user::User& user,
               int32_t npc_template_id);

// Saves both owners of a move in one transaction. The reply waits for it
void SaveTrunkMove(ChannelServer& server, user::User& user,
                   const std::optional<user::TrunkReply>& reply);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_TRUNK_H_
