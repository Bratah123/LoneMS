#include "net/crypto.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

#include "net/client_version.h"

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#include <immintrin.h>
#define LONEMS_HAS_AES_NI 1
#endif

namespace lonems::net {
namespace {

constexpr size_t kBlockSize = 16;
constexpr size_t kRoundKeyCount = 60;
constexpr size_t kFirstSegment = 0x5B0;
constexpr size_t kFirstSegmentLarge = 0x5AC;
constexpr size_t kLargePacket = 0xFF00;
constexpr size_t kSegment = 0x5B4;

constexpr uint8_t GfMul(uint8_t a, uint8_t b) {
  uint8_t product = 0;
  while (b != 0) {
    if ((b & 1) != 0) {
      product ^= a;
    }
    a = static_cast<uint8_t>((a << 1) ^ ((a & 0x80) != 0 ? 0x1B : 0x00));
    b >>= 1;
  }
  return product;
}

constexpr uint8_t Rotl8(const uint8_t value, const int shift) {
  return static_cast<uint8_t>((value << shift) | (value >> (8 - shift)));
}

constexpr uint32_t Rotr32(const uint32_t value, const int shift) {
  return (value >> shift) | (value << (32 - shift));
}

// Log/antilog inversion keeps this inside clang's constexpr step limit
constexpr std::array<uint8_t, 256> MakeSbox() {
  std::array<uint8_t, 256> antilog{};
  std::array<uint8_t, 256> log{};
  uint8_t value = 1;
  for (int i = 0; i < 255; ++i) {
    antilog[i] = value;
    log[value] = static_cast<uint8_t>(i);
    value = GfMul(value, 3);
  }
  std::array<uint8_t, 256> sbox{};
  for (int x = 0; x < 256; ++x) {
    const uint8_t inverse = x == 0 ? uint8_t{0} : antilog[(255 - log[x]) % 255];
    sbox[x] = inverse ^ Rotl8(inverse, 1) ^ Rotl8(inverse, 2) ^
              Rotl8(inverse, 3) ^ Rotl8(inverse, 4) ^ 0x63;
  }
  return sbox;
}

static_assert(MakeSbox()[0x00] == 0x63 && MakeSbox()[0x01] == 0x7C &&
              MakeSbox()[0x53] == 0xED && MakeSbox()[0xFF] == 0x16);

constexpr std::array<uint8_t, 256> kSbox = MakeSbox();

constexpr std::array<uint32_t, 256> MakeTe(const int rotation) {
  std::array<uint32_t, 256> table{};
  for (int x = 0; x < 256; ++x) {
    const uint8_t s = kSbox[x];
    const uint32_t word = (uint32_t{GfMul(s, 2)} << 24) | (uint32_t{s} << 16) |
                          (uint32_t{s} << 8) | uint32_t{GfMul(s, 3)};
    table[x] = rotation == 0 ? word : Rotr32(word, rotation);
  }
  return table;
}

constexpr std::array<uint32_t, 256> kTe0 = MakeTe(0);
constexpr std::array<uint32_t, 256> kTe1 = MakeTe(8);
constexpr std::array<uint32_t, 256> kTe2 = MakeTe(16);
constexpr std::array<uint32_t, 256> kTe3 = MakeTe(24);

constexpr uint32_t SubWord(const uint32_t word) {
  return (uint32_t{kSbox[word >> 24]} << 24) |
         (uint32_t{kSbox[(word >> 16) & 0xFF]} << 16) |
         (uint32_t{kSbox[(word >> 8) & 0xFF]} << 8) |
         uint32_t{kSbox[word & 0xFF]};
}

constexpr std::array<uint32_t, kRoundKeyCount> ExpandKey(
    const std::array<uint8_t, 32>& key) {
  std::array<uint32_t, kRoundKeyCount> words{};
  for (size_t i = 0; i < 8; ++i) {
    words[i] = (uint32_t{key[4 * i]} << 24) | (uint32_t{key[4 * i + 1]} << 16) |
               (uint32_t{key[4 * i + 2]} << 8) | uint32_t{key[4 * i + 3]};
  }
  uint8_t rcon = 0x01;
  for (size_t i = 8; i < kRoundKeyCount; ++i) {
    uint32_t temp = words[i - 1];
    if (i % 8 == 0) {
      temp = SubWord(Rotr32(temp, 24)) ^ (uint32_t{rcon} << 24);
      rcon = GfMul(rcon, 2);
    } else if (i % 8 == 4) {
      temp = SubWord(temp);
    }
    words[i] = words[i - 8] ^ temp;
  }
  return words;
}

constexpr std::array<uint32_t, kRoundKeyCount> kRoundKeys =
    ExpandKey(kAesUserKey);

constexpr std::array<uint8_t, kRoundKeyCount * 4> MakeRoundKeyBytes() {
  std::array<uint8_t, kRoundKeyCount * 4> bytes{};
  for (size_t i = 0; i < kRoundKeyCount; ++i) {
    bytes[4 * i] = static_cast<uint8_t>(kRoundKeys[i] >> 24);
    bytes[4 * i + 1] = static_cast<uint8_t>(kRoundKeys[i] >> 16);
    bytes[4 * i + 2] = static_cast<uint8_t>(kRoundKeys[i] >> 8);
    bytes[4 * i + 3] = static_cast<uint8_t>(kRoundKeys[i]);
  }
  return bytes;
}

alignas(16) constexpr std::array<uint8_t, kRoundKeyCount * 4> kRoundKeyBytes =
    MakeRoundKeyBytes();

inline uint32_t LoadBigEndian(const uint8_t* bytes) {
  return (uint32_t{bytes[0]} << 24) | (uint32_t{bytes[1]} << 16) |
         (uint32_t{bytes[2]} << 8) | uint32_t{bytes[3]};
}

inline void StoreBigEndian(uint8_t* bytes, const uint32_t word) {
  bytes[0] = static_cast<uint8_t>(word >> 24);
  bytes[1] = static_cast<uint8_t>(word >> 16);
  bytes[2] = static_cast<uint8_t>(word >> 8);
  bytes[3] = static_cast<uint8_t>(word);
}

inline uint32_t FinalWord(const uint32_t a, const uint32_t b, const uint32_t c,
                          const uint32_t d, const uint32_t round_key) {
  return ((uint32_t{kSbox[a >> 24]} << 24) |
          (uint32_t{kSbox[(b >> 16) & 0xFF]} << 16) |
          (uint32_t{kSbox[(c >> 8) & 0xFF]} << 8) | uint32_t{kSbox[d & 0xFF]}) ^
         round_key;
}

void EncryptBlockPortable(std::array<uint8_t, kBlockSize>& block) {
  const uint32_t* rk = kRoundKeys.data();
  uint8_t* bytes = block.data();
  uint32_t s0 = LoadBigEndian(bytes) ^ rk[0];
  uint32_t s1 = LoadBigEndian(bytes + 4) ^ rk[1];
  uint32_t s2 = LoadBigEndian(bytes + 8) ^ rk[2];
  uint32_t s3 = LoadBigEndian(bytes + 12) ^ rk[3];
  for (int round = 1; round < 14; ++round) {
    rk += 4;
    const uint32_t t0 = kTe0[s0 >> 24] ^ kTe1[(s1 >> 16) & 0xFF] ^
                        kTe2[(s2 >> 8) & 0xFF] ^ kTe3[s3 & 0xFF] ^ rk[0];
    const uint32_t t1 = kTe0[s1 >> 24] ^ kTe1[(s2 >> 16) & 0xFF] ^
                        kTe2[(s3 >> 8) & 0xFF] ^ kTe3[s0 & 0xFF] ^ rk[1];
    const uint32_t t2 = kTe0[s2 >> 24] ^ kTe1[(s3 >> 16) & 0xFF] ^
                        kTe2[(s0 >> 8) & 0xFF] ^ kTe3[s1 & 0xFF] ^ rk[2];
    const uint32_t t3 = kTe0[s3 >> 24] ^ kTe1[(s0 >> 16) & 0xFF] ^
                        kTe2[(s1 >> 8) & 0xFF] ^ kTe3[s2 & 0xFF] ^ rk[3];
    s0 = t0;
    s1 = t1;
    s2 = t2;
    s3 = t3;
  }
  rk += 4;
  StoreBigEndian(bytes, FinalWord(s0, s1, s2, s3, rk[0]));
  StoreBigEndian(bytes + 4, FinalWord(s1, s2, s3, s0, rk[1]));
  StoreBigEndian(bytes + 8, FinalWord(s2, s3, s0, s1, rk[2]));
  StoreBigEndian(bytes + 12, FinalWord(s3, s0, s1, s2, rk[3]));
}

std::array<uint8_t, kBlockSize> ExpandIv(const Iv& iv) {
  std::array<uint8_t, kBlockSize> block{};
  for (size_t i = 0; i < kBlockSize; i += iv.size()) {
    std::ranges::copy(iv, block.begin() + static_cast<std::ptrdiff_t>(i));
  }
  return block;
}

inline void XorTail(const uint8_t* src, uint8_t* dst, const uint8_t* ks,
                    const size_t rem) {
  size_t pos = 0;
  if ((rem & 8U) != 0) {
    uint64_t p = 0;
    uint64_t k = 0;
    std::memcpy(&p, src + pos, sizeof(p));
    std::memcpy(&k, ks + pos, sizeof(k));
    p ^= k;
    std::memcpy(dst + pos, &p, sizeof(p));
    pos += sizeof(p);
  }
  if ((rem & 4U) != 0) {
    uint32_t p = 0;
    uint32_t k = 0;
    std::memcpy(&p, src + pos, sizeof(p));
    std::memcpy(&k, ks + pos, sizeof(k));
    p ^= k;
    std::memcpy(dst + pos, &p, sizeof(p));
    pos += sizeof(p);
  }
  if ((rem & 2U) != 0) {
    uint16_t p = 0;
    uint16_t k = 0;
    std::memcpy(&p, src + pos, sizeof(p));
    std::memcpy(&k, ks + pos, sizeof(k));
    p ^= k;
    std::memcpy(dst + pos, &p, sizeof(p));
    pos += sizeof(p);
  }
  if ((rem & 1U) != 0) {
    dst[pos] = src[pos] ^ ks[pos];
  }
}

void XorKeystreamPortable(const uint8_t* src, uint8_t* dst, const uint8_t* ks,
                          const size_t size) {
  size_t i = 0;
  for (; i + sizeof(uint64_t) <= size; i += sizeof(uint64_t)) {
    uint64_t p = 0;
    uint64_t k = 0;
    std::memcpy(&p, src + i, sizeof(p));
    std::memcpy(&k, ks + i, sizeof(k));
    p ^= k;
    std::memcpy(dst + i, &p, sizeof(p));
  }
  if (i < size) {
    XorTail(src + i, dst + i, ks + i, size - i);
  }
}

constexpr size_t kMaxSegmentBlocks =
    (kSegment + kBlockSize - 1) / kBlockSize;  // 92 blocks = 1472 bytes

// Wizet restarts OFB from the IV every 0x5B0 (then 0x5B4) bytes
void CryptCopyPortable(const std::span<const uint8_t> src, uint8_t* dst,
                       const Iv& iv) {
  if (src.empty()) {
    return;
  }
  const size_t total = src.size();
  const size_t first_segment =
      total > kLargePacket ? kFirstSegmentLarge : kFirstSegment;
  std::array<uint8_t, kBlockSize> block = ExpandIv(iv);
  if (total <= first_segment) {
    size_t i = 0;
    for (; i + kBlockSize <= total; i += kBlockSize) {
      EncryptBlockPortable(block);
      XorKeystreamPortable(src.data() + i, dst + i, block.data(), kBlockSize);
    }
    if (i < total) {
      EncryptBlockPortable(block);
      XorTail(src.data() + i, dst + i, block.data(), total - i);
    }
    return;
  }

  const size_t max_segment =
      std::max(first_segment, std::min(kSegment, total - first_segment));
  const size_t blocks_needed = (max_segment + kBlockSize - 1) / kBlockSize;
  alignas(8) std::array<uint8_t, kMaxSegmentBlocks * kBlockSize> ks;
  for (size_t b = 0; b < blocks_needed; ++b) {
    EncryptBlockPortable(block);
    std::memcpy(ks.data() + b * kBlockSize, block.data(), kBlockSize);
  }

  size_t segment = first_segment;
  size_t offset = 0;
  while (offset < total) {
    segment = std::min(segment, total - offset);
    XorKeystreamPortable(src.data() + offset, dst + offset, ks.data(), segment);
    offset += segment;
    segment = kSegment;
  }
}

void CryptBatchPortable(const std::span<const AesBatchFrame> frames) {
  for (const AesBatchFrame& frame : frames) {
    CryptCopyPortable({frame.src, frame.length}, frame.dst, frame.iv);
  }
}

#ifdef LONEMS_HAS_AES_NI

__attribute__((target("aes,sse2"))) inline __m128i ExpandIvAesNi(const Iv& iv) {
  int32_t word = 0;
  std::memcpy(&word, iv.data(), sizeof(word));
  return _mm_set1_epi32(word);
}

__attribute__((target("aes,sse2"))) inline void XorKeystreamAesNi(
    const uint8_t* src, uint8_t* dst, const uint8_t* ks, const size_t size) {
  size_t i = 0;
  for (; i + 64 <= size; i += 64) {
    const __m128i p0 =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
    const __m128i p1 =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i + 16));
    const __m128i p2 =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i + 32));
    const __m128i p3 =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i + 48));
    const __m128i k0 =
        _mm_load_si128(reinterpret_cast<const __m128i*>(ks + i));
    const __m128i k1 =
        _mm_load_si128(reinterpret_cast<const __m128i*>(ks + i + 16));
    const __m128i k2 =
        _mm_load_si128(reinterpret_cast<const __m128i*>(ks + i + 32));
    const __m128i k3 =
        _mm_load_si128(reinterpret_cast<const __m128i*>(ks + i + 48));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i),
                     _mm_xor_si128(p0, k0));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 16),
                     _mm_xor_si128(p1, k1));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 32),
                     _mm_xor_si128(p2, k2));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 48),
                     _mm_xor_si128(p3, k3));
  }
  for (; i + kBlockSize <= size; i += kBlockSize) {
    const __m128i p =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
    const __m128i k =
        _mm_load_si128(reinterpret_cast<const __m128i*>(ks + i));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i), _mm_xor_si128(p, k));
  }
  if (i < size) {
    XorTail(src + i, dst + i, ks + i, size - i);
  }
}

