#ifndef LONEMS_GAME_CONSTANTS_JOB_ZERO_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_ZERO_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// Every Zero starts here at its first level, the story is skipped
inline constexpr uint32_t kZeroStartFieldId = 100000000;
// The level the Zero story begins at, with the stats below
inline constexpr uint8_t kZeroStoryStartLevel = 100;
// get_sp_level_in_zero 0xF967D0 gives level 100 no book, so SP starts at 101
inline constexpr uint8_t kZeroStartLevel = 101;
inline constexpr int16_t kZeroStartStr = 518;
inline constexpr int16_t kZeroStartOtherStat = 4;
inline constexpr int32_t kZeroStartHp = 5000;
inline constexpr int32_t kZeroStartMp = 100;
// Character.wz Lazuli / Lapis Type 1 (reqLevel 100) for -11 and -10
inline constexpr int32_t kZeroStartAlphaWeapon = 1572001;
inline constexpr int32_t kZeroStartBetaWeapon = 1562001;
// The tutorial pair MakeCharInfo/10112 lists
inline constexpr int32_t kZeroTutorialAlphaWeapon = 1572000;
inline constexpr int32_t kZeroTutorialBetaWeapon = 1562000;
// The 10000 skills a Zero holds at their max level from creation
inline constexpr auto kZeroCreationSkills = std::to_array<int32_t>(
    {100000282, 100001270, 100001262, 100001263, 100001264, 100001265,
     100001266, 100001269, 100001268});
// Resolution Time and Rhinne's Blessing's level, maxed by the skipped story
inline constexpr auto kZeroTeardropSkills =
    std::to_array<int32_t>({100000279, 100000280});
struct ZeroStorySkill {
  int32_t skill_id = 0;
  int32_t level = 0;
};
// The skipped story's skills: each mastery at 8, then the level 100 quests'
inline constexpr auto kZeroStorySkills = std::to_array<ZeroStorySkill>({
    {.skill_id = 101000203, .level = 8},
    {.skill_id = 101000103, .level = 8},
    {.skill_id = 101000200, .level = 1},
    {.skill_id = 101000201, .level = 1},
    {.skill_id = 101000100, .level = 2},
});
// The four Zero skill books whose master levels creation sets
inline constexpr std::array<int32_t, 4> kZeroSkillBookRoots = {10100, 10110,
                                                               10111, 10112};
// Skill.wz info/lock 1: a Zero beginner skill taught once its req level is met
inline constexpr std::string_view kZeroLockedSkillKey = "lock";
inline constexpr std::string_view kZeroBeginnerSkillImage = "10000.img";

// One inclusive range of Quest.wz ids
struct QuestIdRange {
  uint16_t first = 0;
  uint16_t last = 0;
};
// Quest.wz area 68 story, weapon and tag quests, completed at creation
inline constexpr auto kZeroStoryQuests = std::to_array<QuestIdRange>({
    {.first = 40000, .last = 40004}, {.first = 40050, .last = 40063},
    {.first = 40100, .last = 40112}, {.first = 40200, .last = 40210},
    {.first = 40300, .last = 40310}, {.first = 40400, .last = 40409},
    {.first = 40500, .last = 40506}, {.first = 40600, .last = 40607},
    {.first = 40700, .last = 40705}, {.first = 40800, .last = 40801},
    {.first = 40900, .last = 40905}, {.first = 40910, .last = 40914},
    {.first = 40920, .last = 40924}, {.first = 40930, .last = 40934},
    {.first = 40940, .last = 40944}, {.first = 40950, .last = 40954},
    {.first = 40960, .last = 40964}, {.first = 40970, .last = 40974},
    {.first = 40980, .last = 40980}, {.first = 41900, .last = 41900},
    {.first = 41908, .last = 41909}, {.first = 41925, .last = 41926},
});
// Etc/mirrorDungeonEnter.img hidden maps: questEX infoNumber, value, keys
inline constexpr uint16_t kZeroHiddenMapQuestEx = 41832;
inline constexpr std::string_view kZeroHiddenMapOpen = "enter";
inline constexpr auto kZeroHiddenMapKeys = std::to_array<std::string_view>(
    {"afrien", "cave", "desert", "three", "west", "light", "bell", "rock"});

// A CP 309 this much before the Dual Combat cooltime ends still counts
inline constexpr std::chrono::milliseconds kZeroTagCooltimeSlack{200};
// IsTagPossible 0x1530A40 prices the skill after a CP 309 at no TF
inline constexpr std::chrono::milliseconds kZeroTagFreeSkillWindow{500};
// The old form's assist after a tag lasts until Dual Combat's 3 s cooltime
inline constexpr std::chrono::milliseconds kZeroTagAssistWindow{3000};
// UpdateZeroFPRegen 0x150A6A0: Util::IsOverTime(last, 120)
inline constexpr std::chrono::milliseconds kZeroTimeForceTick{120};
// UpdateZeroFPRegen 0x150A8B2: acc += 1200 * (100 + x) / 100
inline constexpr int32_t kZeroTimeForceBase = 1200;
// UpdateZeroFPRegen 0x150A8C3: gain = acc / 1000, acc %= 1000
inline constexpr int32_t kZeroTimeForceUnit = 1000;
// UpdateZeroFPRegen 0x150A99E: the standby form gains twice the main's TF
inline constexpr int32_t kZeroSubTimeForceMultiplier = 2;
// The standby form regains this share of its max HP each interval
inline constexpr std::chrono::milliseconds kZeroSubHpRegenInterval{5000};
inline constexpr int32_t kZeroSubHpRegenPercent = 10;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_ZERO_CONSTANTS_H_
