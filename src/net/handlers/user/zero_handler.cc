#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"
#include "game/job/job.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/zero/zero.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::skill::SkillEvent;
using game::skill::SkillEventData;
using game::skill::SkillId;

constexpr int32_t kDualCombat =
    game::skill::SkillIdValue(SkillId::kZeroJrDualCombat1270);

bool IsZero(const user::User& user, const std::string_view what) {
  if (game::job::IsZeroJob(user.character_data().character_stat().job)) {
    return true;
  }
  util::LogInfo("[Zero] {} {} refused: not a Zero job", user.character_id(),
                what);
  return false;
}

void RunDualCombatEvent(user::User& user, const SkillEvent event,
                        SkillEventData& data) {
  data.subject_skill_id = kDualCombat;
  game::skill::RunSkillEvents(user, event, data);
}

}  // namespace

// CUserLocal::BroadcastAffectedEffectToSplit 0x149BF40: u32 skill, u8 level
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kBroadcastAffectedEffectToSplit) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  const uint8_t level = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Zero] {} CP 390 malformed", client.character_id());
    return;
  }
  if (IsZero(client, "affected effect relay")) {
    game::skill::RelayZeroAffectedEffect(client, skill_id, level);
  }
}

// CUserZeroSub::Tag 0x1587CAC: u32 nMP, u32 nSubMP after the swap
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kZeroTag) {
  SkillEventData data;
  data.tag.mp = static_cast<int32_t>(packet.Decode4());
  data.tag.sub_mp = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Zero] {} CP 309 malformed", client.character_id());
    return;
  }
  if (IsZero(client, "tag")) {
    RunDualCombatEvent(client, SkillEvent::kTag, data);
  }
}

// SendZeroShareCashEquipPart 0x16D78FC: u32 body part, u8 link
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kZeroShareCashEquipPart) {
  SkillEventData data;
  data.zero_share_cash_part.body_part = packet.Decode4();
  const uint8_t link = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 || link > 1) {
    util::LogWarn("[Zero] {} CP 310 malformed", client.character_id());
    return;
  }
  data.zero_share_cash_part.link = link != 0;
  if (IsZero(client, "cash part link")) {
    RunDualCombatEvent(client, SkillEvent::kZeroShareCashPart, data);
  }
}

// UpdateZeroTagCoolTimeOut 0x1493700: an empty body
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kZeroLastAssistState) {
  if (packet.remaining() != 0) {
    util::LogWarn("[Zero] {} CP 311 malformed", client.character_id());
    return;
  }
  SkillEventData data;
  if (IsZero(client, "last assist")) {
    RunDualCombatEvent(client, SkillEvent::kZeroLastAssist, data);
  }
}

}  // namespace lonems::server