__attribute__((target("aes,sse2"))) inline void XorStateTailAesNi(
    const uint8_t* src, uint8_t* dst, const __m128i state, const size_t rem) {
  uint64_t ks = static_cast<uint64_t>(_mm_cvtsi128_si64(state));
  size_t pos = 0;
  if ((rem & 8U) != 0) {
    uint64_t p = 0;
    std::memcpy(&p, src, sizeof(p));
    p ^= ks;
    std::memcpy(dst, &p, sizeof(p));
    pos = 8;
    ks = static_cast<uint64_t>(_mm_cvtsi128_si64(_mm_srli_si128(state, 8)));
  }
  if ((rem & 4U) != 0) {
    uint32_t p = 0;
    std::memcpy(&p, src + pos, sizeof(p));
    p ^= static_cast<uint32_t>(ks);
    std::memcpy(dst + pos, &p, sizeof(p));
    pos += 4;
    ks >>= 32U;
  }
  if ((rem & 2U) != 0) {
    uint16_t p = 0;
    std::memcpy(&p, src + pos, sizeof(p));
    p ^= static_cast<uint16_t>(ks);
    std::memcpy(dst + pos, &p, sizeof(p));
    pos += 2;
    ks >>= 16U;
  }
  if ((rem & 1U) != 0) {
    dst[pos] = src[pos] ^ static_cast<uint8_t>(ks);
  }
}

