#include "game/field/pool/user_pool.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iterator>
#include <span>
#include <tuple>
#include <vector>

#include "game/field/field.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

void UserPool::Insert(user::User& user) {
  FlushBroadcasts();
  users_.push_back(&user);
  const auto new_idx = static_cast<uint32_t>(users_.size() - 1);
  if (!by_id_.empty()) {
    const IdEntry entry{.character_id = user.character_id(), .index = new_idx};
    const auto less = [](const IdEntry& a, const IdEntry& b) {
      return std::tie(a.character_id, a.index) <
             std::tie(b.character_id, b.index);
    };
    const auto pos = std::ranges::lower_bound(by_id_, entry, less);
    by_id_.insert(pos, entry);
  } else if (users_.size() >= kCrowdedThreshold) {
    RebuildIndex();
  }
  last_user_ = &user;
  last_index_ = new_idx;
}

void UserPool::Erase(const user::User& user) noexcept {
  FlushBroadcasts();
  const size_t idx = IndexOf(&user);
  if (idx == users_.size()) {
    return;
  }
  const size_t last = users_.size() - 1;
  const user::User* const moved = users_[last];
  users_[idx] = users_[last];
  users_.pop_back();
  last_user_ = nullptr;
  last_index_ = 0;

  if (!by_id_.empty()) {
    if (users_.size() < kCrowdedKeepThreshold) {
      by_id_.clear();
      return;
    }
    const auto less = [](const IdEntry& a, const IdEntry& b) {
      return std::tie(a.character_id, a.index) <
             std::tie(b.character_id, b.index);
    };
    const IdEntry erased{.character_id = user.character_id(),
                         .index = static_cast<uint32_t>(idx)};
    const auto it_erased = std::ranges::lower_bound(by_id_, erased, less);
    if (it_erased == by_id_.end() ||
        it_erased->character_id != erased.character_id ||
        it_erased->index != erased.index) {
      RebuildIndexInPlace();
      return;
    }
    by_id_.erase(it_erased);
    if (idx != last) {
      const IdEntry old_moved{.character_id = moved->character_id(),
                              .index = static_cast<uint32_t>(last)};
      auto it_moved = std::ranges::lower_bound(by_id_, old_moved, less);
      if (it_moved == by_id_.end() ||
          it_moved->character_id != old_moved.character_id ||
          it_moved->index != old_moved.index) {
        RebuildIndexInPlace();
        return;
      }
      it_moved->index = static_cast<uint32_t>(idx);
      while (it_moved != by_id_.begin()) {
        const auto prev = std::prev(it_moved);
        if (!less(*it_moved, *prev)) {
          break;
        }
        std::iter_swap(prev, it_moved);
        it_moved = prev;
      }
    }
  }
}

user::User* UserPool::Find(const uint32_t character_id) const {
  if (!by_id_.empty()) {
    const auto it =
        std::ranges::lower_bound(by_id_, character_id, {},
                                 &IdEntry::character_id);
    if (it != by_id_.end() && it->character_id == character_id &&
        it->index < users_.size() &&
        users_[it->index]->character_id() == character_id) {
      return users_[it->index];
    }
  }
  const auto found =
      std::ranges::find(users_, character_id, &user::User::character_id);
  return found == users_.end() ? nullptr : *found;
}

size_t UserPool::IndexOf(const user::User* const user) const noexcept {
  if (user == nullptr) {
    return users_.size();
  }
  if (last_user_ == user && last_index_ < users_.size() &&
      users_[last_index_] == user) {
    return last_index_;
  }
  if (!by_id_.empty()) {
    const uint32_t id = user->character_id();
    for (auto it =
             std::ranges::lower_bound(by_id_, id, {}, &IdEntry::character_id);
         it != by_id_.end() && it->character_id == id; ++it) {
      if (it->index < users_.size() && users_[it->index] == user) {
        last_user_ = user;
        last_index_ = it->index;
        return it->index;
      }
    }
  }
  const auto found = std::ranges::find(users_, user);
  if (found == users_.end()) {
    return users_.size();
  }
  const auto index = static_cast<size_t>(found - users_.begin());
  last_user_ = user;
  last_index_ = static_cast<uint32_t>(index);
  return index;
}

void UserPool::RebuildIndex() {
  by_id_.resize(users_.size());
  RebuildIndexInPlace();
}

void UserPool::RebuildIndexInPlace() noexcept {
  by_id_.resize(users_.size());
  for (size_t index = 0; index < users_.size(); ++index) {
    by_id_[index] = IdEntry{.character_id = users_[index]->character_id(),
                            .index = static_cast<uint32_t>(index)};
  }
  std::ranges::sort(by_id_, [](const IdEntry& a, const IdEntry& b) {
    return std::tie(a.character_id, a.index) <
           std::tie(b.character_id, b.index);
  });
}

void UserPool::Broadcast(const net::OutPacket& packet,
                         const user::User* except) const {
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

  const size_t sender_index = IndexOf(except);
  const bool except_in_pool = sender_index != users_.size();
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
  const auto prefix =
      std::bit_cast<std::array<uint8_t, kLengthPrefixSize>>(
          static_cast<uint16_t>(data.size()));
  slab_bytes_.insert(slab_bytes_.end(), prefix.begin(), prefix.end());
  slab_bytes_.insert(slab_bytes_.end(), data.begin(), data.end());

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

  if (!broadcast_registered_ && owner_ != nullptr &&
      owner_->NotePendingBroadcast()) {
    broadcast_registered_ = true;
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
  slab_bytes_.clear();
  if (slab_bytes_.capacity() > kRetainedSlabBytes) {
    std::vector<uint8_t>{}.swap(slab_bytes_);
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
