#include "util/password_hash.h"

#include <argon2.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>

namespace lonems::util {

namespace {

constexpr uint32_t kTimeCost = 2;
constexpr uint32_t kMemoryCostKib = 19 * 1024;
constexpr uint32_t kParallelism = 1;
constexpr size_t kSaltLength = 16;
constexpr size_t kHashLength = 32;

std::array<uint8_t, kSaltLength> MakeSalt() {
  std::random_device device;
  std::array<uint8_t, kSaltLength> salt{};
  for (uint8_t& byte : salt) {
    byte = static_cast<uint8_t>(device());
  }
  return salt;
}

}  // namespace

std::string HashPassword(const std::string_view password) {
  const std::array<uint8_t, kSaltLength> salt = MakeSalt();
  std::string encoded(argon2_encodedlen(kTimeCost, kMemoryCostKib, kParallelism,
                                        kSaltLength, kHashLength, Argon2_id),
                      '\0');
  const int result = argon2id_hash_encoded(
      kTimeCost, kMemoryCostKib, kParallelism, password.data(), password.size(),
      salt.data(), salt.size(), kHashLength, encoded.data(), encoded.size());
  if (result != ARGON2_OK) {
    return {};
  }
  encoded.resize(encoded.find('\0'));
  return encoded;
}

bool VerifyPassword(const std::string_view encoded_hash,
                    const std::string_view password) {
  if (encoded_hash.empty()) {
    return false;
  }
  const std::string terminated(encoded_hash);
  return argon2id_verify(terminated.c_str(), password.data(),
                         password.size()) == ARGON2_OK;
}

}  // namespace lonems::util
