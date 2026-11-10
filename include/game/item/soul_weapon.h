#ifndef LONEMS_GAME_ITEM_SOUL_WEAPON_H_
#define LONEMS_GAME_ITEM_SOUL_WEAPON_H_

#include <cstdint>

#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"

namespace lonems::wz {
class ItemTemplate;
struct ItemSkillOption;
}  // namespace lonems::wz

namespace lonems::game::stat {
struct EquippedItems;
}  // namespace lonems::game::stat

namespace lonems::game::item {

// CheckItemSkillSocketModifyEquipItem 0x70D130: socket id = enchanter - this
inline constexpr int32_t kItemSkillSocketIdBase = 2'589'999;
// CheckItemSkillOptionModifyEquipItem 0x70CF10: option id = soul - this
inline constexpr int32_t kItemSkillOptionIdBase = 2'590'999;

[[nodiscard]] constexpr int32_t GetItemSkillSocketId(
    const int32_t enchanter_id) {
  return enchanter_id - kItemSkillSocketIdBase;
}
[[nodiscard]] constexpr int32_t GetItemSkillOptionId(const int32_t soul_id) {
  return soul_id - kItemSkillOptionIdBase;
}

// CheckItemSkillSocketModifyEquipItem 0x70D130 and the enchanter's req list
[[nodiscard]] UpgradeRefusal CheckItemSkillSocketModifyEquipItem(
    const wz::ItemTemplate& enchanter, bool enchanter_protected,
    const UpgradeTarget& target);

// CheckItemSkillOptionModifyEquipItem 0x70CF10
[[nodiscard]] UpgradeRefusal CheckItemSkillOptionModifyEquipItem(
    const wz::ItemTemplate& soul, bool soul_protected,
    const UpgradeTarget& target);

// The enchanter's or soul's info/success in percent
[[nodiscard]] bool RollItemSkillUpgrade(const wz::ItemTemplate& item,
                                        util::Rng& rng);

// KMST CItemOptionInfo::GetItemOptionValue 0xA9CFE0, 0 with no tempOption
[[nodiscard]] uint16_t RollSoulOption(const wz::ItemSkillOption& option,
                                      util::Rng& rng);

// Makes the weapon a Soul Weapon of the socket
void SetSoulSocket(ItemSlotEquip& equip, int32_t socket_id);
// Applies the soul, replacing any earlier one
void SetSoul(ItemSlotEquip& equip, int32_t option_id, uint16_t soul_option);

// The real part 11 weapon's soul state CUserLocal::Update 0x1526600 reads
struct WornSoulWeapon {
  bool worn = false;
  int64_t sn = 0;
  // The socket's soulMax, xSoulMP
  int32_t soul_max = 0;
  int32_t option_id = 0;
  // The soul's skill, rSoulMP, 0 with no soul applied
  int32_t skill_id = 0;

  bool operator==(const WornSoulWeapon&) const = default;
};
[[nodiscard]] WornSoulWeapon FindWornSoulWeapon(
    const stat::EquippedItems& equipped);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_SOUL_WEAPON_H_
