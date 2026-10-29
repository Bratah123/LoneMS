#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/chat_socket/chat_socket_packet.h"
#include "server/chat/chat_server.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// sub_604520: CNP 15 without a room sends 0, with one 1 and the room key
enum class OnlineMessageRequestType : uint32_t {
  kNoRoom = 0,
  kRoom = 1,
};

}  // namespace

// CUIMTalk_SendCreateChatRoomRequest 0x13111A0. Rooms are not built
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kCreateChatRoomRequest) {
  client.socket().SendPacket(
      net::packets::chat_socket::CreateChatRoomResultFailed());
}

// CUIStatusBar::SendGroupMessage 0x12FB3EF: a line to a room, none exists
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kChatMessage) {
  util::LogDebug("[{}] Character {} chatted to a room that does not exist.",
                 server.name(), client.character_id());
}

// sub_603690 / sub_603240: u32 account id, u32 character id
LONEMS_PACKET_HANDLER(ChatServer,
                      opcode::ChatClient::kGetChatRoomDataByAIDRequest) {
  const uint32_t account_id = packet.Decode4();
  const uint32_t character_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 ||
      account_id != client.account_id() ||
      character_id != client.character_id()) {
    return;
  }
  client.socket().SendPacket(
      net::packets::chat_socket::GetChatRoomDataByAIDResultNoRoom());
}

// CUIMTalk_SendInviteChatUserRequest 0x13127E0. Rooms are not built
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kInviteChatUserRequest) {
  client.socket().SendPacket(
      net::packets::chat_socket::InviteChatUserResultFailed());
}

// sub_1306470: i64 room key. The client drops the room on an empty list
LONEMS_PACKET_HANDLER(ChatServer, opcode::ChatClient::kQuitChatRoomRequest) {
  const auto room_key = static_cast<int64_t>(packet.Decode8());
  if (packet.failed() || packet.remaining() != 0 || room_key <= 0) {
    return;
  }
  client.socket().SendPacket(
      net::packets::chat_socket::QuitChatRoomResultLeft(room_key));
}

// sub_603CF0: i64 room key of a line the client has no room for
LONEMS_PACKET_HANDLER(ChatServer,
                      opcode::ChatClient::kGetChatRoomDataByRoomKeyRequest) {
  client.socket().SendPacket(
      net::packets::chat_socket::GetChatRoomDataByRoomKeyResultFailed());
}

// sub_604520: u32 character id, u32 type, an i64 room key for kRoom
LONEMS_PACKET_HANDLER(ChatServer,
                      opcode::ChatClient::kGetOnlineMessageRequest) {
  const uint32_t character_id = packet.Decode4();
  const auto type = static_cast<OnlineMessageRequestType>(packet.Decode4());
  if (type == OnlineMessageRequestType::kRoom) {
    [[maybe_unused]] const uint64_t room_key = packet.Decode8();
  }
  if (packet.failed() || packet.remaining() != 0 ||
      character_id != client.character_id() ||
      (type != OnlineMessageRequestType::kNoRoom &&
       type != OnlineMessageRequestType::kRoom)) {
    return;
  }
  client.socket().SendPacket(
      net::packets::chat_socket::GetOnlineMessageResultEmpty());
}

// sub_6033E0: i64 room key whose unread flag the client cleared
LONEMS_PACKET_HANDLER(ChatServer,
                      opcode::ChatClient::kUpdateLastReadDateRequest) {}

}  // namespace lonems::server
