#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/chat/chat.h"
#include "game/constants/social/guild_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/chat_socket/chat_socket_packet.h"
#include "server/chat/chat_server.h"
#include "util/log.h"

namespace lonems::server {

// SendEnterGuildChatRoomRequest 0x603320: u32 guild id, u32 character id
LONEMS_PACKET_HANDLER(ChatServer,
                      opcode::ChatClient::kEnterGuildChatRoomRequest) {
  const uint32_t guild_id = packet.Decode4();
  const uint32_t character_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      character_id != client.character_id()) {
    client.socket().SendPacket(
        net::packets::chat_socket::EnterGuildChatRoomResult(
            net::packets::chat_socket::EnterGuildChatRoomResultCode::kRefused));
    return;
  }
  server.EnterGuildChatRoom(client, guild_id);
}

// CWvsContext::OnGuildResult 0x171BFD4: u32 guild id, the room is left
LONEMS_PACKET_HANDLER(ChatServer,
                      opcode::ChatClient::kQuitGuildChatRoomRequest) {
  const uint32_t guild_id = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  util::LogDebug("[{}] Character {} left guild chat room {}.", server.name(),
                 client.character_id(), guild_id);
}

// CUIStatusBar::SendGroupMessage 0x12FB4FF: u32 character id, u32 guild id,
// str text. The server checks the guild itself
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kGuildChatMessage) {
  const uint32_t character_id = packet.Decode4();
  const uint32_t guild_id = packet.Decode4();
  const std::string_view text = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0 ||
      character_id != client.character_id() || text.empty() ||
      text.size() > game::constants::kGuildChatMaxLength) {
    util::LogDebug("[{}] Dropped a guild chat line from character {}.",
                   server.name(), client.character_id());
    return;
  }
  server.SendGuildChat(client, guild_id, text);
}

// CUIStatusBar::SendGroupMessage 0x12FB489: u32 character id, str text,
// u32 n, n x u32 account id. The ids are the client's and never trusted
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kFriendChatMessage) {
  const uint32_t character_id = packet.Decode4();
  const std::string_view text = packet.DecodeStr();
  const uint32_t count = packet.Decode4();
  if (packet.failed() || count > kMaxFriendChatAccountIds ||
      packet.remaining() != size_t{count} * sizeof(uint32_t) ||
      character_id != client.character_id() || text.empty() ||
      text.size() > game::chat::kChatStringMax) {
    util::LogDebug("[{}] Dropped a friend chat line from character {}.",
                   server.name(), client.character_id());
    return;
  }
  server.SendFriendChat(client, text);
}

}  // namespace lonems::server
