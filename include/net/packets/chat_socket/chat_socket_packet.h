#ifndef LONEMS_NET_PACKETS_CHAT_SOCKET_CHAT_SOCKET_PACKET_H_
#define LONEMS_NET_PACKETS_CHAT_SOCKET_CHAT_SOCKET_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::chat_socket {

// sub_603690: 0 logs in, any other value makes the client close the socket
enum class ChatLoginResult : uint8_t {
  kSuccess = 0,
  kRefused = 1,
};

// sub_603240: 0 enters the guild room, any other value leaves it closed
enum class EnterGuildChatRoomResultCode : uint8_t {
  kEntered = 0,
  kRefused = 1,
};

// sub_604A70, sub_605D00, sub_604F90: a nonzero u8 shows StringPool 12583
enum class ChatRoomResultCode : uint8_t {
  kSuccess = 0,
  kFailed = 1,
};

// CChatSocket::ProcessPacket 0x6061B0 case 1 (LNP 1)
[[nodiscard]] OutPacket LoginResult(ChatLoginResult result);

// sub_6031C0 (LNP 13): the client answers with CNP 14
[[nodiscard]] OutPacket AliveReq();

// sub_603240 (LNP 15)
[[nodiscard]] OutPacket EnterGuildChatRoomResult(
    EnterGuildChatRoomResultCode result);

// sub_6019A0 (LNP 18): a guild line, the sender's own one included
[[nodiscard]] OutPacket GuildChatMessage(uint32_t sender_account_id,
                                         uint32_t sender_character_id,
                                         int64_t sent_at_unix_millis,
                                         std::string_view text);

// sub_601BA0 (LNP 19): an all-friends line
[[nodiscard]] OutPacket FriendChatMessage(uint32_t sender_account_id,
                                          uint32_t sender_character_id,
                                          int64_t sent_at_unix_millis,
                                          std::string_view text);

// sub_604520 (LNP 6) with no room: the client asks for offline lines next
[[nodiscard]] OutPacket GetChatRoomDataByAIDResultNoRoom();

// sub_604000 (LNP 14) with no stored room or guild and friend line
[[nodiscard]] OutPacket GetOnlineMessageResultEmpty();

// sub_604A70 (LNP 3)
[[nodiscard]] OutPacket CreateChatRoomResultFailed();

// sub_605D00 (LNP 7)
[[nodiscard]] OutPacket InviteChatUserResultFailed();

// sub_604F90 (LNP 9)
[[nodiscard]] OutPacket GetChatRoomDataByRoomKeyResultFailed();

// sub_605760 (LNP 8): a member list without the own account removes the room
[[nodiscard]] OutPacket QuitChatRoomResultLeft(int64_t room_key);

}  // namespace lonems::net::packets::chat_socket

#endif  // LONEMS_NET_PACKETS_CHAT_SOCKET_CHAT_SOCKET_PACKET_H_
