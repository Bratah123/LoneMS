#ifndef LONEMS_GAME_CONSTANTS_BOSS_PRINCESS_NO_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_PRINCESS_NO_CONSTANTS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr int32_t kPrincessNoFirstFloor = 811000100;

enum class PrincessNoTrigram : uint8_t {
  kSeal,
  kPoison,
  kDoom,
};

struct PrincessNoTrigramKind {
  PrincessNoTrigram trigram = PrincessNoTrigram::kSeal;
  std::string_view tag;
  std::string_view effect;
  size_t points = 0;
};

inline constexpr size_t kPrincessNoTrigramKindCount = 3;
inline constexpr size_t kPrincessNoPoisonPointCount = 2;
inline constexpr std::array<PrincessNoTrigramKind, kPrincessNoTrigramKindCount>
    kPrincessNoTrigramKinds{{
        {.trigram = PrincessNoTrigram::kSeal,
         .tag = "sealObj",
         .effect = "sealObj",
         .points = 2},
        {.trigram = PrincessNoTrigram::kPoison,
         .tag = "poisonObj",
         .effect = "poisonObj",
         .points = kPrincessNoPoisonPointCount},
        {.trigram = PrincessNoTrigram::kDoom,
         .tag = "dieObj",
         .effect = "dieObj",
         .points = 1},
    }};

struct PrincessNoTrigramNpc {
  int32_t template_id = 0;
  PrincessNoTrigram trigram = PrincessNoTrigram::kSeal;
  size_t rank_from_left = 0;
};

inline constexpr size_t kPrincessNoTrigramPointCount = 5;
inline constexpr std::array<PrincessNoTrigramNpc, kPrincessNoTrigramPointCount>
    kPrincessNoTrigramNpcs{{
        {.template_id = 9130110,
         .trigram = PrincessNoTrigram::kSeal,
         .rank_from_left = 0},
        {.template_id = 9130111,
         .trigram = PrincessNoTrigram::kPoison,
         .rank_from_left = 0},
        {.template_id = 9130112,
         .trigram = PrincessNoTrigram::kDoom,
         .rank_from_left = 0},
        {.template_id = 9130113,
         .trigram = PrincessNoTrigram::kSeal,
         .rank_from_left = 1},
        {.template_id = 9130114,
         .trigram = PrincessNoTrigram::kPoison,
         .rank_from_left = 1},
    }};

inline constexpr std::array<int32_t, kPrincessNoTrigramPointCount>
    kPrincessNoEelTemplates{9450053, 9450054, 9450055, 9450056, 9450057};

inline constexpr std::array<int32_t, kPrincessNoPoisonPointCount>
    kPrincessNoTrigramOfPowerTemplates{9450060, 9450061};

inline constexpr int32_t kPrincessNoUpperTeleportPoint = 0;
inline constexpr int32_t kPrincessNoFloorTeleportPoint = 1;

inline constexpr int32_t kPrincessNoDefaultSealLevel = 12;
inline constexpr int32_t kPrincessNoDefaultPoisonLevel = 34;
inline constexpr int32_t kPrincessNoDefaultDoomLevel = 35;
inline constexpr int32_t kPrincessNoDefaultAscendHpPercent = 70;
inline constexpr int32_t kPrincessNoDefaultDescendHpPercent = 50;

inline constexpr bool kPrincessNoTrigramIgnoresResist = false;
inline constexpr bool kPrincessNoTrigramBlocksConsumables = false;

inline constexpr int32_t kPrincessNoDazzleLevel = 5;
inline constexpr int32_t kPrincessNoDazzleSeconds = 3;
inline constexpr int32_t kPrincessNoDazzleWalkLeft = 1;
inline constexpr int32_t kPrincessNoDazzleWalkRight = 2;

inline constexpr std::string_view kPrincessNoAppearedText =
    "Princess No has appeared!";

}  // namespace lonems::game::constants

#endif
