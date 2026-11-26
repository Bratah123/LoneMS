#include "game/field/pool/user_pool.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <span>
#include <vector>

#include "net/packet.h"
#include "server/server_settings.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

void BroadcastQueue::Add(const UserPool& pool) noexcept {
  if (pool.broadcast_pending_) {
    return;
  }
  pool.next_pending_ = head_;
  if (head_ != nullptr) {
    head_->previous_pending_ = &pool;
  }
  head_ = &pool;
  pool.broadcast_pending_ = true;
}

void BroadcastQueue::Remove(const UserPool& pool) noexcept {
  if (!pool.broadcast_pending_) {
    return;
  }
  if (pool.previous_pending_ != nullptr) {
    pool.previous_pending_->next_pending_ = pool.next_pending_;
  } else {
    head_ = pool.next_pending_;
  }
  if (pool.next_pending_ != nullptr) {
    pool.next_pending_->previous_pending_ = pool.previous_pending_;
  }
  pool.previous_pending_ = nullptr;
  pool.next_pending_ = nullptr;
  pool.broadcast_pending_ = false;
}

void BroadcastQueue::Flush() noexcept {
  while (head_ != nullptr) {
    const UserPool& pool = *head_;
    Remove(pool);
    pool.FlushBroadcasts();
  }
}

namespace {

[[nodiscard]] size_t HashCharacterId(const uint32_t id, const size_t mask) {
  constexpr uint32_t kMix = 0x45D9F3BU;
  uint32_t x = id;
  x = ((x >> 16U) ^ x) * kMix;
  x = ((x >> 16U) ^ x) * kMix;
  x = (x >> 16U) ^ x;
  return static_cast<size_t>(x) & mask;
}

}  // namespace

UserPool::~UserPool() {
  for (user::User* user : users_) {
    user->set_user_pool_index(user::kNoUserPoolIndex);
  }
  if (broadcast_queue_ != nullptr) {
    broadcast_queue_->Remove(*this);
  }
}

void UserPool::RebuildIndex(const size_t capacity) {
  by_id_.assign(capacity, IndexSlot{});
  for (uint32_t dense = 0; dense < users_.size(); ++dense) {
    IndexInsert(users_[dense]->character_id(), dense);
  }
}

void UserPool::IndexInsert(const uint32_t character_id, const uint32_t dense) {
  const size_t mask = by_id_.size() - 1;
  size_t slot = HashCharacterId(character_id, mask);
  while (by_id_[slot].dense != kNoIndexSlot) {
    slot = (slot + 1) & mask;
  }
  by_id_[slot] = IndexSlot{.character_id = character_id, .dense = dense};
}

void UserPool::IndexUpdate(const uint32_t character_id,
                           const uint32_t dense) noexcept {
  const size_t mask = by_id_.size() - 1;
  size_t slot = HashCharacterId(character_id, mask);
  while (by_id_[slot].dense != kNoIndexSlot) {
    if (by_id_[slot].character_id == character_id) {
      by_id_[slot].dense = dense;
      return;
    }
    slot = (slot + 1) & mask;
  }
}

void UserPool::IndexErase(const uint32_t character_id) noexcept {
  const size_t mask = by_id_.size() - 1;
  size_t slot = HashCharacterId(character_id, mask);
  while (by_id_[slot].dense != kNoIndexSlot &&
         by_id_[slot].character_id != character_id) {
    slot = (slot + 1) & mask;
  }
  if (by_id_[slot].dense == kNoIndexSlot) {
    return;
  }
  size_t hole = slot;
  size_t next = (hole + 1) & mask;
  while (by_id_[next].dense != kNoIndexSlot) {
    const size_t natural = HashCharacterId(by_id_[next].character_id, mask);
    if (((next - natural) & mask) >= ((next - hole) & mask)) {
      by_id_[hole] = by_id_[next];
      hole = next;
    }
    next = (next + 1) & mask;
  }
  by_id_[hole] = IndexSlot{};
}

void UserPool::Insert(user::User& user) {
  FlushBroadcasts();
  const auto dense = static_cast<uint32_t>(users_.size());
  user.set_user_pool_index(dense);
  users_.push_back(&user);
  if (server::GetServerSettings().mob_aggro) {
    mob_aggro_scores_.push_back({.entry_order = next_entry_order_++});
    if (mob_aggro_owner_ == nullptr) {
      mob_aggro_owner_ = &user;
    }
  }
  if (!by_id_.empty()) {
    if (users_.size() * 2 > by_id_.size()) {
      RebuildIndex(by_id_.size() * 2);
    } else {
      IndexInsert(user.character_id(), dense);
    }
  } else if (users_.size() > kHashIndexThreshold) {
    RebuildIndex(kMinHashCapacity);
  }
}