__attribute__((target("aes,sse2"))) inline __m128i StepOfbMemAesNi(
    __m128i s, const __m128i* keys) {
  s = _mm_xor_si128(s, _mm_load_si128(&keys[0]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[1]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[2]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[3]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[4]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[5]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[6]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[7]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[8]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[9]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[10]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[11]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[12]));
  s = _mm_aesenc_si128(s, _mm_load_si128(&keys[13]));
  return _mm_aesenclast_si128(s, _mm_load_si128(&keys[14]));
}

// Subsequent segments restart OFB from the same IV, so one 1472B keystream
// pass covers the entire packet across arbitrarily many segments. Kept noinline
// so single-segment packets (<= 1456B) run in a zero-stack-frame leaf function.
__attribute__((noinline, target("aes,sse2"))) void CryptCopyMultiSegmentAesNi(
    const uint8_t* in, uint8_t* dst, const size_t total,
    const size_t first_segment, __m128i state) {
  const auto* keys = reinterpret_cast<const __m128i*>(kRoundKeyBytes.data());
  const __m128i k1 = _mm_load_si128(&keys[1]);
  const __m128i k2 = _mm_load_si128(&keys[2]);
  const __m128i k3 = _mm_load_si128(&keys[3]);
  const __m128i k4 = _mm_load_si128(&keys[4]);
  const __m128i k5 = _mm_load_si128(&keys[5]);
  const __m128i k6 = _mm_load_si128(&keys[6]);
  const __m128i k7 = _mm_load_si128(&keys[7]);
  const __m128i k8 = _mm_load_si128(&keys[8]);
  const __m128i k9 = _mm_load_si128(&keys[9]);
  const __m128i k10 = _mm_load_si128(&keys[10]);
  const __m128i k11 = _mm_load_si128(&keys[11]);
  const __m128i k12 = _mm_load_si128(&keys[12]);
  const __m128i k13 = _mm_load_si128(&keys[13]);
  const __m128i k14 = _mm_load_si128(&keys[14]);

  const size_t max_segment =
      std::max(first_segment, std::min(kSegment, total - first_segment));
  const size_t blocks_needed = (max_segment + kBlockSize - 1) / kBlockSize;
  alignas(16) std::array<uint8_t, kMaxSegmentBlocks * kBlockSize> ks;
  for (size_t b = 0; b < blocks_needed; ++b) {
    state = _mm_xor_si128(state, _mm_load_si128(&keys[0]));
    state = _mm_aesenc_si128(state, k1);
    state = _mm_aesenc_si128(state, k2);
    state = _mm_aesenc_si128(state, k3);
    state = _mm_aesenc_si128(state, k4);
    state = _mm_aesenc_si128(state, k5);
    state = _mm_aesenc_si128(state, k6);
    state = _mm_aesenc_si128(state, k7);
    state = _mm_aesenc_si128(state, k8);
    state = _mm_aesenc_si128(state, k9);
    state = _mm_aesenc_si128(state, k10);
    state = _mm_aesenc_si128(state, k11);
    state = _mm_aesenc_si128(state, k12);
    state = _mm_aesenc_si128(state, k13);
    state = _mm_aesenclast_si128(state, k14);
    _mm_store_si128(reinterpret_cast<__m128i*>(ks.data() + b * kBlockSize),
                    state);
  }

  size_t segment = first_segment;
  size_t offset = 0;
  while (offset < total) {
    segment = std::min(segment, total - offset);
    XorKeystreamAesNi(in + offset, dst + offset, ks.data(), segment);
    offset += segment;
    segment = kSegment;
  }
}

