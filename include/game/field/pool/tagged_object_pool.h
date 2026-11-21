#ifndef LONEMS_GAME_FIELD_POOL_TAGGED_OBJECT_POOL_H_
#define LONEMS_GAME_FIELD_POOL_TAGGED_OBJECT_POOL_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "wz/field_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class Field;
class UserPool;

// CMapLoadable::OnSetMapTaggedObjectSmoothVisible 0xA51A90 fades over 2 s
inline constexpr std::chrono::milliseconds kTaggedObjectFadeTime{2000};

// A stood-on tag is gone removeTime s later and back regenTime s after that
class TaggedObjectPool {
 public:
  using Clock = std::chrono::steady_clock;

  // The rows of the field's taggedObjRegenInfo that resolved a foothold
  void Init(const wz::FieldTemplate& field_template);

  [[nodiscard]] bool empty() const { return entries_.empty(); }
  // Arms the shown tags users stand on, then runs every due change
  void Update(Field& field, Clock::time_point now);
  // LP 367 and LP 428 for what is hidden now, to a user who enters
  void SendEnterField(const user::User& user) const;
  // False while the tag fades out or is gone. Unknown tags are visible
  [[nodiscard]] bool IsVisible(std::string_view tag) const;

 private:
  enum class Phase : uint8_t {
    kShown,
    // A user stood on it: the fade starts at due
    kArmed,
    // Fading out: the footholds go at due
    kFading,
    // Gone: it returns at due
    kRemoved,
  };

  struct Entry {
    const wz::TaggedObjectRegen* regen = nullptr;
    Phase phase = Phase::kShown;
    Clock::time_point due;
  };

  [[nodiscard]] static bool IsStoodOn(const Entry& entry,
                                      const UserPool& users);
  [[nodiscard]] bool IsFootholdOff(int16_t foothold) const;
  void Advance(Entry& entry, Field& field, Clock::time_point now) const;
  // Applies the entry's footholds to the field and shows them to its users
  void SendFootholds(const Entry& entry, Field& field) const;

  std::vector<Entry> entries_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_TAGGED_OBJECT_POOL_H_
