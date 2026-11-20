#ifndef LONEMS_GAME_COMMERCE_OPTION_TRANSFER_H_
#define LONEMS_GAME_COMMERCE_OPTION_TRANSFER_H_

#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::commerce {

// CP 428 from UI 188. Every path answers with LP 578 type 63
void OnCommerciEquipUpgradeRequest(user::User& user, int16_t from_position,
                                   int16_t to_position, int32_t anvil_item_id);

}  // namespace lonems::game::commerce

#endif  // LONEMS_GAME_COMMERCE_OPTION_TRANSFER_H_
