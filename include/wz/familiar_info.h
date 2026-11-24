#ifndef LONEMS_WZ_FAMILIAR_INFO_H_
#define LONEMS_WZ_FAMILIAR_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

class ItemInfo;
class MobInfo;

// CFamiliar_InitFromPacket 0x73CA2B: spec/interval when the passive has none
inline constexpr int32_t kFamiliarDefaultPassiveInterval = 300000;

// Skill/FamiliarSkill.img/<id>, CSkillInfo loader 0xCBA310
struct FamiliarSkill {
  int32_t skill_id = 0;
  int32_t interval = 0;
  int32_t time = 0;
  int32_t speed = 0;
  int32_t prop = 0;
  int32_t target_count = 0;
  int32_t attack_count = 0;
  int32_t knockback = 0;
  int32_t attract = 0;
  int32_t stun = 0;
  int32_t slow = 0;
  int32_t poison = 0;
  WzVector lt;
  WzVector rb;
};

// Character/Familiar/<id>.img and Etc/FamiliarInfo.img, loader 0x742F00
struct FamiliarTemplate {
  int32_t familiar_id = 0;
  int32_t mob_id = 0;
  int32_t card_item_id = 0;
  int32_t passive_item_id = 0;
  int32_t skill_id = 0;
  int32_t effect_after = 0;
  // info/level and info/pad, the mob's when the image has none
  int32_t level = 0;
  int32_t pad = 0;
  int32_t grade = 0;
  int32_t range = 0;
};

// Item/Consume/0286.img spec keys the familiar code reads by itself
struct FamiliarPassive {
  int32_t item_id = 0;
  int32_t interval = kFamiliarDefaultPassiveInterval;
  int32_t start_time = 0;
  bool party_target = false;
  // reward/meso of a reward/type 1
  int32_t reward_meso = 0;
  int32_t inc_fatigue = 0;
  int32_t dec_fatigue = 0;
  // familiar/targetList. Empty means the summoned familiar
  std::vector<uint32_t> fatigue_targets;
};

// Every familiar table, built once at startup. Sorted, read by binary search
class FamiliarInfo {
 public:
  [[nodiscard]] static FamiliarInfo Load(const WzPackage& character_wz,
                                         const WzPackage& etc_wz,
                                         const WzPackage& skill_wz,
                                         const MobInfo& mobs,
                                         const ItemInfo& items);
  [[nodiscard]] static const FamiliarInfo& Get();

  // Only a familiar with a template and a skill the client can build
  [[nodiscard]] const FamiliarTemplate* GetFamiliar(int32_t familiar_id) const;
  [[nodiscard]] const FamiliarTemplate* GetFamiliarByCard(
      int32_t item_id) const;
  [[nodiscard]] const FamiliarSkill* GetSkill(int32_t skill_id) const;
  [[nodiscard]] const FamiliarPassive* GetPassive(int32_t item_id) const;
  [[nodiscard]] bool IsBlockedField(int32_t field_id) const;

  [[nodiscard]] std::span<const FamiliarTemplate> familiars() const {
    return familiars_;
  }
  [[nodiscard]] std::span<const FamiliarSkill> skills() const {
    return skills_;
  }
  [[nodiscard]] std::span<const int32_t> booster_pack_cards(bool common) const {
    return common ? common_booster_cards_ : other_booster_cards_;
  }

 private:
  std::vector<FamiliarTemplate> familiars_;
  // Indexes into familiars_, sorted by card item id
  std::vector<uint32_t> by_card_;
  std::vector<int32_t> common_booster_cards_;
  std::vector<int32_t> other_booster_cards_;
  std::vector<FamiliarSkill> skills_;
  std::vector<FamiliarPassive> passives_;
  std::vector<int32_t> blocked_fields_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_FAMILIAR_INFO_H_
