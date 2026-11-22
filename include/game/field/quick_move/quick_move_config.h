#ifndef LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_CONFIG_H_
#define LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_CONFIG_H_

#include <array>

#include "game/constants/instance/monster_park_constants.h"
#include "game/field/quick_move/quick_move.h"

namespace lonems::game::field {

inline constexpr std::array kQuickMoveInfos = {
    QuickMoveInfo{.qmi_id = 4,
                  .code = QuickMoveCode::kBoat,
                  .level_min = 1,
                  .message = "Utilize various controls.",
                  .script = QuickMoveScript{.name = "eunice_quick_move",
                                            .speaker_id = 9270035}},
    QuickMoveInfo{.qmi_id = 5,
                  .code = QuickMoveCode::kPinkKnightOfCygnusWoman,
                  .level_min = 1,
                  .message = "Drop a cash item.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9000020}},
    QuickMoveInfo{.qmi_id = 6,
                  .code = QuickMoveCode::kPinkKnightOfCygnusMan,
                  .level_min = 1,
                  .message = "Use game options.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9010000}},
    QuickMoveInfo{.qmi_id = 1,
                  .template_id = 9010022,
                  .code = QuickMoveCode::kDimensionalPortal,
                  .level_min = 1,
                  .message = "Move to a variety of #cinstances#."},
    QuickMoveInfo{
        .qmi_id = 7,
        .code = QuickMoveCode::kFreeMarket,
        .level_min = 1,
        .message = "Move to #cFree Market# to trade items with players.",
        .script = QuickMoveScript{.name = "quick_move_market",
                                  .speaker_id = 9270035}},
    QuickMoveInfo{.qmi_id = 8,
                  .code = QuickMoveCode::kCat,
                  .level_min = 1,
                  .message = "Trade items for Maple Leaves.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9010038}},
    QuickMoveInfo{.qmi_id = 9,
                  .code = QuickMoveCode::kBaret,
                  .level_min = 1,
                  .message = "Trade Event Coins.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9010040}},
    QuickMoveInfo{.qmi_id = 10,
                  .code = QuickMoveCode::kGirl,
                  .level_min = 1,
                  .message = "Access events.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9201148}},
    QuickMoveInfo{.qmi_id = 11,
                  .code = QuickMoveCode::kWaitress,
                  .level_min = 1,
                  .message = "Use Monster Battle controls.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9000158}},
    QuickMoveInfo{.qmi_id = 12,
                  .code = QuickMoveCode::kAnnouncer,
                  .level_min = 1,
                  .message = "Use #cMaple Auction# controls.",
                  .script = QuickMoveScript{.name = "quick_move_service",
                                            .speaker_id = 9030300}},
    QuickMoveInfo{.qmi_id = 13,
                  .code = QuickMoveCode::kMonsterPark,
                  .level_min = constants::kMonsterParkTiers.front().level_min,
                  .message = "Take the #cMonster Park Shuttle#.",
                  .script = QuickMoveScript{.name = "mParkShuttle",
                                            .speaker_id = 9071003}},
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_CONFIG_H_
