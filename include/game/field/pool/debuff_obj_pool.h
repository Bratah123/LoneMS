#ifndef LONEMS_GAME_FIELD_POOL_DEBUFF_OBJ_POOL_H_
#define LONEMS_GAME_FIELD_POOL_DEBUFF_OBJ_POOL_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "net/packets/field/field_packet.h"

namespace lonems::user {
class User;
}

namespace lonems::wz {
class FieldTemplate;
struct DebuffObjArt;
}  // namespace lonems::wz

namespace lonems::game::field {

class UserPool;

using DebuffObjClock = std::chrono::steady_clock;

struct DebuffObjRequest {
  uint32_t key = 0;
  uint32_t data_type = 0;
  std::string_view tag;
  std::string_view effect;
  net::packets::field::DebuffObjKind kind =
      net::packets::field::DebuffObjKind::kPersistent;
  int32_t duration_ms = 0;
};

struct DebuffObjReport {
  uint32_t character_id = 0;
  DebuffObjClock::time_point at;
};

struct DebuffObjRow {
  uint32_t key = 0;
  uint32_t data_type = 0;
  std::string_view tag;
  const wz::DebuffObjArt* art = nullptr;
  net::packets::field::DebuffObjKind kind =
      net::packets::field::DebuffObjKind::kPersistent;
  DebuffObjClock::time_point on_at;
  DebuffObjClock::time_point ends_at;
  std::vector<DebuffObjReport> reports;
};

class DebuffObjPool {
 public:
  [[nodiscard]] size_t On(std::span<const DebuffObjRequest> requests,
                          const wz::FieldTemplate& field_template,
                          const UserPool& users,
                          DebuffObjClock::time_point now);
  void Off(const UserPool& users);
  void Sweep(const UserPool& users, DebuffObjClock::time_point now);
  [[nodiscard]] bool OnCollision(const user::User& user, uint32_t key,
                                 uint32_t data_type,
                                 const wz::FieldTemplate& field_template,
                                 DebuffObjClock::time_point now);
  void SendEnterField(user::User& user, DebuffObjClock::time_point now) const;
  void RemoveUser(uint32_t character_id);
  void Clear() { rows_.clear(); }
  [[nodiscard]] uint32_t NextKey();
  [[nodiscard]] bool empty() const { return rows_.empty(); }
  [[nodiscard]] std::span<const DebuffObjRow> rows() const { return rows_; }

 private:
  [[nodiscard]] DebuffObjRow* FindRow(uint32_t key, uint32_t data_type);
  [[nodiscard]] static bool IsAtVent(const DebuffObjRow& row,
                                     const wz::FieldTemplate& field_template,
                                     int32_t x, int32_t y);

  std::vector<DebuffObjRow> rows_;
  uint32_t last_key_ = 0;
};

}  // namespace lonems::game::field

#endif