__attribute__((target("aes,sse2"))) void CryptCopyAesNi(
    const std::span<const uint8_t> src, uint8_t* dst, const Iv& iv) {
  const size_t total = src.size();
  if (total == 0) {
    return;
  }
  const auto* keys = reinterpret_cast<const __m128i*>(kRoundKeyBytes.data());
  __m128i state = ExpandIvAesNi(iv);
  const uint8_t* in = src.data();

  // Tiny packet fast path (1..3 AES blocks, e.g. 24B movement/ack packets):
  // zero hoisted-register setup, zero stack frame, GPR-direct tail XOR.
  if (total < 64) {
    size_t i = 0;
    for (; i + kBlockSize <= total; i += kBlockSize) {
      state = StepOfbMemAesNi(state, keys);
      const __m128i plain =
          _mm_loadu_si128(reinterpret_cast<const __m128i*>(in + i));
      _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i),
                       _mm_xor_si128(plain, state));
    }
    if (i < total) {
      state = StepOfbMemAesNi(state, keys);
      XorStateTailAesNi(in + i, dst + i, state, total - i);
    }
    return;
  }

  const size_t first_segment =
      total > kLargePacket ? kFirstSegmentLarge : kFirstSegment;
  if (total > first_segment) {
    CryptCopyMultiSegmentAesNi(in, dst, total, first_segment, state);
    return;
  }

  // Medium single-segment packet (64..1456B): hoist k1..k14 into 14 XMM regs,
  // leaving 2 XMM regs free for state + plaintext with zero stack spills.
  const __m128i k1 = _mm_load_si128(&keys[1]);
  const __m128i k2 = _mm_load_si128(&keys[2]);
  const __m128i k3 = _mm_load_si128(&keys[3]);
  const __m128i k4 = _mm_load_si128(&keys[4]);
  const __m128i k5 = _mm_load_si128(&keys[5]);
  const __m128i k6 = _mm_load_si128(&keys[6]);
  const __m128i k7 = _mm_load_si128(&keys[7]);
  const __m128i k8 = _mm_load_si128(&keys[8]);
  const __m128i k9 = _mm_load_si128(&keys[9]);
  const __m128i k10 = _mm_load_si128(&keys[10]);
  const __m128i k11 = _mm_load_si128(&keys[11]);
  const __m128i k12 = _mm_load_si128(&keys[12]);
  const __m128i k13 = _mm_load_si128(&keys[13]);
  const __m128i k14 = _mm_load_si128(&keys[14]);

  const auto step_hoisted = [&](__m128i s)
      __attribute__((always_inline, target("aes,sse2"))) -> __m128i {
    s = _mm_xor_si128(s, _mm_load_si128(&keys[0]));
    s = _mm_aesenc_si128(s, k1);
    s = _mm_aesenc_si128(s, k2);
    s = _mm_aesenc_si128(s, k3);
    s = _mm_aesenc_si128(s, k4);
    s = _mm_aesenc_si128(s, k5);
    s = _mm_aesenc_si128(s, k6);
    s = _mm_aesenc_si128(s, k7);
    s = _mm_aesenc_si128(s, k8);
    s = _mm_aesenc_si128(s, k9);
    s = _mm_aesenc_si128(s, k10);
    s = _mm_aesenc_si128(s, k11);
    s = _mm_aesenc_si128(s, k12);
    s = _mm_aesenc_si128(s, k13);
    return _mm_aesenclast_si128(s, k14);
  };

  size_t i = 0;
  for (; i + kBlockSize <= total; i += kBlockSize) {
    state = step_hoisted(state);
    const __m128i plain =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(in + i));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i),
                     _mm_xor_si128(plain, state));
  }
  if (i < total) {
    state = step_hoisted(state);
    XorStateTailAesNi(in + i, dst + i, state, total - i);
  }
}

