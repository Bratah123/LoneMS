#ifndef LONEMS_NET_PACKETS_USER_QUEST_PACKET_H_
#define LONEMS_NET_PACKETS_USER_QUEST_PACKET_H_

#include <cstddef>
#include <cstdint>
#include <span>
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
  kActFailedInventory = 13,
  kActFailedMeso = 14,
  kActFailedOverflowMeso = 15,
  kActFailedPet = 16,
  kActFailedEquipped = 17,
  kActFailedOnlyItem = 18,
  kActFailedTimeOver = 19,
  kActResetQuestTimer = 20,
};

// A running timeLimit quest and the ms left on it
struct QuestTimer {
  uint16_t quest_id = 0;
  uint32_t remaining_ms = 0;
};

// 0x14C83C0 case 7: u16 n, n x (u16 quest, u32 ms), each to AddQuestTimer
[[nodiscard]] OutPacket UserQuestResultStartQuestTimer(
    std::span<const QuestTimer> timers);

// 0x14C83C0 case 8: u16 n, n x u16 quest, each to RemoveQuestTimer
[[nodiscard]] OutPacket UserQuestResultEndQuestTimer(uint16_t quest_id);

// 0x14C83C0 case 19: u16 quest, removes its timer, chat StringPool 4877
[[nodiscard]] OutPacket UserQuestResultActFailedTimeOver(uint16_t quest_id);

// CWvsContext::OnCompleteNpcSpeechSuccess 0x165D450 reads no body
[[nodiscard]] OutPacket CompleteNpcSpeechSuccess();

// CP 253 modes 1 and 2 after the mode byte (CQuest::StartQuest 0xBEE7C0)
struct QuestActRequest {
  uint16_t quest_id = 0;
  int32_t npc_template_id = 0;
  int32_t delivery_item_position = 0;
  int16_t x = 0;
  int16_t y = 0;
  // Mode 2: the chosen prop -1 reward
  int32_t last_value = 0;

  // False for a short, long or truncated body. Some quests leave out x, y
  [[nodiscard]] bool Decode(InPacket& packet);
};

// CUserLocal::OnQuestResult 0x14C83C0 case 11: next quest 0 starts none
[[nodiscard]] OutPacket UserQuestResultActSuccess(uint16_t quest_id,
                                                  int32_t npc_template_id,
                                                  uint16_t next_quest_id,
                                                  bool start_navigation);

// CUserLocal::OnQuestResult 0x14C83C0 case 12: StringPool 3980 notice only
[[nodiscard]] OutPacket UserQuestResultActFailedUnknown();

// 0x14C83C0 case 13: lists the full tabs of the act's items (StringPool 3982)
[[nodiscard]] OutPacket UserQuestResultActFailedInventory(uint16_t quest_id,
                                                          bool start_act);

// 0x14C83C0 cases 14 to 18 read no body
[[nodiscard]] OutPacket UserQuestResultActFailed(QuestResultType type);

// CUserLocal::OnRewardMobListResult 0x149C7E0 shows StringPool 308 past this
inline constexpr size_t kMaxRewardMobLists = 100;

// One requested item's mobs. The world map marks the fields they live in
struct RewardMobList {
  std::span<const int32_t> mob_ids;
};

// CUserLocal::OnRewardMobListResult 0x149C7E0, no mob shows StringPool 459
[[nodiscard]] OutPacket RewardMobListResult(
    std::span<const RewardMobList> lists);

// CWvsContext::OnQuestRecordExMessage 0x17043D0: replaces the QuestEx value
[[nodiscard]] OutPacket QuestRecordExMessage(uint16_t quest_id,
                                             std::string_view value);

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
