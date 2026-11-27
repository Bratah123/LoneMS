#include "game/item/inverse_codex.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/constants/instance/kritias_invasion_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "wz/item_info.h"

namespace lonems::game::item {
namespace {

// CItemInfo::GetItemSlot 0x986E50 gives a new growth item this level
constexpr int32_t kCodexInitGrowthLevel = 1;

}  // namespace

std::optional<InverseCodexQuote> QuoteInverseCodex(const int32_t level) {
  const wz::GrowthOption* option =
      wz::ItemInfo::Get().GetGrowthOption(constants::kInverseCodexItem);
  if (option == nullptr || option->fix_level || level <= 0 ||
      std::cmp_greater(level, option->levels.size())) {
    return std::nullopt;
  }
  InverseCodexQuote quote{
      .level = level, .max_level = static_cast<int32_t>(option->levels.size())};
  const int64_t point =
      option->levels[static_cast<size_t>(level) - 1].exp_point;
  if (level < quote.max_level && point > 0) {
    quote.cost = static_cast<int32_t>(
        (point + constants::kInverseCodexPointsPerStone - 1) /
        constants::kInverseCodexPointsPerStone);
  }
  return quote;
}

std::optional<InverseCodexQuote> QuoteWornInverseCodex(
    const character::CharacterData& character) {
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(kInverseCodexPosition);
  const auto* equip =
      slot != nullptr ? std::get_if<ItemSlotEquip>(&slot->item) : nullptr;
  if (equip == nullptr || equip->base.item_id != constants::kInverseCodexItem) {
    return std::nullopt;
  }
  return QuoteInverseCodex(equip->item.level == 0 ? kCodexInitGrowthLevel
                                                  : equip->item.level);
}

}  // namespace lonems::game::item
