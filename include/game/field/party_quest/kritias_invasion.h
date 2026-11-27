#ifndef LONEMS_GAME_FIELD_PARTY_QUEST_KRITIAS_INVASION_H_
#define LONEMS_GAME_FIELD_PARTY_QUEST_KRITIAS_INVASION_H_

#include <chrono>
#include <cstdint>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

// CP 554 from a member of a running Kritias Invasion. False when refused
[[nodiscard]] bool ApplyInvasionSetting(user::User& user, uint8_t index,
                                        std::string_view text,
                                        FieldClock::time_point now);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_PARTY_QUEST_KRITIAS_INVASION_H_
