#ifndef LONEMS_WZ_CORE_INFO_H_
#define LONEMS_WZ_CORE_INFO_H_

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

struct CoreRegenPoint {
  int32_t link = 0;
  int32_t x = 0;
  int32_t y = 0;
};

struct CoreSpec {
  int32_t core_id = 0;
  int32_t shape = 0;
  int32_t slot_max = 0;
  bool not_consume = false;
  uint16_t allowed_map_mask = 0;
  int32_t mob_lv = 0;
  int32_t mob_hp_rate = 0;
  int32_t mob_attack_rate = 0;
  int32_t mob_defense_rate = 0;
  int32_t mob_rate = 0;
  int32_t mob_rate_special = 0;
  int32_t party_exp = 0;
  int32_t party_exp_special = 0;
  int32_t drop_rate = 0;
  int32_t drop_rate_special = 0;
  int32_t drop_rate_herb = 0;
  int32_t drop_rate_mineral = 0;
  int32_t drop_rare_equip = 0;
  int32_t mob_id = 0;
  std::vector<CoreRegenPoint> regen_points;
  int32_t reward_type = 0;
  std::vector<int32_t> rewards;
  int32_t quest_id = 0;
  int32_t mission_map = 0;
  int32_t background = 0;
  std::string_view mob_skin;
  std::string_view bgm;

  [[nodiscard]] bool AppliesToLink(int32_t link) const;
};

class CoreInfo {
 public:
  [[nodiscard]] static CoreInfo Load(const WzPackage& item_wz);
  [[nodiscard]] static const CoreInfo& Get();
  [[nodiscard]] const CoreSpec* Find(int32_t core_id) const;
  [[nodiscard]] std::span<const CoreSpec> cores() const { return cores_; }

 private:
  std::vector<CoreSpec> cores_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_CORE_INFO_H_
