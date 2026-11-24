#ifndef LONEMS_GAME_ITEM_NEBULITE_H_
#define LONEMS_GAME_ITEM_NEBULITE_H_

#include <cstdint>
#include <optional>

#include "game/character/character_stat.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// get_nebulite_grade 0x6DA9A0
[[nodiscard]] constants::NebuliteGrade GetNebuliteGrade(int32_t item_id);

// is_nebulite_suitable_for_equip 0x98A4D0: whether the nebulite fits the equip
[[nodiscard]] bool CanMountNebulite(int32_t nebulite_id, int32_t equip_id);

// CDraggableItem::CheckDropOnSocketCreator 0x6DF4F0
[[nodiscard]] UpgradeRefusal CheckSocketCreate(const UpgradeTarget& target,
                                               character::Gender gender);

// CDraggableItem::CheckDropOnNebuliteMount 0x6DEE90 and the mount request
[[nodiscard]] UpgradeRefusal CheckNebuliteMount(const UpgradeTarget& target,
                                                character::Gender gender,
                                                int32_t nebulite_id);

// CDraggableItem::CheckDropOnNebuliteDiffuser 0x6DF280 and the use request
[[nodiscard]] UpgradeRefusal CheckNebuliteDiffuse(const UpgradeTarget& target,
                                                  character::Gender gender);

// CDraggableItem::CheckDropNebulite 0x6DF0F0: a cube or fusion input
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

// CUINebuliteFusion::OnChildNotify 0xDC0510 by higher grade, none for S
[[nodiscard]] std::optional<FusionFee> GetFusionFee(
    constants::NebuliteGrade higher);

// A nebulite of the grade, or the next one by the chance. 0 when none loaded
[[nodiscard]] int32_t RollAlienCube(int32_t nebulite_id, util::Rng& rng);
[[nodiscard]] int32_t RollBoAlienCube(int32_t nebulite_id, util::Rng& rng);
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
