#ifndef LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_EXTRAS_H_
#define LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_EXTRAS_H_

#include <chrono>
#include <cstdint>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// A job Etc/LevelUpIncentiveBT.img info/TargetJob lists
[[nodiscard]] bool IsLevelUpIncentiveJob(int32_t job);
// CP 924 of a target job: the step's gift with LP 726, else LP 727
void ClaimLevelUpPresent(user::User& user, uint16_t step);
// CP 925: flips QuestEx 59300 bEar or bTail, LP 349 to the whole field
void ToggleBeastTamerEarTail(user::User& user, int32_t item_id,
                             std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_BEAST_TAMER_BEAST_TAMER_EXTRAS_H_
