#include "user/migration/user_migration.h"

#include <chrono>

#include "game/chat/chat.h"

namespace lonems::user {

namespace {

// CField::SendTransferChannelRequest 0x78F5C6: CanSendExclRequest(500)
constexpr auto kTransferChannelRequestInterval = std::chrono::milliseconds(500);

}  // namespace

bool UserMigration::TryTransferChannelRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_transfer_channel_request_ < kTransferChannelRequestInterval) {
    return false;
  }
  last_transfer_channel_request_ = now;
  return true;
}

UserMigration::UserMigration(User& user) : user_(user) {}

}  // namespace lonems::user
