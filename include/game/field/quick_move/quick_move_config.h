#ifndef LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_CONFIG_H_
#define LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_CONFIG_H_

#include <array>

#include "game/field/quick_move/quick_move.h"

namespace lonems::game::field {

// The Quick Move entries LP 413 lists. qmi ids must be unique
inline constexpr std::array kQuickMoveInfos = {
    QuickMoveInfo{
        .qmi_id = 4,
        .template_id = 9270035,
        .code = QuickMoveCode::kBoat,
        .level_min = 1,
        .message = "Travel and Services",
        .town_only = true,
        .script_name = "eunice_quick_move",
    },
    QuickMoveInfo{
        .qmi_id = 1,
        .template_id = 9010022,
        .code = QuickMoveCode::kDimensionalPortal,
        .level_min = 1,
        .message = "Dimensional Mirror",
    },
    QuickMoveInfo{
        .qmi_id = 2,
        .template_id = 9071003,
        .code = QuickMoveCode::kMonsterPark,
        .level_min = 1,
        .message = "Monster Park Shuttle",
        .town_only = true,
    },
    QuickMoveInfo{
        .qmi_id = 3,
        .template_id = 1012000,
        .code = QuickMoveCode::kTaxi,
        .level_min = 1,
        .message = "Regular Cab",
        .town_only = true,
    },
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_CONFIG_H_