void UserPool::Erase(const user::User& user) noexcept {
  FlushBroadcasts();
  size_t idx = users_.size();
  if (const uint32_t hinted = user.user_pool_index();
      hinted < users_.size() && users_[hinted] == &user) {
    idx = hinted;
  } else if (const auto found = std::ranges::find(users_, &user);
             found != users_.end()) {
    idx = static_cast<size_t>(found - users_.begin());
  }
  if (idx >= users_.size()) {
    return;
  }
  const uint32_t erased_id = user.character_id();
  users_[idx]->set_user_pool_index(user::kNoUserPoolIndex);
  const size_t last = users_.size() - 1;
  if (idx != last) {
    user::User* moved = users_[last];
    users_[idx] = moved;
    moved->set_user_pool_index(static_cast<uint32_t>(idx));
    if (!by_id_.empty()) {
      IndexUpdate(moved->character_id(), static_cast<uint32_t>(idx));
    }
  }
  users_.pop_back();
  if (mob_aggro_owner_ != nullptr) {
    mob_aggro_scores_[idx] = mob_aggro_scores_.back();
    mob_aggro_scores_.pop_back();
    if (mob_aggro_owner_ == &user) {
      const auto best = std::ranges::max_element(
          mob_aggro_scores_,
          [](const MobAggroScore& left, const MobAggroScore& right) {
            return left.kills < right.kills ||
                   (left.kills == right.kills &&
                    left.entry_order > right.entry_order);
          });
      mob_aggro_owner_ =
          users_.empty()
              ? nullptr
              : users_[static_cast<size_t>(best - mob_aggro_scores_.begin())];
    }
  }
  if (!by_id_.empty()) {
    if (users_.empty()) {
      by_id_.clear();
    } else {
      IndexErase(erased_id);
    }
  }
}

bool UserPool::RecordMobKill(const uint32_t character_id) {
  if (mob_aggro_owner_ == nullptr) {
    return false;
  }
  const user::User* killer = Find(character_id);
  if (killer == nullptr) {
    return false;
  }
  const uint64_t kills = ++mob_aggro_scores_[killer->user_pool_index()].kills;
  if (kills <= mob_aggro_scores_[mob_aggro_owner_->user_pool_index()].kills) {
    return false;
  }
  mob_aggro_owner_ = killer;
  return true;
}

user::User* UserPool::Find(const uint32_t character_id) const {
  if (!by_id_.empty()) {
    const size_t mask = by_id_.size() - 1;
    size_t slot = HashCharacterId(character_id, mask);
    while (by_id_[slot].dense != kNoIndexSlot) {
      if (by_id_[slot].character_id == character_id) {
        return users_[by_id_[slot].dense];
      }
      slot = (slot + 1) & mask;
    }
    return nullptr;
  }
  const auto found =
      std::ranges::find(users_, character_id, &user::User::character_id);
  return found == users_.end() ? nullptr : *found;
}

