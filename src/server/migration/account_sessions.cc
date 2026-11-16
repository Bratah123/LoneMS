#include "server/migration/account_sessions.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace lonems::server {

void AccountSessions::AddCloser(AccountCloser closer) {
  const std::scoped_lock lock(mutex_);
  closers_.push_back(std::move(closer));
}

void AccountSessions::CloseEverywhere(const uint32_t account_id) const {
  std::vector<AccountCloser> closers;
  {
    const std::scoped_lock lock(mutex_);
    closers = closers_;
  }
  for (const AccountCloser& closer : closers) {
    closer(account_id);
  }
}

std::optional<SessionId> AccountSessions::TryClaim(const uint32_t account_id) {
  const std::scoped_lock lock(mutex_);
  const SessionId session = next_session_;
  if (!entries_
           .try_emplace(account_id, Entry{.location = AccountLocation::kLogin,
                                          .session = session})
           .second) {
    return std::nullopt;
  }
  ++next_session_;
  return session;
}

bool AccountSessions::Move(const uint32_t account_id, const SessionId session,
                           const AccountLocation to) {
  const std::scoped_lock lock(mutex_);
  const auto found = entries_.find(account_id);
  if (found == entries_.end() || found->second.session != session) {
    return false;
  }
  found->second.location = to;
  return true;
}

void AccountSessions::Release(const uint32_t account_id,
                              const SessionId session) {
  const std::scoped_lock lock(mutex_);
  const auto found = entries_.find(account_id);
  if (found != entries_.end() && found->second.session == session) {
    entries_.erase(found);
  }
}

std::optional<AccountLocation> AccountSessions::Find(
    const uint32_t account_id) const {
  const std::scoped_lock lock(mutex_);
  const auto found = entries_.find(account_id);
  if (found == entries_.end()) {
    return std::nullopt;
  }
  return found->second.location;
}

size_t AccountSessions::size() const {
  const std::scoped_lock lock(mutex_);
  return entries_.size();
}

}  // namespace lonems::server
