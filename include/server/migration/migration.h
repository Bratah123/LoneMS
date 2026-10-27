#ifndef LONEMS_SERVER_MIGRATION_MIGRATION_H_
#define LONEMS_SERVER_MIGRATION_MIGRATION_H_

#include <array>
#include <asio/any_io_executor.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include "account/account.h"
#include "db/database.h"
#include "game/character/character_data.h"
#include "net/packet.h"
#include "net/packets/login_packet.h"
#include "server/login/login_client.h"
#include "server/migration/account_sessions.h"
#include "user/key_mapped/key_mapped_data.h"
#include "world/world_id.h"

namespace lonems::server {

using MigrationClock = std::chrono::steady_clock;

inline constexpr std::chrono::seconds kMigrationTimeout{30};
inline constexpr std::chrono::seconds kMigrationSweepInterval{5};
inline constexpr size_t kMaxMigrationTickets = 4096;

// CClientSocket::OnConnect migrate branch 0x6110FF.
struct MigrateInRequest {
  int32_t world_id = 0;
  uint32_t character_id = 0;
  MachineId machine_id{};
  uint8_t unknown_flag_8568 = 0;
  uint8_t unknown_5 = 0;
  net::packets::login::ClientKey client_key{};

  void Decode(net::InPacket& packet);
};

struct MigrationTarget {
  world::WorldId world_id{};
  uint8_t channel_id = 0;
  bool cash_shop = false;

  bool operator==(const MigrationTarget&) const = default;
};

struct CharacterLoad {
  std::unique_ptr<game::character::CharacterData> character;
  user::KeyMappedData key_mapped;
  account::Account account;
};

struct CharacterLoading {};
struct CharacterLoadFailed {};
using CharacterLoadState =
    std::variant<CharacterLoading, CharacterLoad, CharacterLoadFailed>;

struct MigrationTicket;
using MigrationResume = std::move_only_function<void(MigrationTicket)>;

struct MigrationTicket {
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  SessionId session = 0;
  MigrationTarget target;
  net::packets::login::ClientKey client_key{};
  MachineId machine_id{};
  MigrationClock::time_point expire_at;
  CharacterLoadState load;
  bool carries_unsaved = false;
  uint64_t save_seq = 0;
  MigrationResume resume;
};

struct MigrationWaiting {};
struct MigrationRejected {
  std::string_view reason;
};
using MigrationTake =
    std::variant<MigrationTicket, MigrationWaiting, MigrationRejected>;

class MigrationRegistry {
 public:
  MigrationRegistry(AccountSessions& sessions, db::Database& database);

  [[nodiscard]] bool Issue(MigrationTicket ticket);
  void BeginLoad(const account::Account& account, uint32_t character_id,
                 SessionId session, asio::any_io_executor reply_to);
  void OnLoaded(uint32_t character_id, SessionId session,
                CharacterLoadState load);
  [[nodiscard]] MigrationTake Take(const MigrateInRequest& request,
                                   const MigrationTarget& target,
                                   MigrationResume resume,
                                   MigrationClock::time_point now);
  void Sweep(MigrationClock::time_point now);
  void ExpireAll();
  void Abandon(MigrationTicket ticket);

  [[nodiscard]] AccountSessions& sessions() { return sessions_; }
  [[nodiscard]] size_t size() const;

 private:
  AccountSessions& sessions_;
  db::Database& database_;
  mutable std::mutex mutex_;
  std::vector<MigrationTicket> tickets_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_MIGRATION_MIGRATION_H_
