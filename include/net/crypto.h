#ifndef LONEMS_NET_CRYPTO_H_
#define LONEMS_NET_CRYPTO_H_

#include <array>
#include <cstdint>
#include <span>

namespace lonems::net {

using Iv = std::array<uint8_t, 4>;

struct AesBatchFrame {
  const uint8_t* src;
  uint8_t* dst;
  uint32_t length;
  Iv iv;
};

class AesCipher {
 public:
  static void Crypt(std::span<uint8_t> data, const Iv& iv);
  static void CryptCopy(std::span<const uint8_t> src, uint8_t* dst,
                        const Iv& iv);
  static void CryptBatch(std::span<const AesBatchFrame> frames);
  static bool UsesAesNi();
};

class IgCipher {
 public:
  static void InnoHash(Iv& iv);
};

}  // namespace lonems::net

#endif  // LONEMS_NET_CRYPTO_H_
