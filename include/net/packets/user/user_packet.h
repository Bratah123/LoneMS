#ifndef LONEMS_NET_PACKETS_USER_USER_PACKET_H_
#define LONEMS_NET_PACKETS_USER_USER_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::user {

// CHATLOG_ADD types. From KMST CHAT_TYPE_TIP (7) on, v162.4 is one higher
enum class ChatLogType : uint16_t {
  // CUser::OnChat 0x145FB80 for a user who is not an admin
  kNormal = 0,
  // CUser::OnChat 0x145FB80 swindle warning (KMST CHAT_TYPE_TIP 7)
  kTip = 8,
  // CUser::OnChat 0x145FB80 for an admin (KMST CHAT_TYPE_ADMINCHAT 10)
  kAdminChat = 11,
  // CField::SendChatMsg 0x7AADEF refusal (KMST CHAT_TYPE_SYSTEM 11)
  kSystem = 12,
};

// KMST UserEffect_* values read by CUser::OnEffect 0x14659E0
enum class UserEffectType : uint8_t {
  // Effect/BasicEff.img/LevelUp (StringPool 2891) and its sound, no body
  kLevelUp = 0,
  // CUser::OnEffect 0x14659E0 case 7: gained / lost item lines in the chat log
  kQuest = 7,
  // CUser::OnEffect 0x14659E0 case 13, no body (KMST UserEffect_JobChanged)
  kJobChanged = 13,
};

// What CUser::OnChat 0x145FB80 reads after the character id
struct UserChatMessage {
  uint32_t character_id = 0;
  bool admin = false;
  std::string_view text;
  bool only_balloon = false;
  bool show_world_name = false;
  uint8_t world_id = 0;
};

// CUserPool::OnUserCommonPacket 0x155CF40 -> CUser::OnChat 0x145FB80
[[nodiscard]] OutPacket UserChat(const UserChatMessage& message);

// CUserPool::OnUserRemotePacket -> CUser::OnEffect 0x14659E0
[[nodiscard]] OutPacket UserEffectRemote(uint32_t character_id,
                                         UserEffectType type);

// CUserLocal::OnPacket -> CUser::OnEffect 0x14659E0, no character id
[[nodiscard]] OutPacket UserEffectLocal(UserEffectType type);

// What CUser::OnEffect 0x14659E0 case 7 reads per line
struct QuestEffectItem {
  int32_t item_id = 0;
  int32_t count = 0;
};

// 0x14659E0 case 7 locally: u8 count, then (item id, count) per line
[[nodiscard]] OutPacket UserEffectLocalQuest(
    std::span<const QuestEffectItem> items);

// CUserLocal::OnChatMsg 0x14CCC70: one line in the local chat log
[[nodiscard]] OutPacket UserChatMsg(ChatLogType type, std::string_view text);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_USER_PACKET_H_
