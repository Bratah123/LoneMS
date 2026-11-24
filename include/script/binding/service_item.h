#ifndef LONEMS_SCRIPT_BINDING_SERVICE_ITEM_H_
#define LONEMS_SCRIPT_BINDING_SERVICE_ITEM_H_

#include "game/inventory/inventory.h"
#include "script/binding/binding.h"

namespace lonems::user {
class User;
}

namespace lonems::script {

[[nodiscard]] const game::inventory::InventoryItem* ServiceItem(
    const user::User& user, game::inventory::InventoryType tab,
    const ScriptArgs& args, int position_index);

}

#endif
