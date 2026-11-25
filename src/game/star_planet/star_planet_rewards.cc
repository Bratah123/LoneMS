#include "game/star_planet/star_planet_rewards.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include "wz/star_planet_info.h"

namespace lonems::game::star_planet {

namespace {
namespace sprc = constants;
}  // namespace

const StarPlanetData& StarPlanetRules() {
  static const StarPlanetData rules = DefaultStarPlanetData();
  return rules;
}

const constants::StarPlanetMountCoupon* FindMountCoupon(const int32_t item_id) {
  const auto* const found =
      std::ranges::find(sprc::kStarPlanetMountCoupons, item_id,
                        &constants::StarPlanetMountCoupon::item_id);
  return found != sprc::kStarPlanetMountCoupons.end() ? found : nullptr;
}

const constants::StarPlanetBenefitSkill* FindBenefitSkill(const int32_t icon) {
  const auto* const found =
      std::ranges::find(sprc::kStarPlanetBenefitSkills, icon,
                        &constants::StarPlanetBenefitSkill::icon);
  return found != sprc::kStarPlanetBenefitSkills.end() ? found : nullptr;
}

std::optional<int32_t> BenefitSkillGrade(const int32_t skill_id) {
  for (const constants::StarPlanetBenefitSkill& skill :
       sprc::kStarPlanetBenefitSkills) {
    if (skill.skill_id == skill_id || skill.female_skill_id == skill_id) {
      return skill.grade;
    }
  }
  for (const constants::StarPlanetMountCoupon& coupon :
       sprc::kStarPlanetMountCoupons) {
    if (coupon.skill_id == skill_id) {
      return coupon.grade;
    }
  }
  return std::nullopt;
}

std::optional<uint16_t> GradeQuestOf(const int32_t grade) {
  if (grade < sprc::kStarPlanetGradeQuestFirstGrade ||
      grade > sprc::kStarPlanetGradeQuestLastGrade) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(sprc::kStarPlanetGradeQuestFirst + grade -
                               sprc::kStarPlanetGradeQuestFirstGrade);
}

int32_t OwnedOptionMask(const StarPlanetMiniGame game, const int32_t grade) {
  const wz::StarPlanetInfo& info = wz::StarPlanetInfo::Get();
  const int32_t options = info.OptionCount(std::to_underlying(game));
  int32_t owned = 1;
  for (int32_t step = 0; step <= grade; ++step) {
    for (const int32_t benefit : info.Benefits(step)) {
      const auto* const icon =
          std::ranges::find(sprc::kStarPlanetOptionIcons, benefit,
                            &constants::StarPlanetOptionIcon::icon);
      if (icon != sprc::kStarPlanetOptionIcons.end() && icon->game == game) {
        ++owned;
      }
    }
  }
  owned = std::clamp(owned, 1, std::max(options, 1));
  return static_cast<int32_t>((1U << static_cast<uint32_t>(owned)) - 1U);
}

}  // namespace lonems::game::star_planet
