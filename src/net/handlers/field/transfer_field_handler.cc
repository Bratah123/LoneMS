#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/party_quest/party_quest.h"
#include "game/revive/revive.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CUserLocal::CheckPortal_Collision 0x14D9D40 sends -1 for a portal
constexpr int32_t kTargetFromPortal = -1;
// CUIBattleRevive 0x11B4040 and CField_Hekaton::Update 0x7FFD00 on death
constexpr int32_t kTargetDeathReturn = 0;
// SendTransferFieldRequest VM 0x79CBA1 XORs the target check word with this
constexpr uint32_t kTransferFieldCheckXor = 0x1B03B5;

// CField::SendTransferFieldRequest 0x79CAB0 reads the id from CUserLocal+0x52DC
[[nodiscard]] uint32_t TransferFieldCheck(const user::User& user,
                                          const int32_t target_field) {
  return static_cast<uint32_t>(target_field) ^ user.map_transfer_key() ^
         user.character_id() ^ kTransferFieldCheckXor;
}

void RefuseTransferField(user::User& user) {
  user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
      net::packets::field::TransferFieldReqIgnoredCode::kCannotGoThere));
}

// SendTransferFieldRequest 0x79CAB0: u8 0, u8 [0x1E27D4C], [u32 a8, u32 a9]
game::revive::ReviveType DecodeReviveType(net::InPacket& packet) {
  [[maybe_unused]] const uint8_t unknown_zero = packet.Decode1();
  if (packet.Decode1() != 0) {
    [[maybe_unused]] const uint32_t unknown_a8 = packet.Decode4();
    [[maybe_unused]] const uint32_t unknown_a9 = packet.Decode4();
  }
  return static_cast<game::revive::ReviveType>(packet.Decode1());
}

void ReturnAfterDeath(ChannelServer& server, user::User& user,
                      const uint8_t field_key, net::InPacket& packet) {
  game::field::Field* field = user.field();
  const std::string_view portal_name = packet.DecodeStr();
  const game::revive::ReviveType revive = DecodeReviveType(packet);
  if (packet.failed()) {
    user.socket().Close();
    return;
  }
  if (!portal_name.empty() || field_key != user.field_key()) {
    util::LogWarn(
        "[{}] Death return of character {} refused: portal '{}', key {} "
        "(field key {})",
        server.name(), user.character_id(), portal_name, field_key,
        user.field_key());
    RefuseTransferField(user);
    return;
  }
  if (!user.dead()) {
    util::LogWarn("[{}] Death return of character {} refused: alive with {} HP",
                  server.name(), user.character_id(),
                  user.character_data().character_stat().hp);
    RefuseTransferField(user);
    return;
  }
  const bool here = revive == game::revive::ReviveType::kAccept &&
                    user.combat().UseUpgradeTomb();
  const game::field::TransferTarget target =
      here ? field->UpgradeTombReviveTarget(user)
           : field->DeathReturnTarget(user);
  user.combat().Revive();
  if (!server.field_manager().TransferUser(user, target,
                                           game::field::FieldClock::now()) ||
      user.field() == nullptr) {
    return;
  }
  // OnUserRespawn needs the CUserLocal and CField the SetField just built
  user.socket().SendPacket(net::packets::user::UserRespawn(
      user.character_id(), net::packets::user::UserRespawnResult::kRevived));
}

// RESERVEDINFO::Update 0x528D30 case 2 sends the scene's field with no portal
void TransferAfterReservedEffect(ChannelServer& server, user::User& user,
                                 const uint8_t field_key,
                                 const int32_t target_field,
                                 net::InPacket& packet) {
  const std::string_view portal_name = packet.DecodeStr();
  if (packet.failed()) {
    user.socket().Close();
    return;
  }
  const auto now = game::field::FieldClock::now();
  game::field::FieldInstance* instance =
      user.field() != nullptr ? user.field()->instance() : nullptr;
  if (portal_name.empty() && field_key == user.field_key() && !user.dead() &&
      instance != nullptr) {
    if (const std::optional<game::field::TransferTarget> routed =
            instance->RouteRequestedTransfer(user, target_field, now)) {
      server.field_manager().TransferUser(user, *routed, now);
      return;
    }
  }
  if (!portal_name.empty() || field_key != user.field_key() || user.dead() ||
      !user.conversation().TakeReservedTransfer(target_field, now)) {
    util::LogInfo(
        "[{}] Transfer of character {} to field {} refused: no scene sends "
        "there (portal '{}', key {}, field key {})",
        server.name(), user.character_id(), target_field, portal_name,
        field_key, user.field_key());
    RefuseTransferField(user);
    return;
  }
  user.conversation().ReleaseDirectionModes();
  game::field::TransferTarget target;
  target.field_id = target_field;
  // A scene inside an instance plays its next field in the same copy
  if (instance != nullptr && instance->Contains(target_field)) {
    target.instance = instance->id();
  }
  server.field_manager().TransferUser(user, target, now);
}

}  // namespace

// CField::SendTransferFieldRequest 0x79CAB0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTransferFieldRequest) {
  const uint8_t field_key = packet.Decode1();
  const auto target_field = static_cast<int32_t>(packet.Decode4());
  const uint32_t check = packet.Decode4();
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  if (check != TransferFieldCheck(client, target_field)) {
    util::LogWarn(
        "[{}] Transfer of character {} to field {} refused: check word {:#x}, "
        "expected {:#x}",
        server.name(), client.character_id(), target_field, check,
        TransferFieldCheck(client, target_field));
    RefuseTransferField(client);
    return;
  }
  game::field::Field* field = client.field();
  if (field != nullptr && target_field == kTargetDeathReturn) {
    ReturnAfterDeath(server, client, field_key, packet);
    return;
  }
  if (field == nullptr) {
    RefuseTransferField(client);
    return;
  }
  if (target_field != kTargetFromPortal) {
    TransferAfterReservedEffect(server, client, field_key, target_field,
                                packet);
    return;
  }
  if (client.dead()) {
    util::LogWarn("[{}] Portal transfer of character {} refused: dead",
                  server.name(), client.character_id());
    RefuseTransferField(client);
    return;
  }
  game::field::TransferFieldRequest request;
  request.field_key = field_key;
  request.portal_name = packet.DecodeStr();
  request.position.x = static_cast<int16_t>(packet.Decode2());
  request.position.y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  if (request.field_key == client.field_key() &&
      game::field::TakePartyQuestPortal(client, request.portal_name,
                                        server.field_manager(),
                                        game::field::FieldClock::now()) ==
          game::field::PartyQuestPortalResult::kAnswered) {
    return;
  }
  if (field->TakeInFieldLinkPortal(client, request)) {
    return;
  }
  const std::optional<game::field::TransferTarget> target =
      field->OnUserTransferFieldRequest(client, request);
  if (!target) {
    RefuseTransferField(client);
    return;
  }
  server.field_manager().TransferUser(client, *target,
                                      game::field::FieldClock::now());
}

// CField::OnFieldRespawn 0x790DB0 echoes LP 692 after the client revived
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFieldRespawn) {
  const uint32_t character_id = packet.Decode4();
  const uint32_t result = packet.Decode4();
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  if (character_id != client.character_id() ||
      result !=
          std::to_underlying(net::packets::user::UserRespawnResult::kRevived)) {
    util::LogWarn("[{}] Character {} echoed respawn of {} with result {}",
                  server.name(), client.character_id(), character_id, result);
  }
}

}  // namespace lonems::server
