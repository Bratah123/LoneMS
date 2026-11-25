#ifndef LONEMS_GAME_STAR_PLANET_STAR_PLANET_REWARDS_H_
#define LONEMS_GAME_STAR_PLANET_STAR_PLANET_REWARDS_H_

#include <cstdint>
#include <optional>

#include "game/constants/star_planet/star_planet_reward_constants.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"

namespace lonems::game::star_planet {

// What a reward request ended with, for the script to word
enum class StarPlanetClaimResult : uint8_t {
  kDone = 0,
  kClosed = 1,
  kNotEligible = 2,
  kAlreadyClaimed = 3,
  kInventoryFull = 4,
  kNotEnough = 5,
  kNotFound = 6,
  kTooSoon = 7,
  kQueueFull = 8,
  kInvalid = 9,
};

// The Fortune Teller's draw: one buff, or all four when item_id is 0
struct StarPlanetFortune {
  int32_t item_id = 0;
  bool autograph = false;
};

// The rule values the rewards read. The design's values until a library
[[nodiscard]] const StarPlanetData& StarPlanetRules();

[[nodiscard]] const constants::StarPlanetMountCoupon* FindMountCoupon(
    int32_t item_id);
[[nodiscard]] const constants::StarPlanetBenefitSkill* FindBenefitSkill(
    int32_t icon);
// The grade a Star Planet action or mount skill needs, nullopt for others
[[nodiscard]] std::optional<int32_t> BenefitSkillGrade(int32_t skill_id);
// Grade quest 43756 + (grade - 3), nullopt outside grades 3 to 11
[[nodiscard]] std::optional<uint16_t> GradeQuestOf(int32_t grade);
// The options a game owns at a grade: option 0, then one per WZ icon
[[nodiscard]] int32_t OwnedOptionMask(StarPlanetMiniGame game, int32_t grade);

}  // namespace lonems::game::star_planet

#endif  // LONEMS_GAME_STAR_PLANET_STAR_PLANET_REWARDS_H_
