#include <chrono>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/field/map_transfer_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/profession/user_profession.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::server {
namespace {

// CWvsContext::SendFieldTransferRequest 0x16DE350 sends this QuestEx id
constexpr uint16_t kArdentmillTransferQuest = 7860;
constexpr uint16_t kArdentmillReturnQuest = 7082;
constexpr int32_t kArdentmillField = 910001000;
constexpr std::chrono::minutes kArdentmillCooldown{30};
constexpr std::string_view kArdentmillCoolTimeKey = "coolTime";

// Util::FTDateTimeFromStr 0xD938F0 reads the QuestEx timestamp in UTC
std::string ArdentmillDateTime(const std::chrono::sys_seconds time) {
  return std::format("{:%Y/%m/%d %T}", time);
}

bool TransferToArdentmill(game::field::FieldManager& fields, user::User& user) {
  constexpr int32_t kFieldLimits =
      game::constants::kFieldOptPortalScrollLimit |
      game::constants::kFieldOptSpecificPortalScrollLimit;
  const game::field::Field* origin = user.field();
  if (!user.in_field() || user.dead() || origin->instance() != nullptr ||
      origin->field_id() == kArdentmillField ||
      (origin->field_template().field_limit() & kFieldLimits) != 0) {
    return false;
  }
  const auto now = std::chrono::floor<std::chrono::seconds>(
      std::chrono::system_clock::now());
  const std::string_view cool_time = user.character_data().GetQuestEx(
      kArdentmillTransferQuest, kArdentmillCoolTimeKey);
  if (!cool_time.empty() && cool_time > ArdentmillDateTime(now)) {
    return false;
  }
  const auto tick = game::field::FieldClock::now();
  const game::field::Field* destination =
      fields.GetOrCreate(kArdentmillField, tick);
  const wz::Portal* entry =
      destination == nullptr
          ? nullptr
          : destination->field_template().GetPortalByName("st00");
  if (entry == nullptr || !std::in_range<uint8_t>(entry->sn)) {
    return false;
  }
  const int32_t return_field = origin->field_id();
  const int32_t return_portal = origin->NearestStartPoint(
      user.position(), user.character_data().character_stat().portal);
  game::field::TransferTarget target;
  target.field_id = kArdentmillField;
  target.portal = static_cast<uint8_t>(entry->sn);
  if (!fields.TransferUser(user, target, tick) || user.field() != destination) {
    return false;
  }
  user.quests().SetQuestEx(kArdentmillReturnQuest, "field",
                           std::to_string(return_field));
  user.quests().SetQuestEx(kArdentmillReturnQuest, "portal",
                           std::to_string(return_portal));
  user.quests().SetQuestEx(kArdentmillTransferQuest, kArdentmillCoolTimeKey,
                           ArdentmillDateTime(now + kArdentmillCooldown));
  return true;
}

}  // namespace

// CWvsContext::SendFieldTransferRequest 0x16DE350
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserFieldTransferRequest) {
  if (packet.remaining() != sizeof(uint16_t) ||
      packet.Decode2() != kArdentmillTransferQuest || packet.failed() ||
      !TransferToArdentmill(server.field_manager(), client)) {
    client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  }
}

// CUIMakingSkill::OnButtonClicked 0x1070370, the Meister effect box
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kReqMakingSkillEff) {
  const uint8_t on = packet.Decode1();
  if (packet.failed() || on > 1) {
    return;
  }
  client.profession().OnMeisterEffectToggle(on != 0,
                                            game::field::FieldClock::now());
}

// CUIStudyMakingSkill::Update 0x13242E0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMirrorStudyComplete) {
  const auto grade = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  client.profession().OnMirrorStudyComplete(grade);
}

}  // namespace lonems::server
