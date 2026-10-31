#include "game/field/pool/user_pool.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <span>
#include <unordered_map>
#include <vector>

#include "net/packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

void UserPool::Insert(user::User& user) {
  FlushBroadcasts();
  users_.push_back(&user);
}

void UserPool::Erase(const user::User& user) noexcept {
  FlushBroadcasts();
  const auto found = std::ranges::find(users_, &user);
  if (found != users_.end()) {
    *found = users_.back();
    users_.pop_back();
  }
}

user::User* UserPool::Find(const uint32_t character_id) const {
  const auto found =
      std::ranges::find(users_, character_id, &user::User::character_id);
  return found == users_.end() ? nullptr : *found;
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

  bool except_in_pool = false;
  const user::User* first = nullptr;
  if (except == nullptr) {
    first = users_.front();
  } else if (users_.front() == except) {
    if (users_.size() == 1) {
      return;
    }
    except_in_pool = true;
    first = users_[1];
  } else {
    first = users_.front();
    except_in_pool =
        std::ranges::contains(std::span(users_).subspan(1), except);
  }
  const size_t recipients = users_.size() - (except_in_pool ? 1 : 0);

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
    const auto [it, inserted] =
        sender_chains_.try_emplace(except->character_id(), SenderChain{});
    chain = &it->second;
    extend_tail =
        !inserted && chain->tail != kNoCutout &&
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
    for (user::User* user : users_) {
      if (!has_exclusions) {
        user->socket().SendFramedBatch(whole);
        continue;
      }
      const auto chain_it = sender_chains_.find(user->character_id());
      if (chain_it == sender_chains_.end() ||
          chain_it->second.head == kNoCutout) {
        user->socket().SendFramedBatch(whole);
        continue;
      }
      spans_scratch_.clear();
      size_t cursor = 0;
      for (uint32_t idx = chain_it->second.head; idx != kNoCutout;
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
    if (sender_chains_.bucket_count() > kRetainedSenderBuckets) {
      std::unordered_map<uint32_t, SenderChain>{}.swap(sender_chains_);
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
  spans_scratch_.clear();
  if (spans_scratch_.capacity() > kRetainedCutouts) {
    std::vector<std::span<const uint8_t>>{}.swap(spans_scratch_);
  }
}

}  // namespace lonems::game::field