struct Block128 {
  __m128i v;
};

template <size_t kLanes>
__attribute__((always_inline, target("aes,sse2"))) inline void
AesEncRoundInterleaved(std::array<Block128, kLanes>& s, const __m128i rk) {
  for (size_t l = 0; l < kLanes; ++l) {
    s[l].v = _mm_aesenc_si128(s[l].v, rk);
  }
}

// Steps kLanes independent OFB chains in parallel so 14-round aesenc latency
// overlaps across packets. Round keys stream from L1 so 8 XMM lanes fit in the
// 16 architectural registers without stack spills.
template <size_t kLanes>
__attribute__((always_inline, target("aes,sse2"))) inline void
StepInterleavedAesNi(std::array<Block128, kLanes>& s, const __m128i* keys) {
  const __m128i k0 = _mm_load_si128(&keys[0]);
  for (size_t l = 0; l < kLanes; ++l) {
    s[l].v = _mm_xor_si128(s[l].v, k0);
  }
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[1]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[2]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[3]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[4]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[5]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[6]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[7]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[8]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[9]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[10]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[11]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[12]));
  AesEncRoundInterleaved<kLanes>(s, _mm_load_si128(&keys[13]));
  const __m128i k14 = _mm_load_si128(&keys[14]);
  for (size_t l = 0; l < kLanes; ++l) {
    s[l].v = _mm_aesenclast_si128(s[l].v, k14);
  }
}

