#ifndef LONEMS_SERVER_QUICK_MOVE_CONFIG_H_
#define LONEMS_SERVER_QUICK_MOVE_CONFIG_H_

#include <array>

#include "game/field/quick_move.h"

namespace lonems::server {

// The Quick Move entries LP 413 lists. qmi ids must be unique
inline constexpr std::array kQuickMoveInfos = {
    game::field::QuickMoveInfo{
        .qmi_id = 1,
        .template_id = 9010022,
        .code = game::field::QuickMoveCode::kDimensionalPortal,
        .level_min = 1,
        .message = "Dimensional Mirror",
    },
    game::field::QuickMoveInfo{
        .qmi_id = 2,
        .template_id = 9071003,
        .code = game::field::QuickMoveCode::kMonsterPark,
        .level_min = 1,
        .message = "Monster Park Shuttle",
        .town_only = true,
    },
    game::field::QuickMoveInfo{
        .qmi_id = 3,
        .template_id = 1012000,
        .code = game::field::QuickMoveCode::kTaxi,
        .level_min = 1,
        .message = "Regular Cab",
        .town_only = true,
    },
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_QUICK_MOVE_CONFIG_H_
