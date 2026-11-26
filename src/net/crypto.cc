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
constexpr size_t kKeystreamBlocks = (kSegment + kBlockSize - 1) / kBlockSize;
constexpr size_t kKeystreamBytes = kKeystreamBlocks * kBlockSize;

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

void XorBytesPortable(uint8_t* dst, const uint8_t* src, const uint8_t* key,
                      const size_t length) {
  size_t i = 0;
  for (; i + sizeof(uint64_t) <= length; i += sizeof(uint64_t)) {
    uint64_t input = 0;
    uint64_t mask = 0;
    std::memcpy(&input, src + i, sizeof(input));
    std::memcpy(&mask, key + i, sizeof(mask));
    const uint64_t output = input ^ mask;
    std::memcpy(dst + i, &output, sizeof(output));
  }
  for (; i < length; ++i) {
    dst[i] = static_cast<uint8_t>(src[i] ^ key[i]);
  }
}

// Wizet restarts OFB from the IV every 0x5B0 (then 0x5B4) bytes
void CryptCopyPortable(const std::span<uint8_t> dst,
                       const std::span<const uint8_t> src, const Iv& iv) {
  const size_t size = src.size();
  if (size == 0) {
    return;
  }
  const size_t first_segment =
      size > kLargePacket ? kFirstSegmentLarge : kFirstSegment;
  if (size <= first_segment) {
    std::array<uint8_t, kBlockSize> block = ExpandIv(iv);
    for (size_t offset = 0; offset < size; offset += kBlockSize) {
      EncryptBlockPortable(block);
      const size_t chunk = std::min(kBlockSize, size - offset);
      XorBytesPortable(dst.data() + offset, src.data() + offset, block.data(),
                       chunk);
    }
    return;
  }
  const size_t needed =
      std::max(first_segment, std::min(kSegment, size - first_segment));
  alignas(8) std::array<uint8_t, kKeystreamBytes> keystream{};
  std::array<uint8_t, kBlockSize> block = ExpandIv(iv);
  for (size_t offset = 0; offset < needed; offset += kBlockSize) {
    EncryptBlockPortable(block);
    std::memcpy(keystream.data() + offset, block.data(), kBlockSize);
  }
  size_t segment = first_segment;
  size_t offset = 0;
  while (offset < size) {
    const size_t chunk = std::min(segment, size - offset);
    XorBytesPortable(dst.data() + offset, src.data() + offset, keystream.data(),
                     chunk);
    offset += chunk;
    segment = kSegment;
  }
}

#ifdef LONEMS_HAS_AES_NI

__attribute__((target("aes,sse2"))) inline __m128i AesEncryptBlock(
    __m128i state, const __m128i* keys) {
  state = _mm_xor_si128(state, _mm_load_si128(&keys[0]));
  for (int round = 1; round < 14; ++round) {
    state = _mm_aesenc_si128(state, _mm_load_si128(&keys[round]));
  }
  return _mm_aesenclast_si128(state, _mm_load_si128(&keys[14]));
}

__attribute__((target("aes,sse2"))) void XorBytesAesNi(uint8_t* dst,
                                                       const uint8_t* src,
                                                       const uint8_t* key,
                                                       const size_t length) {
  size_t i = 0;
  for (; i + kBlockSize <= length; i += kBlockSize) {
    const __m128i plain =
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
    const __m128i mask =
        _mm_load_si128(reinterpret_cast<const __m128i*>(key + i));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i),
                     _mm_xor_si128(plain, mask));
  }
  for (; i < length; ++i) {
    dst[i] = static_cast<uint8_t>(src[i] ^ key[i]);
  }
}

__attribute__((target("aes,sse2"))) void CryptCopyAesNi(
    const std::span<uint8_t> dst, const std::span<const uint8_t> src,
    const Iv& iv) {
  const size_t size = src.size();
  if (size == 0) {
    return;
  }
  const auto* keys = reinterpret_cast<const __m128i*>(kRoundKeyBytes.data());
  const std::array<uint8_t, kBlockSize> expanded = ExpandIv(iv);
  __m128i state =
      _mm_loadu_si128(reinterpret_cast<const __m128i*>(expanded.data()));
  const size_t first_segment =
      size > kLargePacket ? kFirstSegmentLarge : kFirstSegment;
  if (size <= first_segment) {
    size_t i = 0;
    while (i < size) {
      state = AesEncryptBlock(state, keys);
      const size_t chunk = std::min(kBlockSize, size - i);
      if (chunk == kBlockSize) {
        const __m128i plain =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(src.data() + i));
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst.data() + i),
                         _mm_xor_si128(plain, state));
      } else {
        alignas(16) std::array<uint8_t, kBlockSize> tail;
        _mm_store_si128(reinterpret_cast<__m128i*>(tail.data()), state);
        for (size_t j = 0; j < chunk; ++j) {
          dst[i + j] = static_cast<uint8_t>(src[i + j] ^ tail[j]);
        }
      }
      i += chunk;
    }
    return;
  }
  const size_t needed =
      std::max(first_segment, std::min(kSegment, size - first_segment));
  alignas(16) std::array<uint8_t, kKeystreamBytes> keystream;
  for (size_t offset = 0; offset < needed; offset += kBlockSize) {
    state = AesEncryptBlock(state, keys);
    _mm_store_si128(reinterpret_cast<__m128i*>(keystream.data() + offset),
                    state);
  }
  size_t segment = first_segment;
  size_t offset = 0;
  while (offset < size) {
    const size_t chunk = std::min(segment, size - offset);
    XorBytesAesNi(dst.data() + offset, src.data() + offset, keystream.data(),
                  chunk);
    offset += chunk;
    segment = kSegment;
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

void CryptCopyAesNi(const std::span<uint8_t> dst,
                    const std::span<const uint8_t> src, const Iv& iv) {
  CryptCopyPortable(dst, src, iv);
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
  CryptCopy(data, data, iv);
}

void AesCipher::CryptCopy(const std::span<uint8_t> dst,
                          const std::span<const uint8_t> src, const Iv& iv) {
  if (kUseAesNi) {
    CryptCopyAesNi(dst, src, iv);
  } else {
    CryptCopyPortable(dst, src, iv);
  }
}

bool AesCipher::UsesAesNi() { return kUseAesNi; }

void IgCipher::InnoHash(Iv& iv) {
  std::array<uint8_t, 4> key = {0xF2, 0x53, 0x50, 0xC6};
  for (const uint8_t input : iv) {
    key[0] = static_cast<uint8_t>(key[0] + kShuffle[key[1]] - input);
    key[1] = static_cast<uint8_t>(key[1] - (key[2] ^ kShuffle[input]));
    key[2] = static_cast<uint8_t>(key[2] ^ (kShuffle[key[3]] + input));
    key[3] = static_cast<uint8_t>(key[3] - (key[0] - kShuffle[input]));
    const uint32_t packed = uint32_t{key[0]} | (uint32_t{key[1]} << 8) |
                            (uint32_t{key[2]} << 16) | (uint32_t{key[3]} << 24);
    const uint32_t rotated = std::rotl(packed, 3);
    key[0] = static_cast<uint8_t>(rotated);
    key[1] = static_cast<uint8_t>(rotated >> 8);
    key[2] = static_cast<uint8_t>(rotated >> 16);
    key[3] = static_cast<uint8_t>(rotated >> 24);
  }
  iv = key;
}

}  // namespace lonems::net
