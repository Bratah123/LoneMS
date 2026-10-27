#ifndef LONEMS_SERVER_EVENT_LIST_CONFIG_H_
#define LONEMS_SERVER_EVENT_LIST_CONFIG_H_

#include <array>
#include <optional>

#include "game/event/event_list.h"

namespace lonems::server {

inline constexpr std::array kEventNotifies = {
    game::event::EventNotify{
        .key = 0,
        .text = "Welcome to LoneMS! Check the events running right now.",
    },
};

// The events LP 279 lists. Event ids must be unique
inline constexpr std::array kEventInfos = {
    // Scripts/npc/victoria_taxi.luau charges no fare
    game::event::EventInfo{
        .event_id = 1,
        .name = "Free Regular Cab Rides",
        .collect_tip = "Every Regular Cab in Victoria Island takes you to any "
                       "town for free.",
        .date_start = 20261001,
        .date_end = 20291231,
        .rewards = {},
        .quest_ids = {},
        .alarm_info = std::nullopt,
        .condition = std::nullopt,
    },
};

inline constexpr game::event::EventList kEventList{
    .main = "LoneMS Events",
    .max_count = std::nullopt,
    .notify = kEventNotifies,
    .events = kEventInfos,
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_EVENT_LIST_CONFIG_H_
