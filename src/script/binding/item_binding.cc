#include <lua.h>
#include <lualib.h>

#include <cstdint>
#include <optional>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "script/binding/binding.h"
#include "script/binding/item.h"
#include "script/binding/user.h"
#include "user/user.h"
#include "wz/string_info.h"

namespace lonems::script {

namespace {

using game::inventory::InventoryItem;
using game::inventory::InventoryType;

constexpr int32_t kItemTypeDivisor = 1000000;

const InventoryItem& Resolve(const Item& self, const ScriptArgs& args) {
  const std::optional<InventoryType> type = ItemInventoryType(self.item_id);
  const InventoryItem* slot = type ? ConversationUser(args.state())
                                         .character_data()
                                         .inventory(*type)
                                         .Find(self.position)
                                   : nullptr;
  if (slot == nullptr || game::item::Base(slot->item).item_id != self.item_id) {
    luaL_error(args.state(), "item %d is no longer at position %d",
               self.item_id, static_cast<int>(self.position));
  }
  return *slot;
}

}  // namespace

std::optional<InventoryType> ItemInventoryType(const int32_t item_id) {
  const int32_t type = item_id / kItemTypeDivisor;
  if (std::cmp_less(type, std::to_underlying(InventoryType::kEquip)) ||
      std::cmp_greater(type, std::to_underlying(InventoryType::kCash))) {
    return std::nullopt;
  }
  return static_cast<InventoryType>(type);
}

LONEMS_SCRIPT_PROPERTY(Item, id, "number") { return args.Return(self.item_id); }

LONEMS_SCRIPT_PROPERTY(Item, position, "number") {
  return args.Return(self.position);
}

LONEMS_SCRIPT_PROPERTY(Item, name, "string") {
  return args.Return(wz::StringInfo::Get().GetItemName(self.item_id));
}

LONEMS_SCRIPT_PROPERTY(Item, count, "number") {
  const InventoryItem& slot = Resolve(self, args);
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot.item);
  return args.Return(bundle != nullptr ? static_cast<int32_t>(bundle->number)
                                       : 1);
}

}  // namespace lonems::script