template <size_t kLanes>
__attribute__((noinline, target("aes,sse2"))) void CryptBatchSingleSegAesNi(
    const AesBatchFrame* frames) {
  const auto* keys = reinterpret_cast<const __m128i*>(kRoundKeyBytes.data());
  std::array<Block128, kLanes> s{};
  size_t min_len = frames[0].length;
  size_t max_len = frames[0].length;
  for (size_t l = 0; l < kLanes; ++l) {
    s[l].v = ExpandIvAesNi(frames[l].iv);
    min_len = std::min<size_t>(min_len, frames[l].length);
    max_len = std::max<size_t>(max_len, frames[l].length);
  }

  size_t off = 0;
  for (; off + kBlockSize <= min_len; off += kBlockSize) {
    StepInterleavedAesNi<kLanes>(s, keys);
    for (size_t l = 0; l < kLanes; ++l) {
      const __m128i p = _mm_loadu_si128(
          reinterpret_cast<const __m128i*>(frames[l].src + off));
      _mm_storeu_si128(reinterpret_cast<__m128i*>(frames[l].dst + off),
                       _mm_xor_si128(p, s[l].v));
    }
  }

  for (; off < max_len; off += kBlockSize) {
    StepInterleavedAesNi<kLanes>(s, keys);
    for (size_t l = 0; l < kLanes; ++l) {
      const size_t len = frames[l].length;
      if (off >= len) {
        continue;
      }
      const size_t rem = len - off;
      if (rem >= kBlockSize) {
        const __m128i p = _mm_loadu_si128(
            reinterpret_cast<const __m128i*>(frames[l].src + off));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(frames[l].dst + off),
                         _mm_xor_si128(p, s[l].v));
      } else {
        XorStateTailAesNi(frames[l].src + off, frames[l].dst + off, s[l].v,
                          rem);
      }
    }
  }
}

