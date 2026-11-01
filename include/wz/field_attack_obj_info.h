#ifndef LONEMS_WZ_FIELD_ATTACK_OBJ_INFO_H_
#define LONEMS_WZ_FIELD_ATTACK_OBJ_INFO_H_

#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// CFieldAttackObj::SetAttack 0x87A0D0 refuses an attack index above this
inline constexpr uint8_t kMaxFieldAttackObjAttackIndex = 10;

// <id>/info/attackInfo/<index>, FAO_ATTACKINFO
struct FieldAttackObjAttackInfo {
  int32_t template_id = 0;
  uint8_t index = 0;
  int32_t skill_id = 0;
  // Fires every get_interval_storm_arrow_skill ms while set, else once
  bool repeat = false;
};

// Etc.wz/FieldAttackObjInfo.img/<id>/info, CFieldAttackObjTemplate
struct FieldAttackObjTemplate {
  int32_t template_id = 0;
  int32_t type = 0;
  bool board_able = false;
  int32_t board_x = 0;
  int32_t board_y = 0;
  int32_t range = 0;
  int32_t page_idx = 0;
};

class FieldAttackObjInfo {
 public:
  [[nodiscard]] static FieldAttackObjInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const FieldAttackObjInfo& Get();

  [[nodiscard]] const FieldAttackObjTemplate* GetTemplate(
      int32_t template_id) const;
  // The attackInfo that casts the skill, nullptr for none and for skill 0
  [[nodiscard]] const FieldAttackObjAttackInfo* FindAttackInfo(
      int32_t skill_id) const;
  [[nodiscard]] std::span<const FieldAttackObjTemplate> templates() const {
    return templates_;
  }
  [[nodiscard]] std::span<const FieldAttackObjAttackInfo> attack_infos() const {
    return attack_infos_;
  }

 private:
  // Sorted by template id
  std::vector<FieldAttackObjTemplate> templates_;
  // Sorted by skill id, with no skill 0 entry
  std::vector<FieldAttackObjAttackInfo> attack_infos_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_FIELD_ATTACK_OBJ_INFO_H_
