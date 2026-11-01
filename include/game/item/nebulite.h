#ifndef LONEMS_GAME_ITEM_NEBULITE_H_
#define LONEMS_GAME_ITEM_NEBULITE_H_

#include <cstdint>
#include <optional>

#include "game/character/character_stat.h"
#include "game/constants/nebulite_constants.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// sub_6DA9A0 0x6DA9A0
[[nodiscard]] constants::NebuliteGrade GetNebuliteGrade(int32_t item_id);

// sub_98A4D0 0x98A4D0: whether the nebulite fits the equip
[[nodiscard]] bool CanMountNebulite(int32_t nebulite_id, int32_t equip_id);

// sub_6DF4F0 0x6DF4F0: the socket creator's drop checks
[[nodiscard]] UpgradeRefusal CheckSocketCreate(const UpgradeTarget& target,
                                               character::Gender gender);

// sub_6DEE90 0x6DEE90 and CUIAlienStone_SendNebuliteMountRequest 0xDC8620
[[nodiscard]] UpgradeRefusal CheckNebuliteMount(const UpgradeTarget& target,
                                                character::Gender gender,
                                                int32_t nebulite_id);

// sub_6DF280 0x6DF280 and sub_DC89E0 0xDC89E0
[[nodiscard]] UpgradeRefusal CheckNebuliteDiffuse(const UpgradeTarget& target,
                                                  character::Gender gender);

// sub_6DF0F0 0x6DF0F0 and sub_DC24D0 0xDC24D0: a cube or fusion input
[[nodiscard]] UpgradeRefusal CheckRerollableNebulite(const ItemSlot& item);

// CUINebuliteFusion_SendFusionRequest 0xDC2BF0 after the update time
struct NebuliteFusionRequest {
  int16_t first_position = 0;
  int32_t first_id = 0;
  int16_t second_position = 0;
  int32_t second_id = 0;
  // The client's fee, only compared with the server's
  int64_t money = 0;
  int32_t tickets = 0;
};

struct FusionFee {
  int64_t money = 0;
  int32_t tickets = 0;
};

// sub_DC0510 0xDC0510 on the higher grade, nullopt for S or no grade
[[nodiscard]] std::optional<FusionFee> GetFusionFee(
    constants::NebuliteGrade higher);

// A nebulite of the grade, or the next one by the chance. 0 when none loaded
[[nodiscard]] int32_t RollAlienCube(int32_t nebulite_id, util::Rng& rng);
[[nodiscard]] int32_t RollNebuliteFusion(int32_t first_id, int32_t second_id,
                                         util::Rng& rng);
// A grade by the box weights, then a uniform id of that grade
[[nodiscard]] int32_t RollNebuliteBox(util::Rng& rng);

// The creator's info/success in percent
[[nodiscard]] bool RollSocketCreate(const wz::ItemTemplate& creator,
                                    util::Rng& rng);

// Opens socket 0
void AddSocket(ItemSlotEquip& equip);
// Fills socket 0 with the nebulite
void MountNebulite(ItemSlotEquip& equip, int32_t nebulite_id);
// Destroys the nebulite in socket 0 and leaves the socket open
void EmptySocket(ItemSlotEquip& equip);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_NEBULITE_H_