template <size_t kLanes>
__attribute__((noinline, target("aes,sse2"))) void CryptBatchMultiSegAesNi(
    const AesBatchFrame* frames) {
  const auto* keys = reinterpret_cast<const __m128i*>(kRoundKeyBytes.data());
  std::array<Block128, kLanes> s{};
  std::array<size_t, kLanes> first_segments{};
  size_t max_blocks = 0;
  for (size_t l = 0; l < kLanes; ++l) {
    s[l].v = ExpandIvAesNi(frames[l].iv);
    const size_t total = frames[l].length;
    const size_t first_segment =
        total > kLargePacket ? kFirstSegmentLarge : kFirstSegment;
    first_segments[l] = first_segment;
    const size_t max_segment =
        total <= first_segment
            ? total
            : std::max(first_segment, std::min(kSegment, total - first_segment));
    max_blocks =
        std::max(max_blocks, (max_segment + kBlockSize - 1) / kBlockSize);
  }

  alignas(16) std::array<std::array<uint8_t, kMaxSegmentBlocks * kBlockSize>,
                         kLanes>
      ks;
  for (size_t b = 0; b < max_blocks; ++b) {
    StepInterleavedAesNi<kLanes>(s, keys);
    for (size_t l = 0; l < kLanes; ++l) {
      _mm_store_si128(
          reinterpret_cast<__m128i*>(ks[l].data() + b * kBlockSize), s[l].v);
    }
  }

  for (size_t l = 0; l < kLanes; ++l) {
    const size_t total = frames[l].length;
    size_t segment = first_segments[l];
    size_t offset = 0;
    while (offset < total) {
      segment = std::min(segment, total - offset);
      XorKeystreamAesNi(frames[l].src + offset, frames[l].dst + offset,
                        ks[l].data(), segment);
      offset += segment;
      segment = kSegment;
    }
  }
}

template <size_t kLanes>
__attribute__((always_inline, target("aes,sse2"))) inline void
CryptBatchGroupAesNi(const AesBatchFrame* frames) {
  size_t max_len = 0;
  for (size_t l = 0; l < kLanes; ++l) {
    max_len = std::max<size_t>(max_len, frames[l].length);
  }
  if (max_len == 0) {
    return;
  }
  if (max_len <= kFirstSegment) {
    CryptBatchSingleSegAesNi<kLanes>(frames);
  } else {
    CryptBatchMultiSegAesNi<kLanes>(frames);
  }
}

__attribute__((target("aes,sse2"))) void CryptBatchAesNi(
    const std::span<const AesBatchFrame> frames) {
  const size_t count = frames.size();
  size_t i = 0;
  for (; i + 8 <= count; i += 8) {
    CryptBatchGroupAesNi<8>(frames.data() + i);
  }
  if (i + 4 <= count) {
    CryptBatchGroupAesNi<4>(frames.data() + i);
    i += 4;
  }
  for (; i < count; ++i) {
    const AesBatchFrame& frame = frames[i];
    CryptCopyAesNi({frame.src, frame.length}, frame.dst, frame.iv);
  }
}

bool DetectAesNi() noexcept {
  unsigned int eax = 0;
  unsigned int ebx = 0;
  unsigned int ecx = 0;
  unsigned int edx = 0;
  return __get_cpuid(1, &eax, &ebx, &ecx, &edx) != 0 && (ecx & bit_AES) != 0;
}

#else

void CryptCopyAesNi(const std::span<const uint8_t> src, uint8_t* dst,
                    const Iv& iv) {
  CryptCopyPortable(src, dst, iv);
}

void CryptBatchAesNi(const std::span<const AesBatchFrame> frames) {
  CryptBatchPortable(frames);
}

bool DetectAesNi() noexcept { return false; }

#endif

const bool kUseAesNi = DetectAesNi();

