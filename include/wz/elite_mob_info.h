#ifndef LONEMS_WZ_ELITE_MOB_INFO_H_
#define LONEMS_WZ_ELITE_MOB_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "wz/mob_info.h"

namespace lonems::wz {

class WzPackage;

// One distinct (skill, level) of an EliteMobSkill.img grade
struct EliteMobSkillEntry {
  MobSkillInfo info;
  // How many times the grade lists the pair, its pick weight
  int32_t weight = 0;
};

// CEliteMobDataMan::Load 0x6FD040: Skill/EliteMobSkill and Effect/EliteMobEff
class EliteMobInfo {
 public:
  static constexpr size_t kGradeCount = 3;

  [[nodiscard]] static EliteMobInfo Load(const WzPackage* skill_wz,
                                         const WzPackage* effect_wz);
  [[nodiscard]] static const EliteMobInfo& Get();

  // A missing image: no mob ever turns elite
  [[nodiscard]] bool empty() const;
  [[nodiscard]] std::span<const EliteMobSkillEntry> grade_skills(
      size_t grade) const;
  // SetEliteEffectSkillSet 0x6FC1E0: an EliteMobEff/<n>/skill child
  [[nodiscard]] bool HasModifier(int32_t skill) const;
  [[nodiscard]] size_t modifier_count() const { return modifiers_.size(); }

 private:
  std::array<std::vector<EliteMobSkillEntry>, kGradeCount> grades_;
  // Sorted skill ids with an EliteMobEff modifier
  std::vector<int32_t> modifiers_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_ELITE_MOB_INFO_H_
