#ifndef LONEMS_GAME_FIELD_FOLLOW_CHARACTER_H_
#define LONEMS_GAME_FIELD_FOLLOW_CHARACTER_H_

#include <chrono>
#include <cstdint>

namespace lonems::user {
class User;
struct FieldPosition;
}  // namespace lonems::user

namespace lonems::game::field {

enum class FollowPhase : uint8_t {
  kIdle,
  kRequesting,
  kInvited,
  kPassenger,
  kDriver,
  kAwaitingPortal,
};

struct FollowCharacterState {
  FollowPhase phase = FollowPhase::kIdle;
  user::User* peer = nullptr;
  std::chrono::steady_clock::time_point expires;
  uint32_t old_driver_id = 0;
};

// CUserLocal::OnFollowCharacterFailed 0x14AEBC0 clears or displays the result
enum class FollowCharacterFailure : int32_t {
  kReset = -2,
  kUnavailableHere = 1,
  kTargetFollowing = 2,
  kTargetBusy = 3,
  kAlreadyFollowing = 4,
  kDeclined = 5,
  kTooFar = 6,
  kFieldRestricted = 7,
};

// CUser::OnFollowCharacter 0x1416444 selects detach for a zero driver
inline constexpr uint32_t kNoFollowCharacter = 0;

[[nodiscard]] user::FieldPosition FollowCharacterPosition(
    const user::User& driver);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FOLLOW_CHARACTER_H_
