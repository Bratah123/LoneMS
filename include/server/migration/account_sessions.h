#ifndef LONEMS_SERVER_MIGRATION_ACCOUNT_SESSIONS_H_
#define LONEMS_SERVER_MIGRATION_ACCOUNT_SESSIONS_H_

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>

namespace lonems::server {

enum class AccountLocation : uint8_t {
  kLogin,
  kMigrating,
  kChannel,
  kCashShop,
};

using SessionId = uint64_t;

class AccountSessions {
 public:
  [[nodiscard]] std::optional<SessionId> TryClaim(uint32_t account_id);
  bool Move(uint32_t account_id, SessionId session, AccountLocation to);
  void Release(uint32_t account_id, SessionId session);
  [[nodiscard]] std::optional<AccountLocation> Find(uint32_t account_id) const;
  [[nodiscard]] size_t size() const;

 private:
  struct Entry {
    AccountLocation location = AccountLocation::kLogin;
    SessionId session = 0;
  };

  mutable std::mutex mutex_;
  std::unordered_map<uint32_t, Entry> entries_;
  SessionId next_session_ = 1;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_MIGRATION_ACCOUNT_SESSIONS_H_
