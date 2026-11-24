#ifndef LONEMS_USER_MIGRATION_USER_SAVE_H_
#define LONEMS_USER_MIGRATION_USER_SAVE_H_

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

#include "user/character_save.h"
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

class UserSave {
 public:
  explicit UserSave(User& user);
  UserSave(const UserSave&) = delete;
  UserSave& operator=(const UserSave&) = delete;
  UserSave(UserSave&&) = delete;
  UserSave& operator=(UserSave&&) = delete;
  ~UserSave() = default;
  // The edit_seq the save covers. Autosave skips the user until each finishes
  [[nodiscard]] uint64_t BeginSave() {
    ++saves_in_flight_;
    return user_.edit_seq();
  }
  void FinishSave(uint64_t edit_seq, bool committed);
  [[nodiscard]] bool save_in_flight() const { return saves_in_flight_ != 0; }
  [[nodiscard]] bool RequestRename(const db::CharacterRename& rename) {
    if (rename_) {
      return false;
    }
    rename_ = rename;
    user_.MarkDirty();
    return true;
  }
  [[nodiscard]] const std::optional<db::CharacterRename>& rename() const {
    return rename_;
  }
  [[nodiscard]] std::chrono::steady_clock::time_point last_snapshot_at() const {
    return last_snapshot_at_;
  }
  // Copies the character and live cooltimes for an online save
  [[nodiscard]] CharacterSnapshot SnapshotCharacterData(
      std::chrono::steady_clock::time_point now);

  [[nodiscard]] std::chrono::steady_clock::time_point&
  mutable_last_snapshot_at() {
    return last_snapshot_at_;
  }

 private:
  User& user_;
  std::optional<db::CharacterRename> rename_;
  uint32_t saves_in_flight_ = 0;
  std::chrono::steady_clock::time_point last_snapshot_at_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_MIGRATION_USER_SAVE_H_
