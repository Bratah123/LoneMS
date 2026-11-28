#include "wz/field_skill_info.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr int32_t kMillisPerSecond = 1000;

}  // namespace

FieldSkillInfo FieldSkillInfo::Load(const WzPackage& skill_wz) {
  FieldSkillInfo info;
  for (const WzProperty entry : skill_wz.root()["FieldSkill.img"]) {
    const std::optional<int32_t> skill_id = util::ParseInt32(entry.name());
    if (!skill_id || *skill_id < kFirstFieldSkillId ||
        std::cmp_greater_equal(*skill_id - kFirstFieldSkillId,
                               kMaxFieldSkills)) {
      util::LogWarn("[Wz] FieldSkill.img entry '{}' is outside {}-{}",
                    entry.name(), kFirstFieldSkillId,
                    kFirstFieldSkillId + kMaxFieldSkills - 1);
      continue;
    }
    HekatonFieldSkillEntry& skill =
        info.entries_[static_cast<size_t>(*skill_id - kFirstFieldSkillId)];
    skill.skill_id = *skill_id;
    skill.interval = entry.GetInt("interval", 0);
    skill.duration = entry.GetInt("time", 0) * kMillisPerSecond;
    skill.prop = entry.GetInt("prop", 0);
    skill.x = entry.GetInt("x", 0);
    skill.y = entry.GetInt("y", 0);
    skill.z = entry.GetInt("z", 0);
    skill.target_user_count = entry.GetInt("count", 0);
    skill.bullet_count = entry.GetInt("bulletCount", 0);
    skill.damage = entry.GetInt("damage", 0);
    skill.add_damage = entry.GetInt("addDamage", 0);
    skill.damage_type =
        static_cast<FieldSkillDamageType>(entry.GetInt("damageType", 0));
    skill.cooltime = entry.GetInt("cooltime", 0);
    skill.attack_start = entry.GetInt("attackStart", 0);
    skill.attack_end = entry.GetInt("attackEnd", 0);
    skill.relation_mob = entry.GetInt("relationMob", 0);
    const WzProperty lt = entry["lt"];
    const WzProperty rb = entry["rb"];
    if (lt && rb) {
      const WzVector left_top = lt.GetVector();
      const WzVector right_bottom = rb.GetVector();
      skill.affected_area = {.left = left_top.x,
                             .top = left_top.y,
                             .right = right_bottom.x,
                             .bottom = right_bottom.y};
      skill.has_affected_area = true;
    }
    ++info.count_;
  }
  return info;
}

// CUserLocal::SetDamagedByHekatonFieldSkill 0x14D52D0
int64_t MaxFieldSkillDamage(const HekatonFieldSkillEntry& skill,
                            const int64_t max_hp) {
  const int64_t percent_of_max_hp = max_hp * skill.damage / util::kPercent;
  switch (skill.damage_type) {
    case FieldSkillDamageType::kFlat:
      return skill.damage;
    case FieldSkillDamageType::kPercentOfMaxHp:
      return percent_of_max_hp;
    case FieldSkillDamageType::kMaxHp:
      return max_hp;
    case FieldSkillDamageType::kFixDamForFieldSkill:
      return skill.add_damage + percent_of_max_hp;
    case FieldSkillDamageType::kNone:
      break;
  }
  return 0;
}

const FieldSkillInfo& FieldSkillInfo::Get() {
  return GameData::Get().field_skill_info();
}

const HekatonFieldSkillEntry* FieldSkillInfo::Find(
    const int32_t skill_id) const {
  if (skill_id < kFirstFieldSkillId ||
      std::cmp_greater_equal(skill_id - kFirstFieldSkillId, kMaxFieldSkills)) {
    return nullptr;
  }
  const HekatonFieldSkillEntry& skill =
      entries_[static_cast<size_t>(skill_id - kFirstFieldSkillId)];
  return skill.skill_id == skill_id ? &skill : nullptr;
}

}  // namespace lonems::wz
