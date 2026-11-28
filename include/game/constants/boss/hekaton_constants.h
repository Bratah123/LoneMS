#ifndef LONEMS_GAME_CONSTANTS_BOSS_HEKATON_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_HEKATON_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

// The only v162.4 field holding every part and the exit NPC
inline constexpr int32_t kHekatonField = 924045006;

inline constexpr int32_t kHekatonHead = 8940000;
inline constexpr int32_t kHekatonCore = 8940001;
inline constexpr int32_t kHekatonAbdomen = 8940002;
inline constexpr int32_t kHekatonLeftFist = 8940003;
inline constexpr int32_t kHekatonRightFist = 8940004;
inline constexpr int32_t kHekatonLeftArm = 8940005;
inline constexpr int32_t kHekatonRightArm = 8940006;
inline constexpr int32_t kHekatonLeftShoulder = 8940007;
inline constexpr int32_t kHekatonRightShoulder = 8940008;
inline constexpr std::array kHekatonParts{
    kHekatonHead,     kHekatonCore,         kHekatonAbdomen,
    kHekatonLeftFist, kHekatonRightFist,    kHekatonLeftArm,
    kHekatonRightArm, kHekatonLeftShoulder, kHekatonRightShoulder};
inline constexpr size_t kHekatonOuterParts = kHekatonParts.size() - 1;

// CUIQuestLightBulb::GetHekaton 0x1199CF0 reads QuestEx 32548 key success
inline constexpr uint16_t kHekatonRewardQuestEx = 32548;
inline constexpr std::string_view kHekatonRewardSuccessKey = "success";
// Quest.wz 32544 start check reads QuestEx 32548 key r == 0
inline constexpr std::string_view kHekatonRewardStartKey = "r";
inline constexpr uint16_t kHekatonRewardAlarmQuest = 32544;
// r = 0 lets quest 32544 start, the claim writes 1
inline constexpr std::string_view kHekatonRewardUnclaimed = "0";

// 924045006 has four, one at each wall's foot and top
inline constexpr size_t kMaxHekatonStartPoints = 8;

// UI_Open 0x16AFBC0 byte table -> CUIUniverseRanking
inline constexpr uint16_t kUniverseRankingUi = 174;
// CUIUniverseRanking::InitUniverseRanking 0x13B9EF0 allocates 30 rows
inline constexpr size_t kMaxRankingRows = 30;
inline constexpr size_t kMaxHekatonRoster = kMaxRankingRows;

// UpdateHekatonSkill 0x7FF2F0 asks for 924044000 + character id % 9
inline constexpr int32_t kThrowOutFieldBase = 924044000;
inline constexpr uint32_t kThrowOutFieldCount = 9;

// OnDoHekatonSkill 0x7FDEE0 has no clamp on its point count
inline constexpr size_t kMaxFieldSkillPoints = 25;

// CB2FootHoldCreate bodies one LP 417 may carry
inline constexpr size_t kMaxDebrisBodies = 8;
// The 2432009 stack an unclaimed reward may reach across wins
inline constexpr int64_t kMaxHekatonUnclaimedTokens = 100;

inline constexpr std::chrono::seconds kPartReviveDelay{180};
inline constexpr std::chrono::seconds kCoreOpenTime{60};
inline constexpr std::chrono::milliseconds kFieldSkillReadyLead{1000};
inline constexpr std::chrono::seconds kRankingInterval{5};
inline constexpr std::chrono::seconds kBossGaugeInterval{1};
inline constexpr std::chrono::seconds kHekatonExitTime{120};
inline constexpr std::chrono::milliseconds kThrowOutSlack{3000};
inline constexpr std::chrono::milliseconds kFieldSkillHitSlack{3000};
inline constexpr std::chrono::seconds kFieldSkillScheduleTick{1};
inline constexpr size_t kDebrisPerDestroyedPart = 4;
static_assert(kDebrisPerDestroyedPart <= kMaxDebrisBodies);
inline constexpr int16_t kDebrisLifeSeconds = 10;

