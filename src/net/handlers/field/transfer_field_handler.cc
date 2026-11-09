#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/revive/revive.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CUserLocal::CheckPortal_Collision 0x14D9D40 sends -1 for a portal
constexpr int32_t kTargetFromPortal = -1;
// CUIBattleRevive 0x11B4040 and CField_Hekaton::Update 0x7FFD00 on death
constexpr int32_t kTargetDeathReturn = 0;

// The u8 after the portal name in a live capture, in an order the VM hides
constexpr size_t kTransferTailBytes = 3;

void RefuseTransferField(user::User& user) {
  user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
      net::packets::field::TransferFieldReqIgnoredCode::kCannotGoThere));
}

// 0x11B4040 passes 0 for every argument but arg3, so one byte is the type
game::revive::ReviveType DecodeReviveType(const user::User& user,
                                          net::InPacket& packet) {
  std::array<uint8_t, kTransferTailBytes> tail{};
  for (uint8_t& byte : tail) {
    byte = packet.remaining() != 0 ? packet.Decode1() : 0;
  }
  if (std::ranges::count_if(tail,
                            [](const uint8_t byte) { return byte != 0; }) > 1) {
    util::LogWarn("[Channel] {} death return tail {} {} {} has two values",
                  user.character_id(), tail[0], tail[1], tail[2]);
    return game::revive::ReviveType::kReturn;
  }
  return static_cast<game::revive::ReviveType>(std::ranges::max(tail));
}

void ReturnAfterDeath(ChannelServer& server, user::User& user,
                      const uint8_t field_key, net::InPacket& packet) {
  game::field::Field* field = user.field();
  [[maybe_unused]] const uint32_t unknown_after_target = packet.Decode4();
  const std::string_view portal_name = packet.DecodeStr();
  if (packet.failed()) {
    user.socket().Close();
    return;
  }
  const game::revive::ReviveType revive = DecodeReviveType(user, packet);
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
  const bool here =
      revive == game::revive::ReviveType::kAccept && user.UseUpgradeTomb();
  const game::field::TransferTarget target =
      here ? field->UpgradeTombReviveTarget(user)
           : field->DeathReturnTarget(user);
  user.Revive();
  server.field_manager().TransferUser(user, target,
                                      game::field::FieldClock::now());
}

// RESERVEDINFO::Update 0x528D30 case 2 sends the scene's field with no portal
void TransferAfterReservedEffect(ChannelServer& server, user::User& user,
                                 const uint8_t field_key,
                                 const int32_t target_field,
                                 net::InPacket& packet) {
  [[maybe_unused]] const uint32_t unknown_after_target = packet.Decode4();
  const std::string_view portal_name = packet.DecodeStr();
  if (packet.failed()) {
    user.socket().Close();
    return;
  }
  const auto now = game::field::FieldClock::now();
  if (!portal_name.empty() || field_key != user.field_key() || user.dead() ||
      !user.TakeReservedTransfer(target_field, now)) {
    util::LogInfo(
        "[{}] Transfer of character {} to field {} refused: no scene sends "
        "there (portal '{}', key {}, field key {})",
        server.name(), user.character_id(), target_field, portal_name,
        field_key, user.field_key());
    RefuseTransferField(user);
    return;
  }
  user.ReleaseDirectionModes();
  game::field::TransferTarget target;
  target.field_id = target_field;
  // A scene inside an instance plays its next field in the same copy
  if (const game::field::FieldInstance* instance =
          user.field() != nullptr ? user.field()->instance() : nullptr;
      instance != nullptr && instance->Contains(target_field)) {
    target.instance = instance->id();
  }
  server.field_manager().TransferUser(user, target, now);
}

}  // namespace

// CField::SendTransferFieldRequest 0x79CAB0 (layout from a live capture)
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTransferFieldRequest) {
  const uint8_t field_key = packet.Decode1();
  const auto target_field = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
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
  static_cast<void>(packet.Decode4());
  game::field::TransferFieldRequest request;
  request.field_key = field_key;
  request.portal_name = packet.DecodeStr();
  request.position.x = static_cast<int16_t>(packet.Decode2());
  request.position.y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    client.socket().Close();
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

}  // namespace lonems::server
