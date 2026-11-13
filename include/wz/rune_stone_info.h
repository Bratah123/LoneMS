#ifndef LONEMS_WZ_RUNE_STONE_INFO_H_
#define LONEMS_WZ_RUNE_STONE_INFO_H_

#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// One Etc/RuneStone.img/exceptMap entry, a decimal prefix of a 9 digit id
struct RuneStoneExceptMap {
  int32_t prefix = 0;
  // 10 to the power of the digits the prefix leaves out of the field id
  int32_t divisor = 1;
};

// Etc/RuneStone.img info and exceptMap, which the client never reads
class RuneStoneInfo {
 public:
  [[nodiscard]] static RuneStoneInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const RuneStoneInfo& Get();

  // False when the image is missing: no stone ever spawns
  [[nodiscard]] bool loaded() const { return loaded_; }
  [[nodiscard]] int32_t min_level() const { return min_level_; }
  [[nodiscard]] int32_t max_level() const { return max_level_; }
  [[nodiscard]] int32_t max_rune_stone_at_field() const {
    return max_rune_stone_at_field_;
  }
  [[nodiscard]] std::span<const RuneStoneExceptMap> except_maps() const {
    return except_maps_;
  }
  [[nodiscard]] bool IsExceptMap(int32_t field_id) const;

 private:
  bool loaded_ = false;
  int32_t min_level_ = 0;
  int32_t max_level_ = 0;
  int32_t max_rune_stone_at_field_ = 0;
  std::vector<RuneStoneExceptMap> except_maps_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_RUNE_STONE_INFO_H_
