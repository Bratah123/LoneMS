#ifndef LONEMS_WZ_INNER_ABILITY_INFO_H_
#define LONEMS_WZ_INNER_ABILITY_INFO_H_

#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// Etc.wz/InnerAbility.img, which CItemInfo keeps at +1364 and +1380
class InnerAbilityInfo {
 public:
  [[nodiscard]] static InnerAbilityInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const InnerAbilityInfo& Get();

  // OptionRequirePoint/Rate/<grade>, the Honor EXP of a rank lock
  [[nodiscard]] std::span<const int32_t> rank_lock_points() const {
    return rank_lock_points_;
  }
  // OptionRequirePoint/Ability/<locks - 1>, the Honor EXP of locked lines
  [[nodiscard]] std::span<const int32_t> line_lock_points() const {
    return line_lock_points_;
  }

  // CUIInnerAbility::CalculatePoint 0xFFDC20 via GetRequireHonor 0x922CB0
  [[nodiscard]] int32_t GetResetHonorExp(int32_t rank_lock,
                                         int32_t line_locks) const;

 private:
  std::vector<int32_t> rank_lock_points_;
  std::vector<int32_t> line_lock_points_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_INNER_ABILITY_INFO_H_
