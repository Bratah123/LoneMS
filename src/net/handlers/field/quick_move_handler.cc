#include <cstdint>
#include <optional>
#include <tuple>

#include "game/field/field.h"
#include "game/field/quick_move/quick_move.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/npc_shop.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/npc_info.h"

namespace lonems::server {

namespace {

const game::field::QuickMoveInfo* FindListed(const user::User& user,
                                             const int32_t template_id) {
  const game::field::QuickMoveInfo* info =
      game::field::QuickMoveInfosFor(user.field()->field_template(),
                                     util::NowUnixMillis())
          .FindByTemplate(template_id);
  if (info == nullptr) {
    return nullptr;
  }
  const int32_t level = user.character_data().character_stat().level;
  return level >= info->level_min ? info : nullptr;
}

}  // namespace

// CUIQuickMove::SelectQuickMove 0x11AC690. Starts the NPC's script, no spawn
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMakeEnterFieldPacketForQuickMove) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const auto template_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const game::field::QuickMoveInfo* info = FindListed(client, template_id);
  if (info == nullptr ||
      wz::NpcInfo::Get().GetNpcTemplate(template_id) == nullptr) {
    util::LogWarn("[QuickMove] npc {} is not listed in field {} ({} {})",
                  template_id, field->field_id(),
                  client.character_data().character_stat().character_name,
                  client.character_id());
    return;
  }
  if (HasOpenConversation(server, client)) {
    return;
  }
  client.clear_conversation();
  client.set_selected_npc_object_id(0);
  if (info->script_name) {
    std::ignore =
        RunNamedNpcScript(server, client, *info->script_name, template_id);
    return;
  }
  if (TryOpenShopForNpc(server, client, template_id, std::nullopt)) {
    return;
  }
  StartNpcConversation(server, client, template_id);
}

// SelectQuickMove 0x11AC690 sends the qmi id of an entry with no NPC
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserQuickMoveScript) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const auto qmi_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  util::LogWarn(
      "[QuickMove] qmi {} asked for a script, and no entry without an NPC "
      "is configured ({} {})",
      qmi_id, client.character_data().character_stat().character_name,
      client.character_id());
}

}  // namespace lonems::server
