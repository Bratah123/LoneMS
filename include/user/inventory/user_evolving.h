#ifndef LONEMS_USER_INVENTORY_USER_EVOLVING_H_
#define LONEMS_USER_INVENTORY_USER_EVOLVING_H_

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

#include "game/evolving/evolving_system.h"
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

class UserEvolving {
 public:
  explicit UserEvolving(User& user);
  UserEvolving(const UserEvolving&) = delete;
  UserEvolving& operator=(const UserEvolving&) = delete;
  UserEvolving(UserEvolving&&) = delete;
  UserEvolving& operator=(UserEvolving&&) = delete;
  ~UserEvolving() = default;

  [[nodiscard]] int32_t CoreCount(int32_t id) const;
  [[nodiscard]] bool HasCircuitCore(int32_t id) const;
  [[nodiscard]] bool CanGainCore(int32_t id, int32_t count) const;
  [[nodiscard]] bool GainCore(int32_t id, int32_t count);
  [[nodiscard]] bool RemoveCore(int32_t id, int32_t count);
  [[nodiscard]] bool ConsumeCircuitCores(
      const game::evolving::Circuit& circuit);
  void MoveCore(game::evolving::CoreSlot src, game::evolving::CoreSlot dst);
  void SortCores();
  void ThrowCore(game::evolving::CoreSlot src, uint32_t count);

 private:
  User& user_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_EVOLVING_H_
