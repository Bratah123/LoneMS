#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "game/field/field_state.h"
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

void RefuseTransferField(user::User& user) {
  user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
      net::packets::field::TransferFieldReqIgnoredCode::kCannotGoThere));
}

}  // namespace

// CField::SendTransferFieldRequest 0x79CAB0: u8 field key, u32 target field,
// u32 unknown, str portal, u16 x, u16 y, 3 x u8 (live capture)
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTransferFieldRequest) {
  const uint8_t field_key = packet.Decode1();
  const auto target_field = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr || target_field != kTargetFromPortal) {
    util::LogInfo(
        "[{}] Transfer of character {} to field {} refused: only portal "
        "transfers are handled.",
        server.name(), client.character_id(), target_field);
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
