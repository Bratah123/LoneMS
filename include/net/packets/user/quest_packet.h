#ifndef LONEMS_NET_PACKETS_USER_QUEST_PACKET_H_
#define LONEMS_NET_PACKETS_USER_QUEST_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::quest {

// KMST QuestRes_*: the CUserLocal::OnQuestResult 0x14C83C0 switch values
enum class QuestResultType : uint8_t {
  kStartQuestTimer = 7,
  kEndQuestTimer = 8,
  kStartTimeKeepQuestTimer = 9,
  kEndTimeKeepQuestTimer = 10,
  kActSuccess = 11,
  kActFailedUnknown = 12,
};

// CUserLocal::OnQuestResult 0x14C83C0 case 11: next quest 0 starts none
[[nodiscard]] OutPacket UserQuestResultActSuccess(uint16_t quest_id,
                                                  int32_t npc_template_id,
                                                  uint16_t next_quest_id,
                                                  bool start_navigation);

// CUserLocal::OnQuestResult 0x14C83C0 case 12: StringPool 3980 notice only
[[nodiscard]] OutPacket UserQuestResultActFailedUnknown();

// CWvsContext::OnQuestRecordMessage 0x16E86B0, QUEST_STATE_NONE
[[nodiscard]] OutPacket QuestRecordMessageNone(uint16_t quest_id,
                                               bool remove_complete);

// CWvsContext::OnQuestRecordMessage 0x16E86B0, QUEST_STATE_PERFORM
[[nodiscard]] OutPacket QuestRecordMessagePerform(uint16_t quest_id,
                                                  std::string_view value);

// CWvsContext::OnQuestRecordMessage 0x16E86B0, QUEST_STATE_COMPLETE
[[nodiscard]] OutPacket QuestRecordMessageComplete(uint16_t quest_id,
                                                   int64_t completed_at);

}  // namespace lonems::net::packets::quest

#endif  // LONEMS_NET_PACKETS_USER_QUEST_PACKET_H_
