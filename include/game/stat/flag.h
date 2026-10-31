#ifndef LONEMS_GAME_STAT_FLAG_H_
#define LONEMS_GAME_STAT_FLAG_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"

namespace lonems::game::stat {

// CFlag::SetBitNumber 0x403D00: bit n is word n >> 5, mask 1 << (31 - n % 32)
template <typename Stat, size_t kBits>
class Flag {
 public:
  static_assert(kBits % 32 == 0);
  static constexpr size_t kWordCount = kBits / 32;

  constexpr void Set(const Stat stat) {
    if (Index(stat) < kBits) {
      Word(stat) |= Mask(stat);
    }
  }
  constexpr void Reset(const Stat stat) {
    if (Index(stat) < kBits) {
      Word(stat) &= ~Mask(stat);
    }
  }
  constexpr void Clear() { words_.fill(0); }

  [[nodiscard]] constexpr bool Test(const Stat stat) const {
    const size_t index = Index(stat);
    if (index >= kBits) {
      return false;
    }
    const uint32_t bits = words_[index >> 5] & Mask(stat);
    return bits != 0;
  }

  [[nodiscard]] constexpr bool Intersects(const Flag& other) const {
    for (size_t i = 0; i < kWordCount; ++i) {
      if ((words_[i] & other.words_[i]) != 0) {
        return true;
      }
    }
    return false;
  }

  [[nodiscard]] constexpr bool IsEmpty() const {
    return std::ranges::all_of(words_,
                               [](const uint32_t word) { return word == 0; });
  }

  constexpr Flag& operator|=(const Flag& other) {
    for (size_t i = 0; i < kWordCount; ++i) {
      words_[i] |= other.words_[i];
    }
    return *this;
  }

  constexpr Flag& operator&=(const Flag& other) {
    for (size_t i = 0; i < kWordCount; ++i) {
      words_[i] &= other.words_[i];
    }
    return *this;
  }

  [[nodiscard]] constexpr bool operator==(const Flag&) const = default;

  void Encode(net::OutPacket& packet) const {
    for (const uint32_t word : words_) {
      packet.Encode4(word);
    }
  }

  void Decode(net::InPacket& packet) {
    for (uint32_t& word : words_) {
      word = packet.Decode4();
    }
  }

 private:
  [[nodiscard]] static constexpr size_t Index(const Stat stat) {
    return static_cast<size_t>(stat);
  }

  [[nodiscard]] static constexpr uint32_t Mask(const Stat stat) {
    const size_t shift = 31 - Index(stat) % 32;
    return uint32_t{1} << shift;
  }

  [[nodiscard]] constexpr uint32_t& Word(const Stat stat) {
    return words_[Index(stat) >> 5];
  }

  std::array<uint32_t, kWordCount> words_{};
};

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_FLAG_H_
