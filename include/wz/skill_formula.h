#ifndef LONEMS_WZ_SKILL_FORMULA_H_
#define LONEMS_WZ_SKILL_FORMULA_H_

#include <cstdint>
#include <optional>
#include <string_view>

namespace lonems::wz {

// Evaluates a Skill.wz "common" formula such as "3+d(x/6)" at skill level x
// (x, X and y all name the level): + - * /, (), u() = ceil, d() = floor.
[[nodiscard]] std::optional<double> EvaluateSkillFormula(
    std::string_view formula, int32_t x);

}  // namespace lonems::wz

#endif  // LONEMS_WZ_SKILL_FORMULA_H_
