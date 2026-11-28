#ifndef LONEMS_WZ_FIELD_SKILL_INFO_H_
#define LONEMS_WZ_FIELD_SKILL_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>

namespace lonems::wz {

class WzPackage;

inline constexpr int32_t kFirstFieldSkillId = 1000;
inline constexpr size_t kMaxFieldSkills = 32;

// CSkillInfo::LoadHekatonFieldSkill 0xC82E80 reads it as damageType
enum class FieldSkillDamageType : int32_t {
  kNone = 0,
  kFlat = 1,
  kPercentOfMaxHp = 2,
  kMaxHp = 3,
  kFixDamForFieldSkill = 4,
};

struct FieldSkillRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
};

// CSkillInfo::LoadHekatonFieldSkill 0xC82E80, client HEKATONFIELDSKILLENTRY
struct HekatonFieldSkillEntry {
  int32_t skill_id = 0;
  int32_t interval = 0;
  int32_t duration = 0;
  int32_t prop = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t z = 0;
  int32_t target_user_count = 0;
  int32_t bullet_count = 0;
  int32_t damage = 0;
  int32_t add_damage = 0;
  FieldSkillDamageType damage_type = FieldSkillDamageType::kNone;
  int32_t cooltime = 0;
  int32_t attack_start = 0;
  int32_t attack_end = 0;
  int32_t relation_mob = 0;
  FieldSkillRect affected_area;
  bool has_affected_area = false;
};

// The most one hit can take. Type 4 drops the client's defence reduction
[[nodiscard]] int64_t MaxFieldSkillDamage(const HekatonFieldSkillEntry& skill,
                                          int64_t max_hp);

// Skill.wz/FieldSkill.img, read once at startup
class FieldSkillInfo {
 public:
  [[nodiscard]] static FieldSkillInfo Load(const WzPackage& skill_wz);
  [[nodiscard]] static const FieldSkillInfo& Get();

  // nullptr for an id FieldSkill.img does not hold
  [[nodiscard]] const HekatonFieldSkillEntry* Find(int32_t skill_id) const;
  [[nodiscard]] size_t size() const { return count_; }

 private:
  std::array<HekatonFieldSkillEntry, kMaxFieldSkills> entries_{};
  size_t count_ = 0;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_FIELD_SKILL_INFO_H_
