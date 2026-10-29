#include "net/packets/chat_socket/chat_socket_packet.h"

#include <cstdint>
#include <string_view>

#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::chat_socket {

namespace {

// sub_6019A0 reads two u32 before the sender and drops both
constexpr uint32_t kUnknownGuildChatMessage0 = 0;
constexpr uint32_t kUnknownGuildChatMessage4 = 0;
// sub_601BA0 reads one u32 before the sender and drops it
constexpr uint32_t kUnknownFriendChatMessage0 = 0;
// sub_6019A0 / sub_601BA0 pass it to CHATLOG_ADD 0x53BF60, the mobile mark
constexpr uint8_t kNotFromMobile = 0;
// sub_604520 asks for offline lines without a room for a key of 0 or less
constexpr int64_t kNoChatRoomKey = 0;
// sub_604000: the counts of stored room lines and guild or friend lines
constexpr uint32_t kNoStoredRooms = 0;
constexpr uint32_t kNoStoredLines = 0;
// sub_605760: the room's members after the quit, without the own account
constexpr uint32_t kNoRoomMembers = 0;

}  // namespace

OutPacket LoginResult(const ChatLoginResult result) {
  OutPacket packet(opcode::ChatServer::kLoginResult);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

OutPacket AliveReq() { return OutPacket(opcode::ChatServer::kAliveReq); }

OutPacket EnterGuildChatRoomResult(const EnterGuildChatRoomResultCode result) {
  OutPacket packet(opcode::ChatServer::kEnterGuildChatRoomResult);
  packet.Encode1(static_cast<uint8_t>(result));
  return packet;
}

OutPacket GuildChatMessage(const uint32_t sender_account_id,
                           const uint32_t sender_character_id,
                           const int64_t sent_at_unix_millis,
                           const std::string_view text) {
  OutPacket packet(opcode::ChatServer::kGuildChatMessage);
  packet.Encode4(kUnknownGuildChatMessage0);
  packet.Encode4(kUnknownGuildChatMessage4);
  packet.Encode4(sender_account_id);
  packet.Encode4(sender_character_id);
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(sent_at_unix_millis)));
  packet.EncodeStr(text);
  packet.Encode1(kNotFromMobile);
  return packet;
}

OutPacket FriendChatMessage(const uint32_t sender_account_id,
                            const uint32_t sender_character_id,
                            const int64_t sent_at_unix_millis,
                            const std::string_view text) {
  OutPacket packet(opcode::ChatServer::kFriendChatMessage);
  packet.Encode4(kUnknownFriendChatMessage0);
  packet.Encode4(sender_account_id);
  packet.Encode4(sender_character_id);
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(sent_at_unix_millis)));
  packet.EncodeStr(text);
  packet.Encode1(kNotFromMobile);
  return packet;
}

OutPacket GetChatRoomDataByAIDResultNoRoom() {
  OutPacket packet(opcode::ChatServer::kGetChatRoomDataByAIDResult);
  packet.Encode1(static_cast<uint8_t>(ChatRoomResultCode::kSuccess));
  packet.Encode8(static_cast<uint64_t>(kNoChatRoomKey));
  return packet;
}

OutPacket GetOnlineMessageResultEmpty() {
  OutPacket packet(opcode::ChatServer::kGetOnlineMessageResult);
  packet.Encode4(kNoStoredRooms);
  packet.Encode4(kNoStoredLines);
  return packet;
}

OutPacket CreateChatRoomResultFailed() {
  OutPacket packet(opcode::ChatServer::kCreateChatRoomResult);
  packet.Encode1(static_cast<uint8_t>(ChatRoomResultCode::kFailed));
  return packet;
}

OutPacket InviteChatUserResultFailed() {
  OutPacket packet(opcode::ChatServer::kInviteChatUserResult);
  packet.Encode1(static_cast<uint8_t>(ChatRoomResultCode::kFailed));
  return packet;
}

OutPacket GetChatRoomDataByRoomKeyResultFailed() {
  OutPacket packet(opcode::ChatServer::kGetChatRoomDataByRoomKeyResult);
  packet.Encode1(static_cast<uint8_t>(ChatRoomResultCode::kFailed));
  return packet;
}

OutPacket QuitChatRoomResultLeft(const int64_t room_key) {
  OutPacket packet(opcode::ChatServer::kQuitChatRoomResult);
  packet.Encode1(static_cast<uint8_t>(ChatRoomResultCode::kSuccess));
  packet.Encode8(static_cast<uint64_t>(room_key));
  packet.Encode4(kNoRoomMembers);
  return packet;
}

}  // namespace lonems::net::packets::chat_socket
