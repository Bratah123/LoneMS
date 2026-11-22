#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_item_use.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CUISkillForZero 0x124CBDF and CUISkillEx 0x122F50D send 0 for one point
constexpr int32_t kSkillUpOnePointCount = 0;

}  // namespace

// CWvsContext::SendSkillUpRequest 0x16DA630: update time, skill id, count
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillUpRequest) {
  static_cast<void>(packet.Decode4());
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  const auto count = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a malformed skill up request", server.name(),
                  client.character_id());
    client.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            client.character_data(), {}, true, false));
    return;
  }
  client.skills().OnSkillUpRequest(skill_id,
                                   count == kSkillUpOnePointCount ? 1 : count);
}

// CWvsContext::SendHyperSkillUpRequest 0x16DA6F0: update time, skill id
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserHyperSkillUpRequest) {
  static_cast<void>(packet.Decode4());
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a malformed hyper skill up request",
                  server.name(), client.character_id());
    client.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            client.character_data(), {}, true, false));
    return;
  }
  client.skills().OnHyperSkillUpRequest(skill_id);
}

// CWvsContext::SendSkillLearnItemUseRequest 0x16A46B0: time, slot, item id
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserSkillLearnItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a malformed skill learn item request",
                  server.name(), client.character_id());
    client.socket().SendPacket(net::packets::wvs_context::SkillLearnItemResult(
        net::packets::wvs_context::SkillLearnItemOutcome{
            .character_id = client.character_id(), .item_id = item_id},
        true));
    return;
  }
  client.item_use().OnSkillLearnItemUseRequest(position, item_id);
}

// SendHyperSkillResetRequest 0x16DA7A0 is exclusive. The reset is not built
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserHyperSkillResetRequset) {
  static_cast<void>(packet.Decode4());
  const int32_t all = packet.Decode1();
  const int32_t type = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a malformed hyper skill reset request",
                  server.name(), client.character_id());
  } else {
    util::LogInfo("[{}] {} hyper skill reset (all {}, type {}) refused",
                  server.name(), client.character_id(), all, type);
  }
  client.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      client.character_data(), {}, true, false));
}

// Empty, from CheckDragonFury 0x16D5BB0, CheckReincarnation 0x16D56E0,
// OnTemporaryStatSet 0x16F0B50 and Reset 0x16D3660. No reply
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCalcDamageStatSetRequest) {
  if (packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a calc damage stat request with a body",
                  server.name(), client.character_id());
    return;
  }
  client.buffs().OnCalcDamageStatSetRequest();
}

// CWvsContext::CheckTemporaryStatDuration 0x16D3E70, empty, 200 ms apart
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserTemporaryStatUpdateRequest) {
  if (packet.remaining() != 0) {
    util::LogWarn("[{}] {} sent a temporary stat update request with a body",
                  server.name(), client.character_id());
    return;
  }
  client.buffs().CheckTemporaryStatDuration();
}

}  // namespace lonems::server
