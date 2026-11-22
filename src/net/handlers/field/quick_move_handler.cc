#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>

#include "game/field/field.h"
#include "game/field/quick_move/quick_move.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/npc_shop.h"
#include "server/channel/script_conversation.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/npc_info.h"

namespace lonems::server {

namespace {

void OpenQuickMove(ChannelServer& server, user::User& client,
                   net::InPacket& packet, const bool by_qmi_id) {
  const game::field::Field* field = client.field();
  const auto id = static_cast<int32_t>(packet.Decode4());
  if (field == nullptr || packet.failed()) {
    return;
  }
  const auto list = game::field::QuickMoveInfosFor(
      field->field_template(), field->key().instance, util::NowUnixMillis());
  const auto* info = by_qmi_id ? list.FindByQmiId(id) : list.FindByTemplate(id);
  if (info == nullptr || info->script.has_value() != by_qmi_id ||
      std::cmp_less(client.character_data().character_stat().level,
                    info->level_min)) {
    util::LogWarn("[QuickMove] entry {} is not available in field {} ({} {})",
                  id, field->field_id(),
                  client.character_data().character_stat().character_name,
                  client.character_id());
    return;
  }
  const int32_t template_id =
      info->script ? info->script->speaker_id : info->template_id;
  if (wz::NpcInfo::Get().GetNpcTemplate(template_id) == nullptr ||
      HasOpenConversation(server, client)) {
    return;
  }
  client.conversation().clear_conversation();
  client.conversation().set_selected_npc_object_id(0);
  if (info->script) {
    std::ignore =
        RunNamedNpcScript(server, client, info->script->name, template_id);
    return;
  }
  if (!TryOpenShopForNpc(server, client, template_id, std::nullopt)) {
    StartNpcConversation(server, client, template_id);
  }
}

}  // namespace

// CUIQuickMove::SelectQuickMove 0x11AC690
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMakeEnterFieldPacketForQuickMove) {
  OpenQuickMove(server, client, packet, false);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserQuickMoveScript) {
  OpenQuickMove(server, client, packet, true);
}

}  // namespace lonems::server
