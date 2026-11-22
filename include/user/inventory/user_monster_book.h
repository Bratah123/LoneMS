#ifndef LONEMS_USER_INVENTORY_USER_MONSTER_BOOK_H_
#define LONEMS_USER_INVENTORY_USER_MONSTER_BOOK_H_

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

class UserMonsterBook {
 public:
  explicit UserMonsterBook(User& user);
  UserMonsterBook(const UserMonsterBook&) = delete;
  UserMonsterBook& operator=(const UserMonsterBook&) = delete;
  UserMonsterBook(UserMonsterBook&&) = delete;
  UserMonsterBook& operator=(UserMonsterBook&&) = delete;
  ~UserMonsterBook() = default;
  // False when already recorded, which leaves the drop. Unlocks either way
  [[nodiscard]] bool PickUpMonsterCard(int32_t item_id,
                                       bool excl_request_sent = true);
  // A set the client's own check would refuse is dropped silently
  void SelectMonsterBookSet(int32_t set_id,
                            std::chrono::steady_clock::time_point now);
  // Stores the record that stops that tutorial opening again
  void OnMonsterBookTutorialShown(uint32_t mode);
  // Grants every medal the score reaches, LP 138 when one has no slot
  void SyncMonsterBook(std::chrono::steady_clock::time_point now);
  // CP 132's budget. Over it the request is still answered, with an empty list
  [[nodiscard]] bool TakeMonsterBookMobInfoRequest(
      std::chrono::steady_clock::time_point now);
  // Stores a deactivated set as activated, LP 140, false if it cannot be
  [[nodiscard]] bool ActivateMonsterBookSet(int32_t set_id);
  // Without send it only writes memory, which SetField then carries
  void RefreshCodexEquip(bool send);

 private:
  User& user_;
  std::chrono::steady_clock::time_point last_monster_book_request_;
  std::chrono::steady_clock::time_point last_monster_book_mob_info_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_MONSTER_BOOK_H_
