#ifndef LONEMS_GAME_FIELD_POOL_USER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_USER_POOL_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "util/buffer_pool.h"

namespace lonems::net {
class OutPacket;
}  // namespace lonems::net

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class UserPool;

class BroadcastQueue {
 public:
  BroadcastQueue() = default;
  ~BroadcastQueue() = default;
  BroadcastQueue(const BroadcastQueue&) = delete;
  BroadcastQueue& operator=(const BroadcastQueue&) = delete;
  BroadcastQueue(BroadcastQueue&&) = delete;
  BroadcastQueue& operator=(BroadcastQueue&&) = delete;

  void Flush() noexcept;

 private:
  friend class UserPool;
  void Add(const UserPool& pool) noexcept;
  void Remove(const UserPool& pool) noexcept;

  const UserPool* head_ = nullptr;
};

// Client CUserPool. Users keep their character id as the object id
class UserPool {
 public:
  explicit UserPool(BroadcastQueue* queue = nullptr)
      : broadcast_queue_(queue) {}
  ~UserPool();
  UserPool(const UserPool&) = delete;
  UserPool& operator=(const UserPool&) = delete;
  UserPool(UserPool&&) = delete;
  UserPool& operator=(UserPool&&) = delete;

  void Insert(user::User& user);
  void Erase(const user::User& user) noexcept;
  [[nodiscard]] const user::User* mob_aggro_owner() const {
    return mob_aggro_owner_;
  }
  [[nodiscard]] bool RecordMobKill(uint32_t character_id);

  [[nodiscard]] user::User* Find(uint32_t character_id) const;
  [[nodiscard]] std::span<user::User* const> users() const { return users_; }
  [[nodiscard]] bool empty() const { return users_.empty(); }
  [[nodiscard]] user::User* FirstOther(const user::User& except) const {
    for (user::User* user : users_) {
      if (user != &except) {
        return user;
      }
    }
    return nullptr;
  }

  void Broadcast(const net::OutPacket& packet,
                 const user::User* except = nullptr) const;

  // Flushed every 50 ms and before any Broadcast, Insert or Erase
  void BroadcastCoalesced(const net::OutPacket& packet,
                          const user::User* except = nullptr) const;
  void FlushBroadcasts() const noexcept;
  [[nodiscard]] bool has_pending_broadcasts() const noexcept {
    return !slab_bytes_.empty();
  }

 private:
  friend class BroadcastQueue;
  static constexpr uint32_t kNoCutout = std::numeric_limits<uint32_t>::max();
  static constexpr uint32_t kNoIndexSlot = std::numeric_limits<uint32_t>::max();
  static constexpr size_t kHashIndexThreshold = 16;
  static constexpr size_t kMinHashCapacity = 64;
  static constexpr size_t kLengthPrefixSize = sizeof(uint16_t);
  static constexpr size_t kMaxSlabBytes = size_t{512} * 1024;
  static constexpr size_t kRetainedSlabBytes = size_t{64} * 1024;
  static constexpr size_t kRetainedCutouts = 1024;
  static constexpr size_t kRetainedSenderChains = 512;

  struct IndexSlot {
    uint32_t character_id = 0;
    uint32_t dense = kNoIndexSlot;
  };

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
  void RebuildIndex(size_t capacity);
  void IndexInsert(uint32_t character_id, uint32_t dense);
  void IndexUpdate(uint32_t character_id, uint32_t dense) noexcept;
  void IndexErase(uint32_t character_id) noexcept;

  struct MobAggroScore {
    uint64_t kills = 0;
    uint64_t entry_order = 0;
  };
  std::vector<user::User*> users_;
  std::vector<MobAggroScore> mob_aggro_scores_;
  const user::User* mob_aggro_owner_ = nullptr;
  uint64_t next_entry_order_ = 0;
  std::vector<IndexSlot> by_id_;
  BroadcastQueue* broadcast_queue_ = nullptr;
  mutable const UserPool* previous_pending_ = nullptr;
  mutable const UserPool* next_pending_ = nullptr;
  mutable bool broadcast_pending_ = false;
  mutable util::Buffer slab_bytes_;
  mutable std::vector<Cutout> cutouts_;
  // Indexed like users_, which stays put while the slab holds packets
  mutable std::vector<SenderChain> sender_chains_;
  mutable std::vector<std::span<const uint8_t>> spans_scratch_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_USER_POOL_H_
