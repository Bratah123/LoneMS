#include "server/channel/user_rename.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "account/account.h"
#include "db/character_repository.h"
#include "game/character/new_character.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/user.h"

namespace lonems::server {

namespace {

void RenameNotice(user::User& user, const std::string_view text) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

}  // namespace

void RequestCharacterRename(ChannelServer& server, user::User& user,
                            const std::string_view name,
                            const int32_t donation_cost) {
  if (!game::character::IsValidCharacterName(name)) {
    RenameNotice(user,
                 "Please choose an allowed name of 4 to 12 letters or digits.");
    return;
  }
  const uint8_t world_id = user.character_data().world_id();
  if (donation_cost <= 0 ||
      user.account().donation_point(world_id) < donation_cost) {
    RenameNotice(user,
                 "You do not have enough donation points for a name change.");
    return;
  }
  db::CharacterRename request;
  request.name.assign(name);
  request.charge = {.account_id = user.account_id(),
                    .currency = db::CashCurrency::kDonationPoint,
                    .amount = -donation_cost,
                    .source = db::kGameChargeSource,
                    .world_id = world_id};
  server.database().Run(
      user.character_id(), server.game_context().get_executor(),
      [name = request.name](db::Connection& connection) {
        return db::FindCharacterIdByName(connection, name.view());
      },
      [weak = user.weak_from_this(),
       request](db::Result<std::optional<uint32_t>> existing) mutable {
        const auto player = weak.lock();
        if (!player || !player->in_field() || player->socket().closing() ||
            player->socket().handler_closed()) {
          return;
        }
        if (!existing || existing->has_value()) {
          RenameNotice(
              *player,
              existing ? "That name is already in use."
                       : "The name could not be checked. Please try again.");
          return;
        }
        if (player->account().donation_point(request.charge.world_id) <
            -request.charge.amount) {
          RenameNotice(
              *player,
              "You do not have enough donation points for a name change.");
          return;
        }
        const auto serial = player->inventory().TakeSerialNumber();
        if (!serial) {
          RenameNotice(*player,
                       "Please try the name change again in a moment.");
          return;
        }
        request.charge.request_id = *serial;
        if (player->save().RequestRename(request)) {
          player->socket().Close();
        }
      });
}

}  // namespace lonems::server
