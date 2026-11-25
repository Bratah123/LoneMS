#ifndef LONEMS_GAME_ITEM_ITEM_FWD_H_
#define LONEMS_GAME_ITEM_ITEM_FWD_H_

#include <variant>

namespace lonems::game::item {

struct ItemSlotBundle;
struct ItemSlotEquip;
struct ItemSlotPet;

using ItemSlot = std::variant<ItemSlotEquip, ItemSlotBundle, ItemSlotPet>;

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_FWD_H_
