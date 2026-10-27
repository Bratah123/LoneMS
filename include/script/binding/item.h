#ifndef LONEMS_SCRIPT_BINDING_ITEM_H_
#define LONEMS_SCRIPT_BINDING_ITEM_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/inventory.h"
#include "script/binding/binding.h"

namespace lonems::script {

struct Item {
  static constexpr std::string_view kScriptClass = "Item";
  static constexpr ScriptObjectTag kScriptTag = ScriptObjectTag::kItem;

  int32_t item_id = 0;
  int16_t position = 0;
};

[[nodiscard]] std::optional<game::character::InventoryType> ItemInventoryType(
    int32_t item_id);

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_BINDING_ITEM_H_
