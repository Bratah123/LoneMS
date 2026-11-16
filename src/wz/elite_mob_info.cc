#include "wz/elite_mob_info.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/mob_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

EliteMobInfo EliteMobInfo::Load(const WzPackage* skill_wz,
                                const WzPackage* effect_wz) {
  EliteMobInfo info;
  if (skill_wz != nullptr) {
    const WzProperty image = skill_wz->root()["EliteMobSkill.img"];
    for (size_t grade = 0; grade < kGradeCount; ++grade) {
      std::vector<EliteMobSkillEntry>& entries = info.grades_[grade];
      const std::string grade_name = std::to_string(grade);
      for (const WzProperty node : image[grade_name]) {
        MobSkillInfo skill;
        skill.skill = node.GetInt("skill", 0);
        skill.level = node.GetInt("level", 0);
        skill.action = node.GetInt("action", 0);
        skill.effect_after = node.GetInt("effectAfter", 0);
        if (skill.skill <= 0 || skill.level <= 0) {
          continue;
        }
        const auto same = std::ranges::find_if(
            entries, [&skill](const EliteMobSkillEntry& entry) {
              return entry.info.skill == skill.skill &&
                     entry.info.level == skill.level;
            });
        if (same != entries.end()) {
          ++same->weight;
          continue;
        }
        entries.push_back(EliteMobSkillEntry{.info = skill, .weight = 1});
      }
      entries.shrink_to_fit();
    }
  }
  if (effect_wz != nullptr) {
    for (const WzProperty effect : effect_wz->root()["EliteMobEff.img"]) {
      if (!util::ParseInt32(effect.name())) {
        continue;
      }
      for (const WzProperty skill : effect["skill"]) {
        if (const std::optional<int32_t> id = util::ParseInt32(skill.name())) {
          info.modifiers_.push_back(*id);
        }
      }
    }
    std::ranges::sort(info.modifiers_);
    const auto [first, last] = std::ranges::unique(info.modifiers_);
    info.modifiers_.erase(first, last);
    info.modifiers_.shrink_to_fit();
  }
  return info;
}

const EliteMobInfo& EliteMobInfo::Get() {
  return GameData::Get().elite_mob_info();
}

bool EliteMobInfo::empty() const {
  return modifiers_.empty() ||
         std::ranges::all_of(grades_,
                             [](const auto& grade) { return grade.empty(); });
}

std::span<const EliteMobSkillEntry> EliteMobInfo::grade_skills(
    const size_t grade) const {
  return grade < kGradeCount
             ? std::span<const EliteMobSkillEntry>(grades_[grade])
             : std::span<const EliteMobSkillEntry>{};
}

bool EliteMobInfo::HasModifier(const int32_t skill) const {
  return std::ranges::binary_search(modifiers_, skill);
}

}  // namespace lonems::wz
