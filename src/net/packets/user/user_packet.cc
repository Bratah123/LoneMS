#include "net/packets/user/user_packet.h"

#include <cstdint>
#include <span>
#include <string_view>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

OutPacket UserChat(const UserChatMessage& message) {
  OutPacket packet(opcode::Server::kUserChat);
  packet.Encode4(message.character_id);
  packet.Encode1(message.admin ? 1 : 0);
  packet.EncodeStr(message.text);
  packet.Encode1(message.only_balloon ? 1 : 0);
  packet.Encode1(message.show_world_name ? 1 : 0);
  packet.Encode1(message.world_id);
  return packet;
}

OutPacket UserEffectRemote(const uint32_t character_id,
                           const UserEffectType type) {
  OutPacket packet(opcode::Server::kUserEffectRemote);
  packet.Encode4(character_id);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

OutPacket UserEffectLocal(const UserEffectType type) {
  OutPacket packet(opcode::Server::kUserEffectLocal);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

OutPacket UserEffectLocalQuest(const std::span<const QuestEffectItem> items) {
  OutPacket packet(opcode::Server::kUserEffectLocal);
  packet.Encode1(static_cast<uint8_t>(UserEffectType::kQuest));
  packet.Encode1(static_cast<uint8_t>(items.size()));
  for (const QuestEffectItem& item : items) {
    packet.Encode4(static_cast<uint32_t>(item.item_id));
    packet.Encode4(static_cast<uint32_t>(item.count));
  }
  return packet;
}
OutPacket UserChatMsg(const ChatLogType type, const std::string_view text) {
  OutPacket packet(opcode::Server::kUserChatMsg);
  packet.Encode2(static_cast<uint16_t>(type));
  packet.EncodeStr(text);
  return packet;
}

}  // namespace lonems::net::packets::user
