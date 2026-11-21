#ifndef LONEMS_GAME_CONSTANTS_SKILL_SUMMONED_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SKILL_SUMMONED_CONSTANTS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// Summons one character may have out at once, every skill together
inline constexpr size_t kMaxSummonedPerUser = 16;

// How far from an HP decoy the mob a CP 504 names may stand to be reflected
inline constexpr int32_t kDecoyHitMobRangeX = 600;
inline constexpr int32_t kDecoyHitMobRangeY = 400;

// How far from its owner a CP 229 may place a new summon. DoActiveSkill_Summon
// moves some summons up to 350 px ahead and clamps to the field
inline constexpr int32_t kSummonedCreateRangeX = 600;
inline constexpr int32_t kSummonedCreateRangeY = 300;

// The server position trails a moving summon by its unsent path
inline constexpr int32_t kSummonedPositionSlackX = 300;
inline constexpr int32_t kSummonedPositionSlackY = 200;

// How far from its owner a moving summon may attack off its server position
inline constexpr int32_t kMovingSummonedOwnerRangeX = 1000;
inline constexpr int32_t kMovingSummonedOwnerRangeY = 600;

// A summon attack packet arrives at most this often
inline constexpr std::chrono::milliseconds kMinSummonedAttackInterval{150};

// How long an expired self-destruct summon waits for its die attack
inline constexpr std::chrono::milliseconds kSelfDestructAttackWindow{1500};
// CSummonedBase::AIType2Action 0xD43720 maps nAIType 1, the die attack
inline constexpr uint8_t kDieAttackAction = 17;

// A timed summon skill (a heal, a buff) may come this much before its interval
inline constexpr std::chrono::milliseconds kSummonedSkillIntervalSlack{1000};

// The longest CP 505 tail after the action, a party mask and a few mob ids
inline constexpr size_t kMaxSummonedSkillTailBytes = 64;

// The skills a clone summon keeps to repeat, the client's list has no cap
inline constexpr size_t kMaxCloneSkillHistory = 16;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SKILL_SUMMONED_CONSTANTS_H_
