#ifndef LONEMS_NET_PACKETS_CHAT_SOCKET_CHAT_SOCKET_PACKET_H_
#define LONEMS_NET_PACKETS_CHAT_SOCKET_CHAT_SOCKET_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::chat_socket {

// CChatSocket::OnLoginResult 0x603690: 0 logs in, else it closes the socket
enum class ChatLoginResult : uint8_t {
  kSuccess = 0,
  kRefused = 1,
};

// CChatSocket::OnEnterGuildChatRoomResult 0x603240: 0 enters, else stays closed
enum class EnterGuildChatRoomResultCode : uint8_t {
  kEntered = 0,
  kRefused = 1,
};

// CChatSocket::OnCreateChatRoomResult, LNP 7, 9: nonzero shows StringPool 12583
enum class ChatRoomResultCode : uint8_t {
  kSuccess = 0,
  kFailed = 1,
};

// CChatSocket::ProcessPacket 0x6061B0 case 1 (LNP 1)
[[nodiscard]] OutPacket LoginResult(ChatLoginResult result);

// CChatSocket::OnAliveReq 0x6031C0 (LNP 13): the client answers with CNP 14
[[nodiscard]] OutPacket AliveReq();

// CChatSocket::OnEnterGuildChatRoomResult 0x603240 (LNP 15)
[[nodiscard]] OutPacket EnterGuildChatRoomResult(
    EnterGuildChatRoomResultCode result);

// CChatSocket::OnGuildChatMessage 0x6019A0 (LNP 18): a guild line, own included
[[nodiscard]] OutPacket GuildChatMessage(uint32_t sender_account_id,
                                         uint32_t sender_character_id,
                                         int64_t sent_at_unix_millis,
                                         std::string_view text);

// CChatSocket::OnFriendChatMessage 0x601BA0 (LNP 19): an all-friends line
[[nodiscard]] OutPacket FriendChatMessage(uint32_t sender_account_id,
                                          uint32_t sender_character_id,
                                          int64_t sent_at_unix_millis,
                                          std::string_view text);

// CChatSocket::OnGetChatRoomDataByAIDResult 0x604520: asks offline lines next
[[nodiscard]] OutPacket GetChatRoomDataByAIDResultNoRoom();

// CChatSocket::OnGetOnlineMessageResult 0x604000 (LNP 14) with nothing stored
[[nodiscard]] OutPacket GetOnlineMessageResultEmpty();

// CChatSocket::OnCreateChatRoomResult 0x604A70 (LNP 3)
[[nodiscard]] OutPacket CreateChatRoomResultFailed();

// CChatSocket::OnInviteChatUserResult 0x605D00 (LNP 7)
[[nodiscard]] OutPacket InviteChatUserResultFailed();

// CChatSocket::OnGetChatRoomDataByRoomKeyResult 0x604F90 (LNP 9)
[[nodiscard]] OutPacket GetChatRoomDataByRoomKeyResultFailed();

// CChatSocket::OnQuitChatRoomResult 0x605760: no own account drops the room
[[nodiscard]] OutPacket QuitChatRoomResultLeft(int64_t room_key);

}  // namespace lonems::net::packets::chat_socket

#endif  // LONEMS_NET_PACKETS_CHAT_SOCKET_CHAT_SOCKET_PACKET_H_
