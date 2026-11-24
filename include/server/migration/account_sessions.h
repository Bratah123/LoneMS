#ifndef LONEMS_SERVER_MIGRATION_ACCOUNT_SESSIONS_H_
#define LONEMS_SERVER_MIGRATION_ACCOUNT_SESSIONS_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace lonems::server {

enum class AccountLocation : uint8_t {
  kLogin,
  kMigrating,
  kChannel,
  kCashShop,
};

using SessionId = uint64_t;
// Closes the account's socket on one role's own context, if that role holds it
using AccountCloser = std::function<void(uint32_t account_id)>;

class AccountSessions {
 public:
  [[nodiscard]] std::optional<SessionId> TryClaim(uint32_t account_id);
  bool Move(uint32_t account_id, SessionId session, AccountLocation to,
            std::function<void()> refresh_cash = {});
  void RefreshCash(uint32_t account_id) const;
  void Release(uint32_t account_id, SessionId session);
  [[nodiscard]] std::optional<AccountLocation> Find(uint32_t account_id) const;
  [[nodiscard]] size_t size() const;
  // Each server role adds one before its game context runs
  void AddCloser(AccountCloser closer);
  // A kick or a ban: every role closes the account if it holds it
  void CloseEverywhere(uint32_t account_id) const;

 private:
  struct Entry {
    AccountLocation location = AccountLocation::kLogin;
    SessionId session = 0;
    std::function<void()> refresh_cash;
  };

  mutable std::mutex mutex_;
  std::unordered_map<uint32_t, Entry> entries_;
  std::vector<AccountCloser> closers_;
  SessionId next_session_ = 1;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_MIGRATION_ACCOUNT_SESSIONS_H_
