#ifndef LONEMS_GAME_SKILL_SKILL_LEVEL_H_
#define LONEMS_GAME_SKILL_SKILL_LEVEL_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/skill/item_skill/item_skill.h"
#include "net/packet.h"

namespace lonems::db {
struct AccountCharacter;
struct LinkedSkill;
}  // namespace lonems::db

namespace lonems::game::character {
class CharacterData;
struct CharacterStat;
struct SkillRecord;
struct AccountSkills;
struct SkillLevelBonus;
}  // namespace lonems::game::character

namespace lonems::game::stat {
struct EquippedItems;
struct EquippedSetItems;
class TemporaryStats;
}  // namespace lonems::game::stat

namespace lonems::wz {
class SkillEntry;
struct GrowthAbility;
}  // namespace lonems::wz

namespace lonems::game::skill {

// get_novice_skill_root 0x8BC8E0 falls back to 1000 * (job / 1000)
inline constexpr int32_t kJobsPerRace = 1000;

// The step of CSkillInfo::GetSkillLevel 0xCDA730 that gave the level
enum class SkillLevelSource : uint8_t {
  kNone,
  kRecord,
  kEquipment,
  kCharacterState,
  kAlways,
  kFixLevel,
  kQuestRecord,
  kEquippedItem,
  // GetSkillLevelBySteal 0xCDA350, a Phantom's stolen skill
  kSteal,
  // A step the server cannot evaluate yet, never trusted for a refusal
  kUnported,
};

[[nodiscard]] std::string_view SkillLevelSourceName(SkillLevelSource source);

struct SkillLevel {
  int32_t level = 0;
  // Set even when the level is 0, as the client sets ppEntry
  const wz::SkillEntry* entry = nullptr;
  SkillLevelSource source = SkillLevelSource::kNone;
};

// CSkillInfo::GetSkillLevel 0xCDA730 with a5..a8 = 0, 0, 0, 1
[[nodiscard]] SkillLevel GetSkillLevel(
    const character::CharacterData& character, int32_t skill_id);
[[nodiscard]] SkillLevel GetSkillLevel(
    const character::CharacterData& character, int32_t skill_id,
    const wz::SkillEntry* entry);

// CheckSkillRoot plus the stolen and making skill cases of 0xCD99E0
[[nodiscard]] bool IsSkillOfJobRoot(int32_t job, int32_t skill_id);

// A request that carries no level of its own
inline constexpr int32_t kNoSentSkillLevel = -1;

// The level a request runs at, checked against GetSkillLevel
struct RequestSkillLevel {
  // The level every server bound uses, 0 refuses the request
  int32_t level = 0;
  // The level the client built the request with, for the damage replay
  int32_t sent = 0;
  // The server's own GetSkillLevel result
  SkillLevel server;
  // The sent level differs from the server's, worth a log line
  bool mismatch = false;
  [[nodiscard]] bool refused() const { return level <= 0; }
};

// Refuses only a skill no client rule gives or an expired record
[[nodiscard]] RequestSkillLevel ResolveRequestSkillLevel(
    const character::CharacterData& character, int32_t skill_id, int32_t sent,
    int64_t now_millis);

// get_equipped_skill_item 0xC70580: a skill a worn ring gives
[[nodiscard]] bool IsRingSkill(int32_t skill_id);
// is_useable_notstealable_skill 0x6E7F80
[[nodiscard]] bool IsUseableNotStealableSkill(int32_t skill_id);
// is_useable_stealedskill 0x6E81D0
[[nodiscard]] bool IsUseableStealedSkill(int32_t skill_id);
// CharacterData::GetStealSkillBySkill 0x6E8230: the Impeccable Memory skill
// holding the skill, 0 for none
[[nodiscard]] int32_t GetStealSkillBySkill(
    const character::CharacterData& character, int32_t skill_id);

// CSkillInfo::GetPureSkillLevel 0xCD6180, the record with no bonus
[[nodiscard]] int32_t GetPureSkillLevel(
    const character::CharacterData& character, int32_t skill_id);

// is_able_passive_skill_pvp_mode_level 0xC73E20
[[nodiscard]] bool IsAblePassiveSkillPvpModeLevel(int32_t pvp_mode_level,
                                                  int32_t skill_id);

// CSkillInfo::GetPassiveSkillLevelUpBonus 0xC77710
[[nodiscard]] int32_t GetPassiveSkillLevelUpBonus(
    const character::CharacterData& character, int32_t skill_id);

// is_equipment_skill 0xC6E2E0: a level from a worn fix-level equip
[[nodiscard]] bool IsEquipmentSkill(int32_t skill_id);
// CSkillInfo::GetEuipmentSkillLevel 0xC77670
[[nodiscard]] int32_t GetEquipmentSkillLevel(
    const character::CharacterData& character, int32_t skill_id);

// CSkillInfo::GetBundleItemMaxPerSlot 0xCE2200: slotMax plus the mastery's y
[[nodiscard]] int32_t GetBundleItemMaxPerSlot(
    const character::CharacterData& character, int32_t item_id);

// is_skill_record_mean_skill_level 0xC72420
[[nodiscard]] bool IsSkillRecordMeanSkillLevel(int32_t skill_id);

// get_original_of_linked_skill 0xC6EC70, 0 for a skill that is no copy
[[nodiscard]] int32_t GetOriginalOfLinkedSkill(int32_t skill_id);
// get_duplicate_of_original_skill 0xC6EE30, 0 for a skill that is no original
[[nodiscard]] int32_t GetDuplicateOfOriginalSkill(int32_t skill_id);
// get_linked_race_effect_skill_for_job 0xC6F010, -1 for none
[[nodiscard]] int32_t GetLinkedRaceEffectSkillForJob(int32_t job,
                                                     int32_t sub_job);
// get_linked_skill_levelup 0xC6F210
[[nodiscard]] int32_t GetLinkedSkillLevelup(int32_t job, int32_t sub_job,
                                            int32_t level);
// The link original the job owns but the character has no record of, else 0
[[nodiscard]] int32_t GetMissingOriginalLinkedSkill(
    const character::CharacterData& character);
// CUILinkSkill::SetVisibleLinkSkill 0x1219410 needs its start demand to link
inline constexpr uint16_t kChangeLinkTargetQuestId = 7783;
inline constexpr uint8_t kLinkSkillTeachingLevel = 70;
[[nodiscard]] uint16_t GetLinkSkillTeachingQuest(int32_t original);
[[nodiscard]] int32_t GetSkillRecordValue(
    const character::CharacterData& character,
    const character::SkillRecord& record);

// CWvsContext::SendSetSonOfLinkedSkillRequest 0x16E9AD0 (CP 227)
struct SetSonOfLinkedSkillRequest {
  int32_t original_skill_id = 0;
  uint32_t target_character_id = 0;

