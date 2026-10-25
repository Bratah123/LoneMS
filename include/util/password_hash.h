#ifndef LONEMS_UTIL_PASSWORD_HASH_H_
#define LONEMS_UTIL_PASSWORD_HASH_H_

#include <string>
#include <string_view>

namespace lonems::util {

[[nodiscard]] std::string HashPassword(std::string_view password);

[[nodiscard]] bool VerifyPassword(std::string_view encoded_hash,
                                  std::string_view password);

}  // namespace lonems::util

#endif  // LONEMS_UTIL_PASSWORD_HASH_H_
