#ifndef LONEMS_USER_ANTI_MACRO_USER_ANTI_MACRO_H_
#define LONEMS_USER_ANTI_MACRO_USER_ANTI_MACRO_H_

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

#include "game/anti_macro/anti_macro.h"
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

class UserAntiMacro {
 public:
  explicit UserAntiMacro(User& user);
  UserAntiMacro(const UserAntiMacro&) = delete;
  UserAntiMacro& operator=(const UserAntiMacro&) = delete;
  UserAntiMacro(UserAntiMacro&&) = delete;
  UserAntiMacro& operator=(UserAntiMacro&&) = delete;
  ~UserAntiMacro() = default;

  [[nodiscard]] const game::anti_macro::AntiMacro& test() const {
    return anti_macro_;
  }
  // LP 62 mode 7 to this user only. A refusal sends nothing
  [[nodiscard]] game::anti_macro::AntiMacroStartResult StartAntiMacro(
      game::anti_macro::AntiMacroType type, uint32_t requester_id,
      game::anti_macro::AntiMacroGate gate,
      std::chrono::steady_clock::time_point now);
  // Every answer to an open test gets one LP 62 back
  void AnswerAntiMacro(std::string_view text,
                       std::chrono::steady_clock::time_point now);
  // CP 251
  void RefreshAntiMacro();
  // Ends an open test as passed without counting it
  bool CancelAntiMacro();
  // Field tick: a test past its deadline fails and the socket closes
  void UpdateAntiMacro(std::chrono::steady_clock::time_point now);
  // Field::AddUser: the client does not keep an admin dialog
  void ResendAdminAntiMacro(std::chrono::steady_clock::time_point now);
  // A lost socket with a test open counts as a fail, before the save
  void EvadeAntiMacro();
  // A kick or a ban closes the socket without counting the test
  void DropAntiMacro();
  // OnMobKilled: starts an automatic test when the server asks for them
  void CountAntiMacroKills(int32_t count);

 private:
  User& user_;
  // Counts the result, sends mode 8 or 10 and tells the requester
  void EndAntiMacro(game::anti_macro::AntiMacroEnd end);
  // LP 62 mode 7 with a new picture. False when the render failed
  [[nodiscard]] bool SendAntiMacroQuestion();
  game::anti_macro::AntiMacro anti_macro_;
  // Kills left before an automatic test, drawn when it reaches 0
  int32_t anti_macro_kills_left_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_ANTI_MACRO_USER_ANTI_MACRO_H_
