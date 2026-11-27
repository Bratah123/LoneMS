#include <algorithm>
#include <array>
#include <cstdint>
#include <expected>
#include <string_view>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/npc_pool.h"
#include "game/npc/npc.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "script/binding/portal.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "script/script_type.h"
#include "server/channel/channel_server.h"
#include "server/channel/npc_shop.h"
#include "server/channel/script_conversation.h"
#include "user/companion/user_companion.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::server {

namespace {

// CPortalList::RestorePortal 0xBDA4A0: a collision script portal (pt 9)
constexpr int32_t kCollisionScriptPortalType = 9;
// CUserLocal::HandleUpKeyDown 0x14DA2A0 sends 244 for these pt values
constexpr std::array<int32_t, 4> kUpKeyScriptPortalTypes = {7, 8, 11, 14};
// HandleUpKeyDown 0x14DA2A0 takes the script branch only for this tm
constexpr int32_t kNoTargetField = 999999999;
// CPortalList::RestorePortal 0xBDA4A0: hRange and vRange default to this
constexpr int32_t kDefaultPortalRange = 100;
// HandleUpKeyDown 0x14DA2A0 passes 20 to CPortalList::FindPortal 0xBD6310
constexpr int32_t kUpKeyPortalHalfWidth = 20;
// CPortalList::FindPortal 0xBD6310 reaches 50 above and below the portal
constexpr int32_t kUpKeyPortalHalfHeight = 50;

// The client's PtInRect: left and top inclusive, right and bottom exclusive
bool InRect(const int32_t x, const int32_t y, const int32_t left,
            const int32_t top, const int32_t right, const int32_t bottom) {
  return x >= left && x < right && y >= top && y < bottom;
}

int32_t RangeOrDefault(const int32_t range) {
  return range != 0 ? range : kDefaultPortalRange;
}

// CPortalList::FindPortal_Collision 0xBD6470 and FindPortal 0xBD6310
bool CanRequestPortalScript(const wz::Portal& portal, const int32_t x,
                            const int32_t y) {
  if (portal.type == kCollisionScriptPortalType) {
    const int32_t half_width = RangeOrDefault(portal.h_range) / 2;
    const int32_t half_height = RangeOrDefault(portal.v_range) / 2;
    return InRect(x, y, portal.x - half_width, portal.y - half_height,
                  portal.x + half_width, portal.y + half_height);
  }
  return std::ranges::contains(kUpKeyScriptPortalTypes, portal.type) &&
         portal.target_field == kNoTargetField &&
         InRect(x, y, portal.x - kUpKeyPortalHalfWidth,
                portal.y - kUpKeyPortalHalfHeight,
                portal.x + kUpKeyPortalHalfWidth,
                portal.y + kUpKeyPortalHalfHeight);
}

}  // namespace

// CUserLocal::TalkToNpc 0xB66570: npc object id, then the user's x and y
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSelectNpc) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t object_id = packet.Decode4();
  [[maybe_unused]] const uint16_t x = packet.Decode2();
  [[maybe_unused]] const uint16_t y = packet.Decode2();
  if (packet.failed() || HasOpenConversation(server, client)) {
    return;
  }
  client.conversation().clear_conversation();
  const game::npc::Npc* npc = field->npc_pool().Find(object_id);
  if (npc == nullptr) {
    // CDragon::NeedToTalk 0x6EA550: a click on the dragon sends Mir's template
    if (const auto template_id = static_cast<int32_t>(object_id);
        client.companion().HasCompanionNpc(template_id)) {
      client.conversation().set_selected_npc_object_id(0);
      StartNpcConversation(server, client, template_id);
    }
    return;
  }
  if (!npc->enabled()) {
    util::LogDebug("[Script] npc {} ({}) is disabled, talk from {} refused",
                   object_id, npc->template_id(), client.character_id());
    return;
  }
  client.conversation().set_selected_npc_object_id(object_id);
  if (TryOpenShopForNpc(server, client, npc->template_id(), object_id)) {
    return;
  }
  StartNpcConversation(server, client, npc->template_id());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserScriptMessageAnswer) {
  const std::optional<script::ConversationHandle>& open =
      client.conversation().handle();
  if (!open) {
    return;
  }
  const script::ConversationHandle handle = *open;
  server.field_manager().script_engine().Answer(handle, packet);
  FinishScriptStep(server, client, handle);
}

// CUserLocal::CheckPortal_Collision 0x14D9D40 and HandleUpKeyDown 0x14DA2A0
// Field key, portal name, then the user's x and y
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserPortalScriptRequest) {
  const uint8_t field_key = packet.Decode1();
  const std::string_view portal_name = packet.DecodeStr();
  const auto x = static_cast<int16_t>(packet.Decode2());
  const auto y = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    client.socket().Close();
    return;
  }
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  const game::field::Field* field = client.field();
  const wz::Portal* portal =
      field != nullptr ? field->field_template().GetPortalByName(portal_name)
                       : nullptr;
  const game::field::FieldInstance* instance =
      field != nullptr ? field->instance() : nullptr;
  if (instance != nullptr && instance->strict_portals() &&
      instance->IsMember(client.character_id()) &&
      (field_key != client.field_key() || packet.remaining() != 0 ||
       portal == nullptr || portal->script.empty() ||
       HasOpenConversation(server, client) ||
       !CanRequestPortalScript(*portal, x, y) ||
       !game::field::Field::IsUserAtPortal(client, *portal))) {
    client.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
        net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed));
    return;
  }
  if (field == nullptr || field_key != client.field_key()) {
    return;
  }
  if (game::field::TakePartyQuestPortal(client, portal_name,
                                        server.field_manager(),
                                        game::field::FieldClock::now()) ==
      game::field::PartyQuestPortalResult::kAnswered) {
    // A declared exit moved the user, which gives the user a new field key
    if (client.field_key() != field_key) {
      client.conversation().PlayPortalSe();
    }
    return;
  }
  if (portal == nullptr || portal->script.empty() ||
      HasOpenConversation(server, client)) {
    return;
  }
  if (!CanRequestPortalScript(*portal, x, y)) {
    util::LogWarn(
        "[Script] portal '{}' in field {} requested from ({}, {}), out of "
        "its range ({} {})",
        portal->name, field->field_id(), x, y,
        client.character_data().character_stat().character_name,
        client.character_id());
    return;
  }
  client.conversation().clear_conversation();
  script::ConversationStart start = MakeScriptStart(
      server, script::ScriptType::kPortal, portal->script, client);
  start.portal =
      script::Portal{.portal = portal, .field_id = field->field_id()};
  const auto started =
      server.field_manager().script_engine().Start(std::move(start));
  if (!started) {
    if (started.error() == script::StartError::kScriptNotFound) {
      util::LogInfo(
          "[Script] portal '{}' in field {} has no script, add "
          "scripts/portal/{}.luau ({} {})",
          portal->name, field->field_id(), portal->script,
          client.character_data().character_stat().character_name,
          client.character_id());
    }
    return;
  }
  FinishScriptStep(server, client, *started);
}

}  // namespace lonems::server
