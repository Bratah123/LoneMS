#ifndef LONEMS_SERVER_CHANNEL_NPC_SHOP_H_
#define LONEMS_SERVER_CHANNEL_NPC_SHOP_H_

#include <cstdint>
#include <optional>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::server {

class ChannelServer;

// Opens shop_id, or the shop of npc_template_id. The npc object is the one
// CP 134 talked to when its template matches. False when nothing opened
[[nodiscard]] bool OpenNpcShop(ChannelServer& server, user::User& user,
                               int32_t npc_template_id,
                               std::optional<int32_t> shop_id);

// CP 134 and CP 710 (no npc object): an NPC with no script opens its shop
[[nodiscard]] bool TryOpenShopForNpc(ChannelServer& server, user::User& user,
                                     int32_t npc_template_id,
                                     std::optional<uint32_t> npc_object_id);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_NPC_SHOP_H_
