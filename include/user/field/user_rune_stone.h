#ifndef LONEMS_USER_FIELD_USER_RUNE_STONE_H_
#define LONEMS_USER_FIELD_USER_RUNE_STONE_H_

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

#include "game/rune_stone/rune_stone.h"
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

class UserRuneStone {
 public:
  explicit UserRuneStone(User& user);
  UserRuneStone(const UserRuneStone&) = delete;
  UserRuneStone& operator=(const UserRuneStone&) = delete;
  UserRuneStone(UserRuneStone&&) = delete;
  UserRuneStone& operator=(UserRuneStone&&) = delete;
  ~UserRuneStone() = default;
  // Every path answers LP 636, nullopt for a malformed packet
  void OnRuneStoneUseRequest(
      std::optional<game::rune_stone::RuneStoneUseRequest> request,
      std::chrono::steady_clock::time_point now) const;
  // No answer of its own. Only the prompt holder is heard
  void OnRuneStoneSkillRequest(bool success,
                               std::chrono::steady_clock::time_point now);
  // The field freed the prompt at its deadline: LP 703 and the retry lock
  void OnRuneStonePromptExpired(std::chrono::steady_clock::time_point now);
  // The one rune attack LP 702 opened. False when none is open
  [[nodiscard]] bool TakeRuneStoneAttack(
      int32_t skill_id, std::chrono::steady_clock::time_point now);
  [[nodiscard]] const game::rune_stone::RuneStoneUse& rune_stone_use() const {
    return rune_stone_use_;
  }
  // The later of the saved cooldown and the retry lock, zero for none
  [[nodiscard]] std::chrono::milliseconds GetRuneStoneWait(
      std::chrono::steady_clock::time_point now) const;
  // !rune reset: clears the saved cooldown and the retry lock
  void ResetRuneStoneWait();
  // Death in the prompt: the field frees it, LP 703 and LP 570 end
  void CancelRuneStoneUse();
  // The plain resets of User::OnLeaveField
  void OnLeaveField();

 private:
  User& user_;
  [[nodiscard]] game::rune_stone::RuneResultType CheckRuneStoneUse(
      const game::rune_stone::RuneStoneUseRequest& request,
      std::chrono::steady_clock::time_point now) const;
  // Sends LP 977, the buff, the cooldown, and LP 702 for Decay or Destruction
  void LiberateRuneStone(game::rune_stone::RuneStoneType type,
                         std::chrono::steady_clock::time_point now);
  // LP 570 to the field's other users
  void BroadcastRuneStoneAction(bool end) const;
  game::rune_stone::RuneStoneUse rune_stone_use_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_FIELD_USER_RUNE_STONE_H_
