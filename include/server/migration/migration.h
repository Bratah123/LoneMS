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
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "account/account.h"
#include "client/client_identity.h"
#include "db/database.h"
#include "game/character/character_data.h"
#include "game/mini_room/shop/shop_scanner.h"
#include "game/skill/skill_event.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "server/login/login_client.h"
#include "server/migration/account_sessions.h"
#include "user/key_mapped/key_mapped_data.h"
#include "world/world_id.h"

namespace lonems::server {

using MigrationClock = std::chrono::steady_clock;

inline constexpr std::chrono::seconds kMigrationTimeout{30};
inline constexpr std::chrono::seconds kMigrationSweepInterval{5};
inline constexpr size_t kMaxMigrationTickets = 4096;

// CClientSocket::OnConnect migrate branch 0x6110FF
struct MigrateInRequest {
  int32_t world_id = 0;
  uint32_t character_id = 0;
  uint8_t unknown_flag_8568 = 0;
  uint8_t unknown_5 = 0;
  client::ClientIdentity identity;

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
  // The buffs the client still shows, carried by a channel or shop move
  game::stat::TemporaryStats temporary_stats;
  // The familiar a channel or shop move keeps out, 0 for none
  uint32_t summoned_familiar_id = 0;
  // The session values a class registered to outlive a channel or shop move
  game::skill::SkillValues skill_values{};
  // The chalkboard the client keeps up through a channel move
  std::string ad_board;
};

struct CharacterLoading {};
struct CharacterLoadFailed {};
using CharacterLoadState =
    std::variant<CharacterLoading, CharacterLoad, CharacterLoadFailed>;

struct MigrationTicket;
using MigrationResume = std::move_only_function<void(MigrationTicket)>;

// kGame tickets come from a channel change or the cash shop, not the login
enum class MigrationSource : uint8_t { kLogin, kGame };

struct MigrationTicket {
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  SessionId session = 0;
  MigrationTarget target;
  client::ClientIdentity identity;
  MigrationClock::time_point expire_at;
  CharacterLoadState load;
  // The save_seq of the unsaved character it carries, nullopt when saved
  std::optional<uint64_t> unsaved_save_seq;
  MigrationResume resume;
  MigrationSource source = MigrationSource::kLogin;
  bool issuer_connected = true;
  // Banned or kicked while its character was still loading
  bool revoked = false;
  // A cash shop ticket's channel, where the user goes back to
  uint8_t return_channel_id = 0;
  std::optional<game::mini_room::ShopLink> shop_link = std::nullopt;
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

  // Moves from ticket only when it returns true
  [[nodiscard]] bool Issue(MigrationTicket& ticket);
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
  // The login or channel socket that issued the ticket closed
  void OnIssuerClosed(uint32_t character_id, SessionId session);
  // Abandons the account's untaken ticket whose issuing socket is closed
  [[nodiscard]] bool AbandonUntaken(uint32_t account_id);
  // Drops the account's tickets, so a ban or kick reaches a move in flight
  void Revoke(uint32_t account_id);
  // Before any thread runs. Called for every abandoned kGame ticket
  void set_on_game_ticket_abandoned(
      std::function<void(const MigrationTicket&)> hook) {
    on_game_ticket_abandoned_ = std::move(hook);
  }

  [[nodiscard]] AccountSessions& sessions() { return sessions_; }
  [[nodiscard]] size_t size() const;

 private:
  AccountSessions& sessions_;
  db::Database& database_;
  std::function<void(const MigrationTicket&)> on_game_ticket_abandoned_;
  mutable std::mutex mutex_;
  std::vector<MigrationTicket> tickets_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_MIGRATION_MIGRATION_H_
