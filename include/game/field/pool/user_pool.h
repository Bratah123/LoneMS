#ifndef LONEMS_GAME_FIELD_POOL_USER_POOL_H_
#define LONEMS_GAME_FIELD_POOL_USER_POOL_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class Field;

// Client CUserPool. Users keep their character id as the object id
class UserPool {
 public:
  void SetOwner(Field* owner) noexcept { owner_ = owner; }
  void Insert(user::User& user);
  void Erase(const user::User& user) noexcept;

  [[nodiscard]] user::User* Find(uint32_t character_id) const;
  [[nodiscard]] std::span<user::User* const> users() const { return users_; }
  [[nodiscard]] bool empty() const { return users_.empty(); }

  void Broadcast(const net::OutPacket& packet,
                 const user::User* except = nullptr) const;

  // Flushed every 25 ms and before any Broadcast, Insert or Erase
  void BroadcastCoalesced(const net::OutPacket& packet,
                          const user::User* except = nullptr) const;
  void FlushBroadcasts() const noexcept;
  [[nodiscard]] bool has_pending_broadcasts() const noexcept {
    return !slab_bytes_.empty();
  }
  [[nodiscard]] bool broadcast_registered() const noexcept {
    return broadcast_registered_;
  }
  void ClearBroadcastRegistration() const noexcept {
    broadcast_registered_ = false;
  }

 private:
  static constexpr uint32_t kNoCutout = std::numeric_limits<uint32_t>::max();
  static constexpr size_t kLengthPrefixSize = sizeof(uint16_t);
  static constexpr size_t kMaxSlabBytes = size_t{512} * 1024;
  static constexpr size_t kRetainedSlabBytes = size_t{64} * 1024;
  static constexpr size_t kRetainedCutouts = 1024;
  static constexpr size_t kRetainedSenderChains = 512;
  static constexpr size_t kCrowdedThreshold = 16;
  static constexpr size_t kCrowdedKeepThreshold = 8;

  struct IdEntry {
    uint32_t character_id = 0;
    uint32_t index = 0;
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

  [[nodiscard]] size_t IndexOf(const user::User* user) const noexcept;
  void RebuildIndex();
  void RebuildIndexInPlace() noexcept;
  void ResetSlab() const noexcept;

  std::vector<user::User*> users_;
  // Sorted by (character_id, index), populated only for crowded maps (>= 16)
  std::vector<IdEntry> by_id_;
  Field* owner_ = nullptr;
  mutable const user::User* last_user_ = nullptr;
  mutable uint32_t last_index_ = 0;
  mutable bool broadcast_registered_ = false;
  mutable std::vector<uint8_t> slab_bytes_;
  mutable std::vector<Cutout> cutouts_;
  // Indexed like users_, which stays put while the slab holds packets
  mutable std::vector<SenderChain> sender_chains_;
  mutable std::vector<std::span<const uint8_t>> spans_scratch_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_USER_POOL_H_
