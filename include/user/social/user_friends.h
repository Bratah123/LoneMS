#ifndef LONEMS_USER_SOCIAL_USER_FRIENDS_H_
#define LONEMS_USER_SOCIAL_USER_FRIENDS_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/constants/social/friend_constants.h"
#include "net/packets/wvs_context/black_list_packet.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserFriends {
 public:
  explicit UserFriends(User& user);
  UserFriends(const UserFriends&) = delete;
  UserFriends& operator=(const UserFriends&) = delete;
  UserFriends(UserFriends&&) = delete;
  UserFriends& operator=(UserFriends&&) = delete;
  ~UserFriends() = default;
  // One CP 337 or CP 340 from the budget. False drops it
  [[nodiscard]] bool TryFriendRequest(
      std::chrono::steady_clock::time_point now);
  // CP 337 10. LP 101 43 raises the cap, LP 101 44 refuses it
  [[nodiscard]] bool IncFriendMax() const;

  // CP 480 add before its name lookup. False when LP 333 already refused it
  [[nodiscard]] bool BeginBlackListInsert(std::string_view target_ign);
  // target_ign is the stored spelling. Out of a field it only clears the lock
  void FinishBlackListInsert(net::packets::wvs_context::BlackListResult result,
                             std::string_view target_ign);
  void DeleteBlackList(std::string_view target_ign) const;
  void RefuseBlackListRequest() const;

 private:
  [[nodiscard]] bool IsBlackListed(std::string_view target_ign) const;

  User& user_;
  bool black_list_insert_pending_ = false;
  int64_t friend_request_budget_ = game::constants::kFriendRequestBurst;
  std::chrono::steady_clock::time_point friend_request_refilled_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_SOCIAL_USER_FRIENDS_H_
