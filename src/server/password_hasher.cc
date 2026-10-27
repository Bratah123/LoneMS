#include "server/password_hasher.h"

#include <cstddef>

namespace lonems::server {

PasswordHasher::PasswordHasher(const size_t thread_count)
    : pool_("PasswordHash", thread_count) {}

}  // namespace lonems::server
