#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>

#include "command/command.h"
#include "game/chat/chat.h"
#include "game/constants/guild_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/alliance/alliance_service.h"
#include "world/guild/guild_service.h"

namespace lonems::server {

// CField::SendChatMsg 0x7AAD10: u32 update time, str text, u8 only balloon
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserChat) {
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  const std::string_view text = packet.DecodeStr();
  const bool only_balloon = packet.Decode1() != 0;
  if (packet.failed() || client.field() == nullptr) {
    return;
  }
  if (command::TryRun(server, client, text)) {
    return;
  }
  [[maybe_unused]] const bool shown =
      game::chat::UserChat(client, text, only_balloon, util::NowUnixMillis(),
                           std::chrono::steady_clock::now());
}

// CUIStatusBar::SendGroupMessage 0x12FAF70: u32 update time, u8 type, u8 n,
// n x u32 recipient, str text. The guild picks the recipients itself
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGroupMessage) {
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  const auto type =
      static_cast<net::packets::field::GroupMessageType>(packet.Decode1());
  const uint8_t count = packet.Decode1();
  for (uint8_t i = 0; i < count; ++i) {
    [[maybe_unused]] const uint32_t recipient = packet.Decode4();
  }
  const std::string_view text = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0 || text.empty() ||
      client.field() == nullptr) {
    return;
  }
  const bool alliance =
      type == net::packets::field::GroupMessageType::kAlliance;
  if (type != net::packets::field::GroupMessageType::kGuild && !alliance) {
    util::LogDebug("[Chat] Group message type {} from {} is not built.",
                   static_cast<int>(type), client.character_id());
    return;
  }
  if (text.size() > (alliance ? game::constants::kAllianceChatMaxLength
                              : game::constants::kGuildChatMaxLength)) {
    return;
  }
  world::guild::GuildService* guilds = server.guild_service();
  if (guilds == nullptr ||
      client.account().IsChatBlocked(util::NowUnixMillis()) ||
      !client.mutable_chat_helper().TryChat(text, false,
                                            std::chrono::steady_clock::now())) {
    return;
  }
  if (alliance) {
    guilds->alliances().Chat(client.character_id(), std::string(text));
    return;
  }
  guilds->Chat(client.character_id(), std::string(text));
}

}  // namespace lonems::server
