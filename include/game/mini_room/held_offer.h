#ifndef LONEMS_GAME_MINI_ROOM_HELD_OFFER_H_
#define LONEMS_GAME_MINI_ROOM_HELD_OFFER_H_

#include <cstdint>
#include <optional>

#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"

namespace lonems::game::character {

class CharacterData;

}  // namespace lonems::game::character

namespace lonems::game::mini_room {

// An offered or listed item. It stays in the owner's inventory, held
struct HeldOffer {
  inventory::InventoryType tab = inventory::InventoryType::kEquip;
  int16_t position = 0;
  int64_t sn = 0;
  int32_t item_id = 0;
  int32_t count = 0;
};

// Whether a held offer may be taken: same serial, enough units, not expired
[[nodiscard]] bool IsOfferIntact(const character::CharacterData& character,
                                 const HeldOffer& offer, int64_t now);

// The item as a room shows it: the owner's copy with count units
[[nodiscard]] std::optional<item::ItemSlot> OfferedItem(
    const character::CharacterData& character, const HeldOffer& offer,
    int32_t count);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_HELD_OFFER_H_
