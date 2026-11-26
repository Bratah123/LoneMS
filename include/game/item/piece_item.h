#ifndef LONEMS_GAME_ITEM_PIECE_ITEM_H_
#define LONEMS_GAME_ITEM_PIECE_ITEM_H_

#include <cstdint>

#include "user/user_fwd.h"

namespace lonems::game::item {

// CTabCollectPiece::CanGetReward 0xF89BE0: one of every piece for one reward
[[nodiscard]] bool ExchangePieceItems(user::User& user, int32_t reward_item_id);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_PIECE_ITEM_H_