  void Decode(net::InPacket& packet);
};

// CWvsContext::OnSetSonOfLinkedSkillResult 0x16E9F20 modes, KessokuMS names
enum class SetSonOfLinkedSkillResult : uint32_t {
  kSuccess = 0,
  kFailParentAlreadyExist = 1,
  kFailUnknown = 2,
  kFailMaxCount = 3,
  kFailDbRequestFail = 4,
};

// is_job_valid_for_duplicated_skill 0x16CCA70: the job may take the copy
[[nodiscard]] bool IsLinkTargetAllowed(int32_t target_job,
                                       int32_t target_sub_job,
                                       int32_t copy_skill_id);

// The copies, mLinkedSkillLevelUp and the blessings the account gives
[[nodiscard]] character::AccountSkills MakeAccountSkills(
    const character::CharacterStat& stat,
    std::span<const character::SkillRecord> own_records,
    std::span<const db::AccountCharacter> account_characters,
    std::span<const db::LinkedSkill> links);

// Epic item skill levels one real equip pass keeps, one item gives 3
inline constexpr size_t kMaxEpicItemSkills = 16;

struct EpicItemSkill {
  int32_t skill_id = 0;
  int32_t level = 0;
};

// Growth abilities one real equip pass keeps, one per growth item
inline constexpr size_t kMaxGrowthAbilities = 32;

// The gear ValidateSkillBonus 0x14CF8F0 and ValidateEquipmentSkill read
struct RealEquipSkillBonus {
  // incAllskill of the real parts' lines, souls and nebulites
  int32_t all_skill = 0;
  // The skill of the real weapon's soul option, else 0
  int32_t soul_skill = 0;
  std::array<EpicItemSkill, kMaxEpicItemSkills> epic_skills{};
  size_t epic_skill_count = 0;
  // GetLevelAbilityInfo 0x98C440 of each growth item
  std::array<const wz::GrowthAbility*, kMaxGrowthAbilities> growth_abilities{};
  size_t growth_ability_count = 0;
  // GetFixLevelAbilityInfo 0x986C60 of each fix level growth item
  std::array<const wz::GrowthAbility*, kMaxGrowthAbilities>
      fix_level_abilities{};
  size_t fix_level_ability_count = 0;
  // The highest level a released Decent line gives, by DecentSkill
  std::array<int32_t, kDecentSkillCount> decent_levels{};

  [[nodiscard]] std::span<const EpicItemSkill> epic_skills_view() const {
    return std::span(epic_skills).first(epic_skill_count);
  }
  [[nodiscard]] std::span<const wz::GrowthAbility* const>
  growth_abilities_view() const {
    return std::span(growth_abilities).first(growth_ability_count);
  }
  [[nodiscard]] std::span<const wz::GrowthAbility* const>
  fix_level_abilities_view() const {
    return std::span(fix_level_abilities).first(fix_level_ability_count);
  }
};

[[nodiscard]] RealEquipSkillBonus GetRealEquipSkillBonus(
    const stat::EquippedItems& real_equip);

void ValidateEquipmentSkill(const RealEquipSkillBonus& real_equip,
                            character::SkillLevelBonus& bonus);

// ValidateSkillBonus 0x14CF8F0 and ValidateEquipmentSkill on the gear and sets
void BuildSkillLevelBonus(const character::CharacterData& character,
                          const RealEquipSkillBonus& real_equip,
                          const stat::EquippedSetItems& sets,
                          const stat::TemporaryStats& temporary,
                          character::SkillLevelBonus& out);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_SKILL_LEVEL_H_
