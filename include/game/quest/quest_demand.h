#ifndef LONEMS_GAME_QUEST_QUEST_DEMAND_H_
#define LONEMS_GAME_QUEST_QUEST_DEMAND_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "wz/quest_info.h"

namespace lonems::game::stat {
class TemporaryStats;
}  // namespace lonems::game::stat

namespace lonems::game::quest {

// QuestRecord value: each mob demand's kill count is 3 digits in list order
inline constexpr size_t kMobCountDigits = 3;

// KMST QUEST_STATE_*: where a quest sits in CharacterData
enum class QuestState : uint8_t {
  kNone = 0,
  kPerform = 1,
  kComplete = 2,
};

[[nodiscard]] QuestState GetQuestState(
    const character::CharacterData& character, uint16_t quest_id);

struct QuestDemandContext {
  const character::CharacterData& character;
  int32_t npc_template_id = 0;
  int32_t field_id = 0;
  int64_t now = 0;
  // The SecondaryStat buff / exceptbuff read. Null means no buff is set
  const stat::TemporaryStats* temporary_stats = nullptr;
};

// CQuestMan::CheckStartDemand 0xBFA120. An unchecked key fails it
[[nodiscard]] bool CheckStartDemand(const wz::QuestTemplate& quest,
                                    const QuestDemandContext& context);

// autoStart, normalAutoStart or autoAccept: the client asks, no NPC is near
[[nodiscard]] bool IsAutoStartQuest(const wz::QuestTemplate& quest);
// A quest NPC no field places that the job family carries with it
[[nodiscard]] bool IsJobQuestNpc(int32_t job, int32_t npc_template_id);

// CQuestMan::CheckCompleteDemand 0xC059B0. An unchecked key fails it
[[nodiscard]] bool CheckCompleteDemand(const wz::QuestTemplate& quest,
                                       const QuestDemandContext& context);

// False when the quest is completed and its repeat window is not open yet
[[nodiscard]] bool CanStartAgain(const wz::QuestTemplate& quest,
                                 const character::CharacterData& character,
                                 int64_t now);

// False when the start (or complete) demand has a key no check reads
[[nodiscard]] bool IsDemandSupported(const wz::QuestTemplate& quest,
                                     bool start);
[[nodiscard]] std::span<const std::string_view> SupportedDemandKeys(bool start);

}  // namespace lonems::game::quest

#endif  // LONEMS_GAME_QUEST_QUEST_DEMAND_H_
