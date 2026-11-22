#include <chrono>
#include <cstdint>
#include <span>

#include "game/familiar/familiar.h"
#include "game/field/field.h"
#include "game/field/move_path.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/companion/user_familiars.h"
#include "user/user.h"

namespace lonems::server {

// FamiliarController_SendMovePacket 0x15FE340
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarMove) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint8_t slot = packet.Decode1();
  const uint32_t familiar_id = packet.Decode4();
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed()) {
    return;
  }
  field->OnFamiliarMove(client, slot, familiar_id, raw_path, path);
}

// Familiar_TrySingleTargetAttack 0x73BCE0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kFamiliarSingleTargetAttack) {
  game::field::Field* field = client.field();
  game::familiar::FamiliarSingleTargetAttackRequest request;
  if (field == nullptr || !request.Decode(packet)) {
    return;
  }
  field->OnFamiliarSingleTargetAttack(client, request,
                                      std::chrono::steady_clock::now());
}

// Familiar_TryAttack 0x73C130
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarAttack) {
  game::field::Field* field = client.field();
  game::familiar::FamiliarAttackRequest request;
  if (field == nullptr || !request.Decode(packet)) {
    return;
  }
  field->OnFamiliarAttack(client, request, std::chrono::steady_clock::now());
}

// Familiar_SendSkillPacket 0x73A9F0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFamiliarSkill) {
  game::familiar::FamiliarSkillRequest request;
  if (client.field() == nullptr || !request.Decode(packet)) {
    return;
  }
  client.familiars().OnFamiliarSkillRequest(request,
                                            std::chrono::steady_clock::now());
}

}  // namespace lonems::server
