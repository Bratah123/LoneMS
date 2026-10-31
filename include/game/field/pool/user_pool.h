#ifndef LONEMS_GAME_FIELD_POOL_USER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_USER_POOL_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <unordered_map>
#include <vector>

#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

// Client CUserPool. Users keep their character id as the object id
class UserPool {
 public:
  void Insert(user::User& user);
  void Erase(const user::User& user) noexcept;

  [[nodiscard]] user::User* Find(uint32_t character_id) const;
  [[nodiscard]] std::span<user::User* const> users() const { return users_; }
  [[nodiscard]] bool empty() const { return users_.empty(); }

  void Broadcast(const net::OutPacket& packet,
                 const user::User* except = nullptr) const;

  // Queues packet into the field's coalescing slab, flushed on sub-ticks and
  // before any immediate Broadcast / Insert / Erase causality barrier.
  void BroadcastCoalesced(const net::OutPacket& packet,
                          const user::User* except = nullptr) const;
  void FlushBroadcasts() const noexcept;
  [[nodiscard]] bool has_pending_broadcasts() const noexcept {
    return !slab_bytes_.empty();
  }

 private:
  static constexpr uint32_t kNoCutout = std::numeric_limits<uint32_t>::max();
  static constexpr size_t kLengthPrefixSize = sizeof(uint16_t);
  static constexpr size_t kMaxSlabBytes = size_t{512} * 1024;
  static constexpr size_t kRetainedSlabBytes = size_t{64} * 1024;
  static constexpr size_t kRetainedCutouts = 1024;
  static constexpr size_t kRetainedSenderBuckets = 512;

  struct Cutout {
    uint32_t offset = 0;
    uint32_t framed_len = 0;
    uint32_t next_idx = kNoCutout;
  };

  struct SenderChain {
    uint32_t head = kNoCutout;
    uint32_t tail = kNoCutout;
  };

  void ResetSlab() const noexcept;

  std::vector<user::User*> users_;
  mutable std::vector<uint8_t> slab_bytes_;
  mutable std::vector<Cutout> cutouts_;
  mutable std::unordered_map<uint32_t, SenderChain> sender_chains_;
  mutable std::vector<std::span<const uint8_t>> spans_scratch_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_USER_POOL_H_