// Debris falls from this far above the destroyed part
inline constexpr int16_t kDebrisDropHeight = 600;
inline constexpr int16_t kDebrisSpread = 100;
// b2FixtureDef values times 10: density 1, friction 0.3, no bounce
inline constexpr uint16_t kDebrisDensity = 10;
inline constexpr uint16_t kDebrisFriction = 3;
inline constexpr uint16_t kDebrisRestitution = 0;
inline constexpr uint16_t kDebrisVelocityY = 0;

// FieldSkill.img ids the server casts. 1000, 1009 and 1010 cannot hit in v162
inline constexpr int32_t kFieldSkillLockOn = 1001;
inline constexpr int32_t kFieldSkillPillars = 1002;
inline constexpr int32_t kFieldSkillDebris = 1003;
inline constexpr int32_t kFieldSkillSlam = 1004;
inline constexpr int32_t kFieldSkillDoubleSlam = 1005;
inline constexpr int32_t kFieldSkillSweep = 1006;
inline constexpr int32_t kFieldSkillPull = 1007;
inline constexpr int32_t kFieldSkillReverse = 1008;
inline constexpr int32_t kFieldSkillLift = 1011;
inline constexpr int32_t kFieldSkillThrowOut = 1012;

// LP 408 mode 1 attack indexes of the fists: attack1 to attack3
inline constexpr uint8_t kFistSlamAttack = 0;
inline constexpr uint8_t kFistDoubleSlamAttack = 1;
inline constexpr uint8_t kFistSweepAttack = 2;
// The head's attack1, the only attack it has
inline constexpr uint8_t kHeadPullAttack = 0;
// The core's skill1 (MobSkill 207 level 1, an empty level) for 1008
inline constexpr int32_t kReverseMobSkill = 207;
inline constexpr uint8_t kReverseMobSkillLevel = 1;
// The abdomen's skill1 (MobSkill 201 level 83) for the 1012 animation
inline constexpr int32_t kThrowOutMobSkill = 201;
inline constexpr uint8_t kThrowOutMobSkillLevel = 83;

// A row of the server's cast order. The client orders no skill
struct HekatonSkillRow {
  int32_t skill = 0;
  int32_t caster = 0;
  std::chrono::seconds cooldown{};
};

// The first cast of a row comes after half its cooldown
inline constexpr std::array kHekatonSkillRows{
    HekatonSkillRow{.skill = kFieldSkillSlam,
                    .caster = kHekatonLeftFist,
                    .cooldown = std::chrono::seconds{12}},
    HekatonSkillRow{.skill = kFieldSkillSlam,
                    .caster = kHekatonRightFist,
                    .cooldown = std::chrono::seconds{12}},
    HekatonSkillRow{.skill = kFieldSkillDoubleSlam,
                    .caster = kHekatonLeftFist,
                    .cooldown = std::chrono::seconds{35}},
    HekatonSkillRow{.skill = kFieldSkillSweep,
                    .caster = kHekatonRightFist,
                    .cooldown = std::chrono::seconds{20}},
    HekatonSkillRow{.skill = kFieldSkillLockOn,
                    .caster = kHekatonLeftArm,
                    .cooldown = std::chrono::seconds{25}},
    HekatonSkillRow{.skill = kFieldSkillLockOn,
                    .caster = kHekatonRightArm,
                    .cooldown = std::chrono::seconds{25}},
    HekatonSkillRow{.skill = kFieldSkillPillars,
                    .caster = kHekatonLeftShoulder,
                    .cooldown = std::chrono::seconds{30}},
    HekatonSkillRow{.skill = kFieldSkillPillars,
                    .caster = kHekatonRightShoulder,
                    .cooldown = std::chrono::seconds{30}},
    HekatonSkillRow{.skill = kFieldSkillPull,
                    .caster = kHekatonHead,
                    .cooldown = std::chrono::seconds{20}},
    HekatonSkillRow{.skill = kFieldSkillReverse,
                    .caster = kHekatonCore,
                    .cooldown = std::chrono::seconds{60}},
    HekatonSkillRow{.skill = kFieldSkillLift,
                    .caster = kHekatonCore,
                    .cooldown = std::chrono::seconds{45}},
    HekatonSkillRow{.skill = kFieldSkillThrowOut,
                    .caster = kHekatonAbdomen,
                    .cooldown = std::chrono::seconds{50}},
};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_BOSS_HEKATON_CONSTANTS_H_