void UserPool::Broadcast(const net::OutPacket& packet,
                         const user::User* except) const {
  if (!slab_bytes_.empty() && packet.known_opcode() &&
      packet.size() <= net::kMaxPacketSize &&
      slab_bytes_.size() + kLengthPrefixSize + packet.size() <= kMaxSlabBytes) {
    BroadcastCoalesced(packet, except);
    FlushBroadcasts();
    return;
  }
  FlushBroadcasts();
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (user::User* user : users_) {
    if (user != except) {
      user->socket().SendBroadcastPacket(packet);
      first = first == nullptr ? user : first;
      ++recipients;
    }
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

void UserPool::BroadcastCoalesced(const net::OutPacket& packet,
                                  const user::User* except) const {
  if (!packet.known_opcode()) {
    util::LogError(
        "[UserPool] Dropped a coalesced broadcast: its opcode::Server is still "
        "a placeholder.");
    return;
  }
  const std::span<const uint8_t> data = packet.data();
  if (data.size() > net::kMaxPacketSize) {
    util::LogError(
        "[UserPool] Dropped a {} byte coalesced broadcast: over the 16-bit "
        "length limit.",
        data.size());
    return;
  }
  if (users_.empty()) {
    return;
  }

  size_t sender_index = users_.size();
  if (except != nullptr) {
    if (const uint32_t hinted = except->user_pool_index();
        hinted < users_.size() && users_[hinted] == except) {
      sender_index = hinted;
    }
  }
  const bool except_in_pool = sender_index < users_.size();
  const size_t recipients = users_.size() - (except_in_pool ? 1 : 0);
  if (recipients == 0) {
    return;
  }
  const user::User* first =
      users_.front() != except ? users_.front() : users_[1];

  const size_t framed_size = kLengthPrefixSize + data.size();
  if (slab_bytes_.size() + framed_size > kMaxSlabBytes ||
      cutouts_.size() == kNoCutout) {
    FlushBroadcasts();
  }

  const auto offset = static_cast<uint32_t>(slab_bytes_.size());
  const auto framed_len = static_cast<uint32_t>(framed_size);
  SenderChain* chain = nullptr;
  bool extend_tail = false;
  if (except_in_pool) {
    if (sender_chains_.empty()) {
      sender_chains_.resize(users_.size());
    }
    chain = &sender_chains_[sender_index];
    extend_tail =
        chain->tail != kNoCutout &&
        cutouts_[chain->tail].offset + cutouts_[chain->tail].framed_len ==
            offset;
    if (!extend_tail && cutouts_.size() == cutouts_.capacity()) {
      constexpr size_t kInitialCutoutCapacity = 16;
      cutouts_.reserve(
          std::max(cutouts_.capacity() * 2, kInitialCutoutCapacity));
    }
  }

  if (slab_bytes_.size() + framed_size > slab_bytes_.capacity()) {
    constexpr size_t kInitialSlabCapacity = 1024;
    slab_bytes_.reserve(std::min(
        kMaxSlabBytes,
        std::max({slab_bytes_.capacity() * 2, slab_bytes_.size() + framed_size,
                  kInitialSlabCapacity})));
  }
  slab_bytes_.resize(offset + framed_size);
  const auto length = static_cast<uint16_t>(data.size());
  std::memcpy(slab_bytes_.data() + offset, &length, kLengthPrefixSize);
  if (!data.empty()) {
    std::memcpy(slab_bytes_.data() + offset + kLengthPrefixSize, data.data(),
                data.size());
  }

  if (chain != nullptr) {
    if (extend_tail) {
      cutouts_[chain->tail].framed_len += framed_len;
    } else {
      const auto idx = static_cast<uint32_t>(cutouts_.size());
      cutouts_.push_back(Cutout{
          .offset = offset, .framed_len = framed_len, .next_idx = kNoCutout});
      if (chain->tail != kNoCutout) {
        cutouts_[chain->tail].next_idx = idx;
      } else {
        chain->head = idx;
      }
      chain->tail = idx;
    }
  }

  if (broadcast_queue_ != nullptr) {
    broadcast_queue_->Add(*this);
  }
  first->socket().LogBroadcast(packet, recipients);
}

void UserPool::FlushBroadcasts() const noexcept {
  if (slab_bytes_.empty()) {
    return;
  }
  try {
    const std::span<const uint8_t> slab(slab_bytes_);
    const std::array<std::span<const uint8_t>, 1> whole{slab};
    const bool has_exclusions = !sender_chains_.empty();
    for (size_t index = 0; index < users_.size(); ++index) {
      user::User* user = users_[index];
      if (!has_exclusions || sender_chains_[index].head == kNoCutout) {
        user->socket().SendFramedBatch(whole);
        continue;
      }
      spans_scratch_.clear();
      size_t cursor = 0;
      for (uint32_t idx = sender_chains_[index].head; idx != kNoCutout;
           idx = cutouts_[idx].next_idx) {
        const Cutout& cutout = cutouts_[idx];
        if (cutout.offset > cursor) {
          spans_scratch_.push_back(
              slab.subspan(cursor, cutout.offset - cursor));
        }
        cursor = static_cast<size_t>(cutout.offset) + cutout.framed_len;
      }
      if (cursor < slab.size()) {
        spans_scratch_.push_back(slab.subspan(cursor));
      }
      if (!spans_scratch_.empty()) {
        user->socket().SendFramedBatch(spans_scratch_);
      }
    }
  } catch (const std::exception& exception) {
    try {
      util::LogError("[UserPool] Flushing coalesced broadcasts threw: {}",
                     exception.what());
    } catch (...) {
      ResetSlab();
      return;
    }
  } catch (...) {
    try {
      util::WriteLogLine(
          util::LogLevel::kError,
          "[UserPool] Flushing coalesced broadcasts threw an unknown "
          "exception.");
    } catch (...) {
      ResetSlab();
      return;
    }
  }
  ResetSlab();
}

void UserPool::ResetSlab() const noexcept {
  if (broadcast_queue_ != nullptr) {
    broadcast_queue_->Remove(*this);
  }
  slab_bytes_.clear();
  if (slab_bytes_.capacity() > kRetainedSlabBytes) {
    util::Buffer{}.swap(slab_bytes_);
  }
  cutouts_.clear();
  if (cutouts_.capacity() > kRetainedCutouts) {
    std::vector<Cutout>{}.swap(cutouts_);
  }
  sender_chains_.clear();
  if (sender_chains_.capacity() > kRetainedSenderChains) {
    std::vector<SenderChain>{}.swap(sender_chains_);
  }
  spans_scratch_.clear();
  if (spans_scratch_.capacity() > kRetainedCutouts) {
    std::vector<std::span<const uint8_t>>{}.swap(spans_scratch_);
  }
}

}  // namespace lonems::game::field
