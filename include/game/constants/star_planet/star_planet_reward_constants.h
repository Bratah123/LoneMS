#ifndef LONEMS_GAME_CONSTANTS_STAR_PLANET_STAR_PLANET_REWARD_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_STAR_PLANET_STAR_PLANET_REWARD_CONSTANTS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/constants/star_planet/star_planet_constants.h"

namespace lonems::game::constants {

// Npc.wz adDisplay type 3: CNpc::Init 0xB64F60 builds CStarPlanetDisplay
inline constexpr int32_t kStarPlanetScreenNpc = 1540000;
inline constexpr int32_t kStarPlanetHopHopNpc = 1540101;

// Quest.wz 43756-43764: one grade quest per grade 3 to 11, NPC 1540211
inline constexpr uint16_t kStarPlanetGradeQuestFirst = 43756;
inline constexpr int32_t kStarPlanetGradeQuestFirstGrade = 3;
inline constexpr int32_t kStarPlanetGradeQuestLastGrade = 11;
// Quest.wz 43769: the Shining Star reward quest, QuestEx enable=1
inline constexpr uint16_t kStarPlanetShiningStarRewardQuest = 43769;
// Quest.wz 43756-43769 end check: QuestEx enable of the quest itself
inline constexpr std::string_view kStarPlanetRewardEnableKey = "enable";
// Quest.wz 43727 check / check1 / shining: the Shining Star claim record
inline constexpr uint16_t kStarPlanetShiningStarClaimQuestEx = 43727;
inline constexpr std::string_view kStarPlanetShiningStarClaimKey = "shining";
// Quest.wz 43771 enable: the EXP coupon of the day was taken
inline constexpr uint16_t kStarPlanetExpCouponQuestEx = 43771;

// Quest.wz 43715 end check: QuestEx 43720 SPoint, NPC 1540100
inline constexpr uint16_t kStarPlanetUnpaidStarPointQuest = 43715;
inline constexpr uint16_t kStarPlanetUnpaidStarPointQuestEx = 43720;
inline constexpr std::string_view kStarPlanetUnpaidStarPointKey = "SPoint";

// Quest.wz 43110 / 43210 / 43410 infoNumber 43110: games played today
inline constexpr uint16_t kStarPlanetPlayCountQuestEx = 43110;
// Quest.wz 43310 / 43510 infoNumber 43310: first places today
inline constexpr uint16_t kStarPlanetWinCountQuestEx = 43310;
// Quest.wz daily goal infoex exVariable
inline constexpr std::string_view kStarPlanetCountKey = "ToCount";
inline constexpr std::string_view kStarPlanetWinKey = "ToWin";
// Quest.wz 43736 ToCount: drinks bought at Fluff's cafe today
inline constexpr uint16_t kStarPlanetCafeCountQuestEx = 43736;
// Quest.wz 43635 ToCount: Fortune Teller visits today
inline constexpr uint16_t kStarPlanetFortuneQuestEx = 43635;

struct StarPlanetGameCounter {
  StarPlanetMiniGame game = StarPlanetMiniGame::kOneCard;
  uint16_t quest_id = 0;
};

// Quest.wz 43730-43734 and 43735: the per game ToCount / ToWin counters
inline constexpr std::array<StarPlanetGameCounter, 6> kStarPlanetGameCounters =
    {{{.game = StarPlanetMiniGame::kOneCard, .quest_id = 43730},
      {.game = StarPlanetMiniGame::kMayhemTyping, .quest_id = 43731},
      {.game = StarPlanetMiniGame::kYut, .quest_id = 43732},
      {.game = StarPlanetMiniGame::kMonsteropoly, .quest_id = 43733},
      {.game = StarPlanetMiniGame::kSpeedRps, .quest_id = 43734},
      {.game = StarPlanetMiniGame::kAttackTyping, .quest_id = 43735}}};
// Quest.wz 43736-43738: cafe, 1-on-100 RPS and bingo, reset with the day
inline constexpr std::array<uint16_t, 3> kStarPlanetEventCounters = {
    43736, 43737, 43738};

// CUserLocal::SetUserQRBuff 0x14C29F0 reads QuestEx 43790-43799
inline constexpr uint16_t kQrBuffQuestExFirst = 43790;
inline constexpr uint16_t kQrBuffQuestExCount = 10;
// CUserLocal::SetUserQRBuff 0x14C29F0: start date, item id, minutes
inline constexpr std::string_view kQrBuffDateKey = "date";
inline constexpr std::string_view kQrBuffIdKey = "id";
inline constexpr std::string_view kQrBuffMinutesKey = "dt";

// Item.wz 2023390-2023394 spec time 1800000: the Fortune Teller buffs
inline constexpr int32_t kFortuneBuffMinutes = 30;
inline constexpr int32_t kFortunePopularBuff = 2023390;
inline constexpr int32_t kFortuneAncestorBuff = 2023391;
inline constexpr int32_t kFortunePigDreamerBuff = 2023393;
inline constexpr int32_t kFortuneTrialBuff = 2023394;
inline constexpr std::array<int32_t, 4> kFortuneBuffs = {
    kFortunePopularBuff, kFortuneAncestorBuff, kFortunePigDreamerBuff,
    kFortuneTrialBuff};

// Item.wz 2450096-2450099: 2x EXP for 15 / 30 / 45 / 60 minutes
inline constexpr int32_t kStarPlanetExpCouponSteps = 4;
inline constexpr int32_t kStarPlanetExpCouponDays = 1;

// UI/StarCityUI.img/GradeInfo/<grade>/benefit icons of the action skills
struct StarPlanetBenefitSkill {
  int32_t icon = 0;
  int32_t grade = 0;
  int32_t skill_id = 0;
  // Action: Shining Star has a female skill too
  int32_t female_skill_id = 0;
};

inline constexpr std::array<StarPlanetBenefitSkill, 5>
    kStarPlanetBenefitSkills = {{
        {.icon = 3800742, .grade = 3, .skill_id = 80001573},
        {.icon = 3800743, .grade = 9, .skill_id = 80001574},
        {.icon = 3800744, .grade = 10, .skill_id = 80001575},
        {.icon = 3800745, .grade = 11, .skill_id = 80001576},
        {.icon = 3800746,
         .grade = kStarPlanetShiningStarGrade,
         .skill_id = 80001577,
         .female_skill_id = 80001578},
    }};

// Skill.wz 8000 riding skills of the Star Planet mount coupons
struct StarPlanetMountCoupon {
  int32_t item_id = 0;
  int32_t grade = 0;
  int32_t skill_id = 0;
};

inline constexpr std::array<StarPlanetMountCoupon, 10> kStarPlanetMountCoupons =
    {{
        {.item_id = 2432997, .grade = 3, .skill_id = 80001564},
        {.item_id = 2432998, .grade = 4, .skill_id = 80001565},
        {.item_id = 2432999, .grade = 5, .skill_id = 80001566},
        {.item_id = 2433000, .grade = 6, .skill_id = 80001567},
        {.item_id = 2433001, .grade = 7, .skill_id = 80001568},
        {.item_id = 2433002, .grade = 8, .skill_id = 80001569},
        {.item_id = 2432994, .grade = 9, .skill_id = 80001561},
        {.item_id = 2432995, .grade = 10, .skill_id = 80001562},
        {.item_id = 2432996, .grade = 11, .skill_id = 80001563},
        {.item_id = 2433003,
         .grade = kStarPlanetShiningStarGrade,
         .skill_id = 80001570},
    }};

// UI/UIMiniGame.img/custom/element/info: the game an option icon unlocks
struct StarPlanetOptionIcon {
  int32_t icon = 0;
  StarPlanetMiniGame game = StarPlanetMiniGame::kOneCard;
};

inline constexpr std::array<StarPlanetOptionIcon, 6> kStarPlanetOptionIcons = {{
    {.icon = 3800747, .game = StarPlanetMiniGame::kOneCard},
    {.icon = 3800748, .game = StarPlanetMiniGame::kYut},
    {.icon = 3800749, .game = StarPlanetMiniGame::kMonsteropoly},
    {.icon = 3800750, .game = StarPlanetMiniGame::kAttackTyping},
    {.icon = 3800751, .game = StarPlanetMiniGame::kMayhemTyping},
    {.icon = 3800805, .game = StarPlanetMiniGame::kStarStep},
}};

// String.wz Pet.img 5000408 Jr. Sierra and 5000409 Jr. Ryan, for 7 days
inline constexpr std::array<int32_t, 2> kShiningStarPets = {5000408, 5000409};
inline constexpr int32_t kShiningStarPetDays = 7;

// CShinningStarMsg message limit the Hop Hop dialog enforces
inline constexpr size_t kScreenMessageMaxLength = 65;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_STAR_PLANET_STAR_PLANET_REWARD_CONSTANTS_H_
