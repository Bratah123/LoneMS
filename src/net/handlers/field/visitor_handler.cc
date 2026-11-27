#include <cstdint>

#include "game/field/field.h"
#include "game/field/visitor/visitor.h"
#include "game/mob/mob_skill.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIVisitorResultBoard::OnButtonClicked 0x13FE290
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kVisitorRankBoardOk) {
  if (packet.remaining() != 0) {
    util::LogDebug("[Visitor] {} CP 922 malformed", client.character_id());
    return;
  }
  const game::field::Field* field = client.field();
  if (field == nullptr ||
      !game::field::IsVisitorResultField(field->field_id()) ||
      game::field::FindVisitorRules(client) == nullptr) {
    util::LogDebug("[Visitor] {} CP 922 outside a result room",
                   client.character_id());
    return;
  }
  util::LogDebug("[Visitor] {} result closed", client.character_id());
}

// CUserLocal::TryDoingMagicAttack 0x14FAE10, TryDoingShootAttack 0x14F1E30
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserAttackAffectedUser) {
  const uint32_t character_id = packet.Decode4();
  const auto mob_skill = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[Visitor] {} CP 628 malformed", client.character_id());
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr || mob_skill != game::mob::MobSkillIdValue(
                                           game::mob::MobSkillId::kRestraint)) {
    util::LogDebug("[Visitor] {} CP 628 for mob skill {} ignored",
                   client.character_id(), mob_skill);
    return;
  }
  // A client keeps sending this for a user who was restrained once
  static_cast<void>(field->OnUserAttackAffectedUser(
      client, character_id, game::field::FieldClock::now()));
}

}  // namespace lonems::server