constexpr std::array<uint8_t, 256> kShuffle = {
    0xEC, 0x3F, 0x77, 0xA4, 0x45, 0xD0, 0x71, 0xBF, 0xB7, 0x98, 0x20, 0xFC,
    0x4B, 0xE9, 0xB3, 0xE1, 0x5C, 0x22, 0xF7, 0x0C, 0x44, 0x1B, 0x81, 0xBD,
    0x63, 0x8D, 0xD4, 0xC3, 0xF2, 0x10, 0x19, 0xE0, 0xFB, 0xA1, 0x6E, 0x66,
    0xEA, 0xAE, 0xD6, 0xCE, 0x06, 0x18, 0x4E, 0xEB, 0x78, 0x95, 0xDB, 0xBA,
    0xB6, 0x42, 0x7A, 0x2A, 0x83, 0x0B, 0x54, 0x67, 0x6D, 0xE8, 0x65, 0xE7,
    0x2F, 0x07, 0xF3, 0xAA, 0x27, 0x7B, 0x85, 0xB0, 0x26, 0xFD, 0x8B, 0xA9,
    0xFA, 0xBE, 0xA8, 0xD7, 0xCB, 0xCC, 0x92, 0xDA, 0xF9, 0x93, 0x60, 0x2D,
    0xDD, 0xD2, 0xA2, 0x9B, 0x39, 0x5F, 0x82, 0x21, 0x4C, 0x69, 0xF8, 0x31,
    0x87, 0xEE, 0x8E, 0xAD, 0x8C, 0x6A, 0xBC, 0xB5, 0x6B, 0x59, 0x13, 0xF1,
    0x04, 0x00, 0xF6, 0x5A, 0x35, 0x79, 0x48, 0x8F, 0x15, 0xCD, 0x97, 0x57,
    0x12, 0x3E, 0x37, 0xFF, 0x9D, 0x4F, 0x51, 0xF5, 0xA3, 0x70, 0xBB, 0x14,
    0x75, 0xC2, 0xB8, 0x72, 0xC0, 0xED, 0x7D, 0x68, 0xC9, 0x2E, 0x0D, 0x62,
    0x46, 0x17, 0x11, 0x4D, 0x6C, 0xC4, 0x7E, 0x53, 0xC1, 0x25, 0xC7, 0x9A,
    0x1C, 0x88, 0x58, 0x2C, 0x89, 0xDC, 0x02, 0x64, 0x40, 0x01, 0x5D, 0x38,
    0xA5, 0xE2, 0xAF, 0x55, 0xD5, 0xEF, 0x1A, 0x7C, 0xA7, 0x5B, 0xA6, 0x6F,
    0x86, 0x9F, 0x73, 0xE6, 0x0A, 0xDE, 0x2B, 0x99, 0x4A, 0x47, 0x9C, 0xDF,
    0x09, 0x76, 0x9E, 0x30, 0x0E, 0xE4, 0xB2, 0x94, 0xA0, 0x3B, 0x34, 0x1D,
    0x28, 0x0F, 0x36, 0xE3, 0x23, 0xB4, 0x03, 0xD8, 0x90, 0xC8, 0x3C, 0xFE,
    0x5E, 0x32, 0x24, 0x50, 0x1F, 0x3A, 0x43, 0x8A, 0x96, 0x41, 0x74, 0xAC,
    0x52, 0x33, 0xF0, 0xD9, 0x29, 0x80, 0xB1, 0x16, 0xD3, 0xAB, 0x91, 0xB9,
    0x84, 0x7F, 0x61, 0x1E, 0xCF, 0xC5, 0xD1, 0x56, 0x3D, 0xCA, 0xF4, 0x05,
    0xC6, 0xE5, 0x08, 0x49,
};

}  // namespace

void AesCipher::Crypt(const std::span<uint8_t> data, const Iv& iv) {
  CryptCopy(data, data.data(), iv);
}

void AesCipher::CryptCopy(const std::span<const uint8_t> src, uint8_t* dst,
                          const Iv& iv) {
  if (kUseAesNi) {
    CryptCopyAesNi(src, dst, iv);
  } else {
    CryptCopyPortable(src, dst, iv);
  }
}

void AesCipher::CryptBatch(const std::span<const AesBatchFrame> frames) {
  if (kUseAesNi) {
    CryptBatchAesNi(frames);
  } else {
    CryptBatchPortable(frames);
  }
}

bool AesCipher::UsesAesNi() { return kUseAesNi; }

void IgCipher::InnoHash(Iv& iv) {
  uint8_t k0 = 0xF2;
  uint8_t k1 = 0x53;
  uint8_t k2 = 0x50;
  uint8_t k3 = 0xC6;
  for (const uint8_t input : iv) {
    const uint8_t shuffled = kShuffle[input];
    k0 = static_cast<uint8_t>(k0 + kShuffle[k1] - input);
    k1 = static_cast<uint8_t>(k1 - (k2 ^ shuffled));
    k2 = static_cast<uint8_t>(k2 ^ (kShuffle[k3] + input));
    k3 = static_cast<uint8_t>(k3 - (k0 - shuffled));
    const uint32_t rotated = std::rotl(
        uint32_t{k0} | (uint32_t{k1} << 8) | (uint32_t{k2} << 16) |
            (uint32_t{k3} << 24),
        3);
    k0 = static_cast<uint8_t>(rotated);
    k1 = static_cast<uint8_t>(rotated >> 8);
    k2 = static_cast<uint8_t>(rotated >> 16);
    k3 = static_cast<uint8_t>(rotated >> 24);
  }
  iv = {k0, k1, k2, k3};
}

}  // namespace lonems::net
