#include <cstdint>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/growth_helper/growth_helper.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::server {

namespace {

// CUIGrowthHelper::CheckFieldTransfer 0xF98840 refuses FIELDOPT 0x40
constexpr uint32_t kFieldOptTeleportItemLimit = 0x40;

void TransferByGrowthHelper(ChannelServer& server, user::User& user,
                            net::InPacket& packet) {
  const auto target_field = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] Malformed growth helper transfer from character {}",
                  server.name(), user.character_id());
    return;
  }
  const game::field::Field* field = user.field();
  const bool limited =
      (static_cast<uint32_t>(field->field_template().field_limit()) &
       kFieldOptTeleportItemLimit) != 0;
  if (user.dead() || limited || target_field == field->field_id() ||
      !game::field::IsGrowthHelperField(target_field) ||
      wz::FieldInfo::Get().GetField(target_field) == nullptr) {
    util::LogWarn(
        "[{}] Growth helper transfer of character {} from field {} to {} "
        "refused",
        server.name(), user.character_id(), field->field_id(), target_field);
    return;
  }
  game::field::TransferTarget target;
  target.field_id = target_field;
  server.field_manager().TransferUser(user, target,
                                      game::field::FieldClock::now());
}

}  // namespace

// CUIGrowthHelper::TryFieldTransfer 0xF98A50 and SendCheckIt 0xF97CF0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserGrowthHelperRequest) {
  if (client.field() == nullptr) {
    return;
  }
  const uint16_t mode = packet.Decode2();
  if (packet.failed()) {
    return;
  }
  if (mode == game::field::kGrowthHelperFieldTransfer) {
    TransferByGrowthHelper(server, client, packet);
    return;
  }
  util::LogInfo("[{}] Growth helper mode {} from character {} is not built",
                server.name(), mode, client.character_id());
}

}  // namespace lonems::server
