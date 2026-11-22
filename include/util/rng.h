#ifndef LONEMS_UTIL_RNG_H_
#define LONEMS_UTIL_RNG_H_

#include <cstdint>

namespace lonems::util {

// SplitMix64: a small seeded generator, so a roll can be replayed from a seed
class Rng {
 public:
  explicit Rng(const uint64_t seed) : state_(seed) {}

  [[nodiscard]] uint64_t Next() {
    // Steele, Lea and Flood SplitMix64 mixing constants
    state_ += 0x9E37'79B9'7F4A'7C15ULL;
    uint64_t value = state_;
    value = (value ^ (value >> 30U)) * 0xBF58'476D'1CE4'E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D0'49BB'1331'11EBULL;
    return value ^ (value >> 31U);
  }

  // Uniform in [low, high], both inclusive. Precondition: low <= high
  [[nodiscard]] int32_t NextInt(const int32_t low, const int32_t high) {
    const auto span = static_cast<uint64_t>(int64_t{high} - low) + 1;
    return static_cast<int32_t>(low + static_cast<int64_t>(Next() % span));
  }

  // Always draws, so a chance of 0 or of whole still moves the sequence
  [[nodiscard]] bool Roll(const int64_t chance, const int32_t whole) {
    return NextInt(1, whole) <= chance;
  }

  // Draws only for a chance in (0, whole), the other outcomes are certain
  [[nodiscard]] bool RollIfUncertain(const int32_t chance,
                                     const int32_t whole) {
    return chance >= whole || (chance > 0 && NextInt(1, whole) <= chance);
  }

 private:
  uint64_t state_;
};

}  // namespace lonems::util

#endif  // LONEMS_UTIL_RNG_H_
