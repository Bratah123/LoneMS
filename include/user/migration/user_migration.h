#ifndef LONEMS_USER_MIGRATION_USER_MIGRATION_H_
#define LONEMS_USER_MIGRATION_USER_MIGRATION_H_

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

class UserMigration {
 public:
  explicit UserMigration(User& user);
  UserMigration(const UserMigration&) = delete;
  UserMigration& operator=(const UserMigration&) = delete;
  UserMigration(UserMigration&&) = delete;
  UserMigration& operator=(UserMigration&&) = delete;
  ~UserMigration() = default;
  // CField::SendTransferChannelRequest 0x78F580 gate. True takes the slot
  [[nodiscard]] bool TryTransferChannelRequest(
      std::chrono::steady_clock::time_point now);

 private:
  User& user_;
  std::chrono::steady_clock::time_point last_transfer_channel_request_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_MIGRATION_USER_MIGRATION_H_
