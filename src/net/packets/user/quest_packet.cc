#include "net/packets/user/quest_packet.h"

#include <cstdint>
#include <string_view>

#include "game/quest/quest_demand.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::quest {

namespace {

using game::quest::QuestState;

// KMST MS_QuestRecordMessage: CWvsContext::OnMessage 0x1706F20 case 1
constexpr uint8_t kQuestRecordMessage = 1;

OutPacket QuestRecordMessage(const uint16_t quest_id, const QuestState state) {
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(kQuestRecordMessage);
  packet.Encode2(quest_id);
  packet.Encode1(static_cast<uint8_t>(state));
  return packet;
}

}  // namespace

OutPacket UserQuestResultActSuccess(const uint16_t quest_id,
                                    const int32_t npc_template_id,
                                    const uint16_t next_quest_id,
                                    const bool start_navigation) {
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(QuestResultType::kActSuccess));
  packet.Encode2(quest_id);
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  packet.Encode2(next_quest_id);
  packet.Encode1(start_navigation ? 1 : 0);
  return packet;
}

OutPacket UserQuestResultActFailedUnknown() {
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(QuestResultType::kActFailedUnknown));
  return packet;
}

// sub_6CE530 also drops the completion when remove_complete is set
OutPacket QuestRecordMessageNone(const uint16_t quest_id,
                                 const bool remove_complete) {
  OutPacket packet = QuestRecordMessage(quest_id, QuestState::kNone);
  packet.Encode1(remove_complete ? 1 : 0);
  return packet;
}

OutPacket QuestRecordMessagePerform(const uint16_t quest_id,
                                    const std::string_view value) {
  OutPacket packet = QuestRecordMessage(quest_id, QuestState::kPerform);
  packet.EncodeStr(value);
  return packet;
}

// sub_6CFC60 stores the 8-byte FILETIME as the completion time
OutPacket QuestRecordMessageComplete(const uint16_t quest_id,
                                     const int64_t completed_at) {
  OutPacket packet = QuestRecordMessage(quest_id, QuestState::kComplete);
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(completed_at)));
  return packet;
}

}  // namespace lonems::net::packets::quest
