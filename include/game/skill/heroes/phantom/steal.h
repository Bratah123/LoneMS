#ifndef LONEMS_GAME_SKILL_HEROES_PHANTOM_STEAL_H_
#define LONEMS_GAME_SKILL_HEROES_PHANTOM_STEAL_H_

#include <cstdint>
#include <expected>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::skill {

// OnResultStealSkillList 0x16DF350 result, OffPhantomStealMode's notice
enum class StealSkillListResult : uint32_t {
  kNoTarget = 0,
  kNotStealable = 1,
  kNoSkill = 2,
  kSuccess = 4,
};

// CWvsContext::OnChangeStealMemoryResult 0x16DEA40 type
enum class ChangeStealMemoryType : uint8_t {
  kSet = 0,
  kNoTarget = 1,
  kFailed = 2,
  kRemove = 3,
  kClearJobLevel = 4,
  kClearAll = 5,
};

[[nodiscard]] bool IsPhantomLineJob(int32_t job);
// is_phantom_steal_skill 0x6A07D0: Impeccable Memory I-IV
[[nodiscard]] bool IsPhantomStealSkill(int32_t skill_id);
[[nodiscard]] std::expected<bool, std::string_view> PreparePurchasedStealSkill(
    user::User& user, int32_t skill_id, bool apply);
// get_steal_memory_slot_count 0x6ACAF0, 0 outside job levels 1-4
[[nodiscard]] int32_t GetStealMemorySlotCount(int32_t job_level);
// get_skill_class_for_steal 0x880CC0: the job level, -1 for none
[[nodiscard]] int32_t GetStealSkillJobLevel(int32_t skill_id);
// CharacterData::IsSetStealMemory 0x1530420: in rows 1 to the memory's tier
[[nodiscard]] bool IsSetStealMemory(const character::CharacterData& character,
                                    int32_t memory_skill_id,
                                    int32_t stolen_skill_id);
// CharacterData::IsAbleSameTimeStealSlotSet 0x1531270
[[nodiscard]] bool IsAbleSameTimeStealSlotSet(
    const character::CharacterData& character, int32_t stolen_skill_id);
// CharacterData::GetEmptyPosStealMemory 0x15303C0, -1 for none
[[nodiscard]] int32_t GetEmptyPosStealMemory(
    const character::CharacterData& character, int32_t job_level);
// CharacterData::GetSkillPosStealMemory 0x1531200, -1 for none
[[nodiscard]] int32_t GetSkillPosStealMemory(
    const character::CharacterData& character, int32_t job_level,
    int32_t skill_id);

// CP 397, answered with LP 53 on every path
void OnRequestStealSkillList(user::User& user, uint32_t target_id);
// CP 396, answered with LP 50 on every path
void OnRequestStealSkillMemory(user::User& user, int32_t skill_id,
                               uint32_t target_id, bool remove);
// CP 395, answered with LP 218 on every path
void OnRequestSetStealSkillSlot(user::User& user, int32_t memory_skill_id,
                                int32_t stolen_skill_id);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_HEROES_PHANTOM_STEAL_H_
