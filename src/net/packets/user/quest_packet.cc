#include "net/packets/user/quest_packet.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "game/quest/quest_demand.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "util/time.h"

namespace lonems::net::packets::quest {

namespace {

using game::quest::QuestState;
using message::MessageType;

OutPacket QuestRecordMessage(const uint16_t quest_id, const QuestState state) {
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(static_cast<uint8_t>(MessageType::kQuestRecord));
  packet.Encode2(quest_id);
  packet.Encode1(static_cast<uint8_t>(state));
  return packet;
}

// CQuest::StartQuest 0xBEE7C0 tail: u16 x, u16 y, then the last u32
constexpr size_t kTailWithPosition = 8;
// CQuest::StartQuest 0xBEE7C0 tail for a no-position quest: the last u32
constexpr size_t kTailWithoutPosition = 4;

}  // namespace

bool QuestActRequest::Decode(InPacket& packet) {
  quest_id = packet.Decode2();
  npc_template_id = static_cast<int32_t>(packet.Decode4());
  delivery_item_position = static_cast<int32_t>(packet.Decode4());
  if (packet.remaining() == kTailWithPosition) {
    x = static_cast<int16_t>(packet.Decode2());
    y = static_cast<int16_t>(packet.Decode2());
  } else if (packet.remaining() != kTailWithoutPosition) {
    return false;
  }
  last_value = static_cast<int32_t>(packet.Decode4());
  return !packet.failed() && packet.remaining() == 0;
}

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

// The flag set makes 0x14C83C0 list the start act (Act.img/<quest>/0)
OutPacket UserQuestResultActFailedInventory(const uint16_t quest_id,
                                            const bool start_act) {
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(QuestResultType::kActFailedInventory));
  packet.Encode2(quest_id);
  packet.Encode1(start_act ? 1 : 0);
  return packet;
}

OutPacket UserQuestResultActFailed(const QuestResultType type) {
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

OutPacket UserQuestResultStartQuestTimer(
    const std::span<const QuestTimer> timers) {
  const std::span<const QuestTimer> sent = timers.first(
      std::min<size_t>(timers.size(), std::numeric_limits<uint16_t>::max()));
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(QuestResultType::kStartQuestTimer));
  packet.Encode2(static_cast<uint16_t>(sent.size()));
  for (const QuestTimer& timer : sent) {
    packet.Encode2(timer.quest_id);
    packet.Encode4(timer.remaining_ms);
  }
  return packet;
}

OutPacket UserQuestResultEndQuestTimer(const uint16_t quest_id) {
  constexpr uint16_t kOneQuest = 1;
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(QuestResultType::kEndQuestTimer));
  packet.Encode2(kOneQuest);
  packet.Encode2(quest_id);
  return packet;
}

OutPacket UserQuestResultActFailedTimeOver(const uint16_t quest_id) {
  OutPacket packet(opcode::Server::kUserQuestResult);
  packet.Encode1(static_cast<uint8_t>(QuestResultType::kActFailedTimeOver));
  packet.Encode2(quest_id);
  return packet;
}

OutPacket CompleteNpcSpeechSuccess() {
  return OutPacket(opcode::Server::kCompleteNpcSpeechSuccess);
}

OutPacket RewardMobListResult(const std::span<const RewardMobList> lists) {
  OutPacket packet(opcode::Server::kRewardMobListResult);
  const std::span<const RewardMobList> sent =
      lists.first(std::min(lists.size(), kMaxRewardMobLists));
  packet.Encode2(static_cast<uint16_t>(sent.size()));
  for (const RewardMobList& list : sent) {
    const std::span<const int32_t> mob_ids =
        list.mob_ids.first(std::min<size_t>(
            list.mob_ids.size(), std::numeric_limits<uint16_t>::max()));
    packet.Encode2(static_cast<uint16_t>(mob_ids.size()));
    for (const int32_t mob_id : mob_ids) {
      packet.Encode4(static_cast<uint32_t>(mob_id));
    }
  }
  return packet;
}

// KMST MS_QuestRecordExMessage: CWvsContext::OnMessage 0x1706F20 case 12
OutPacket QuestRecordExMessage(const uint16_t quest_id,
                               const std::string_view value) {
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(static_cast<uint8_t>(MessageType::kQuestRecordEx));
  packet.Encode2(quest_id);
  packet.EncodeStr(value);
  return packet;
}

// CharacterData::RemoveQuestComplete 0x6CE530: also when remove_complete is set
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

// CharacterData::SetQuestComplete 0x6CFC60: u64 FILETIME completion time
OutPacket QuestRecordMessageComplete(const uint16_t quest_id,
                                     const int64_t completed_at) {
  OutPacket packet = QuestRecordMessage(quest_id, QuestState::kComplete);
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(completed_at)));
  return packet;
}

}  // namespace lonems::net::packets::quest
