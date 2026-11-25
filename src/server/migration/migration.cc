#include "server/migration/migration.h"

#include <algorithm>
#include <asio/any_io_executor.hpp>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "db/account_repository.h"
#include "db/cash_shop_repository.h"
#include "db/character_repository.h"
#include "db/connection.h"
#include "db/database.h"
#include "db/pending_money_repository.h"
#include "db/star_planet_repository.h"
#include "db/statements.h"
#include "game/character/character_data.h"
#include "game/constants/character/level_constants.h"
#include "net/packet.h"
#include "server/migration/account_sessions.h"
#include "user/character_save.h"
#include "user/key_mapped/key_mapped_data.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::server {

namespace {

MigrationTicket TakeAt(std::vector<MigrationTicket>& tickets,
                       const size_t index) {
  MigrationTicket taken = std::move(tickets[index]);
  if (index + 1 != tickets.size()) {
    tickets[index] = std::move(tickets.back());
  }
  tickets.pop_back();
  return taken;
}

struct LoadedCharacter {
  std::vector<db::AccountService> services;
  std::unique_ptr<game::character::CharacterData> character;
  user::KeyMappedData key_mapped;
  db::CashBalance balance;
  std::bitset<db::kPointWorldCount> character_worlds;
  db::AccountStarPlanetRow star_planet_rewards;
};

db::Result<std::optional<LoadedCharacter>> LoadForMigration(
    db::Connection& connection, const uint32_t character_id,
    const int64_t account_last_logout) {
  if (auto paid = db::ApplyPendingMoney(connection, character_id,
                                        game::constants::kMaxMoney);
      !paid) {
    return std::unexpected(std::move(paid.error()));
  }
  auto rows = db::LoadCharacter(connection, character_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  if (!*rows) {
    return std::nullopt;
  }
  const db::CharacterRows& loaded = **rows;
  auto services =
      db::LoadAccountServices(connection, loaded.character.account_id);
  if (!services) {
    return std::unexpected(std::move(services.error()));
  }
  auto balance = db::ApplyCashCharges(connection, loaded.character.account_id,
                                      util::NowUnixMillis());
  if (!balance) {
    return std::unexpected(std::move(balance.error()));
  }
  auto star_planet_rewards = db::LoadAccountStarPlanet(
      connection, loaded.character.account_id, loaded.character.world_id);
  if (!star_planet_rewards) {
    return std::unexpected(std::move(star_planet_rewards.error()));
  }
  std::bitset<db::kPointWorldCount> character_worlds;
  auto worlds =
      connection.statement(db::StatementId::kSelectAccountCharacterWorlds)
          .Query(loaded.character.account_id);
  if (!worlds) {
    return std::unexpected(std::move(worlds.error()));
  }
  while (true) {
    uint8_t id = 0;
    auto found = worlds->Next(id);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      break;
    }
    if (id < character_worlds.size()) {
      character_worlds.set(id);
    }
  }
  return LoadedCharacter{
      .services = std::move(*services),
      .character = std::make_unique<game::character::CharacterData>(
          game::character::CharacterData::FromRows(loaded,
                                                   account_last_logout)),
      .key_mapped = user::KeyMappedData::LoadOrDefault(loaded.key_mapped),
      .balance = *balance,
      .character_worlds = character_worlds,
      .star_planet_rewards = *star_planet_rewards};
}

}  // namespace

void MigrateInRequest::Decode(net::InPacket& packet) {
  world_id = static_cast<int32_t>(packet.Decode4());
  character_id = packet.Decode4();
  const auto machine = packet.DecodeBuffer(identity.machine_id.size());
  std::ranges::copy(machine, identity.machine_id.begin());
  unknown_flag_8568 = packet.Decode1();
  unknown_5 = packet.Decode1();
  const auto key = packet.DecodeBuffer(identity.client_key.size());
  std::ranges::copy(key, identity.client_key.begin());
}

MigrationRegistry::MigrationRegistry(AccountSessions& sessions,
                                     db::Database& database)
    : sessions_(sessions), database_(database) {}

bool MigrationRegistry::Issue(MigrationTicket& ticket) {
  std::optional<MigrationTicket> replaced;
  {
    const std::scoped_lock lock(mutex_);
    const auto found = std::ranges::find(tickets_, ticket.character_id,
                                         &MigrationTicket::character_id);
    if (found != tickets_.end()) {
      replaced = std::move(*found);
      *found = std::move(ticket);
    } else if (tickets_.size() >= kMaxMigrationTickets) {
      return false;
    } else {
      tickets_.push_back(std::move(ticket));
    }
  }
  if (replaced) {
    Abandon(std::move(*replaced));
  }
  return true;
}

void MigrationRegistry::BeginLoad(const account::Account& account,
                                  const uint32_t character_id,
                                  const SessionId session,
                                  asio::any_io_executor reply_to) {
  database_.Run(
      character_id, std::move(reply_to),
      [character_id,
       last_logout = account.last_logout_at()](db::Connection& connection) {
        return LoadForMigration(connection, character_id, last_logout);
      },
      [this, account, character_id,
       session](db::Result<std::optional<LoadedCharacter>> loaded) {
        if (!loaded || !*loaded) {
          util::LogError("[Migration] Loading character {} failed: {}",
                         character_id,
                         loaded ? "not found" : loaded.error().message);
          OnLoaded(character_id, session, CharacterLoadFailed{});
          return;
        }
        LoadedCharacter& parts = **loaded;
        account::Account entered_account = account;
        entered_account.set_cash_balance(parts.balance);
        entered_account.LoadServices(std::move(parts.services));
        auto& pendant_expiry = parts.character->mutable_ex().equip_ext_expire;
        pendant_expiry = std::max(
            pendant_expiry, entered_account.ServiceExpiry(
                                parts.character->world_id(), "pendant_slot"));
        entered_account.set_character_worlds(parts.character_worlds);
        entered_account.LoadStarPlanetRewards(parts.star_planet_rewards);
        OnLoaded(character_id, session,
                 CharacterLoad{.character = std::move(parts.character),
                               .key_mapped = parts.key_mapped,
                               .account = std::move(entered_account),
                               .temporary_stats = {},
                               .ad_board = {}});
      });
}

void MigrationRegistry::OnLoaded(const uint32_t character_id,
                                 const SessionId session,
                                 CharacterLoadState load) {
  std::optional<MigrationTicket> ready;
  {
    const std::scoped_lock lock(mutex_);
    const auto found =
        std::ranges::find_if(tickets_, [&](const MigrationTicket& ticket) {
          return ticket.character_id == character_id &&
                 ticket.session == session;
        });
    if (found == tickets_.end()) {
      return;
    }
    found->load = found->revoked ? CharacterLoadState{CharacterLoadFailed{}}
                                 : std::move(load);
    if (!found->resume) {
      return;
    }
    ready = TakeAt(tickets_, static_cast<size_t>(found - tickets_.begin()));
  }
  MigrationResume resume = std::move(ready->resume);
  resume(std::move(*ready));
}

MigrationTake MigrationRegistry::Take(const MigrateInRequest& request,
                                      const MigrationTarget& target,
                                      MigrationResume resume,
                                      const MigrationClock::time_point now) {
  const std::scoped_lock lock(mutex_);
  const auto found = std::ranges::find(tickets_, request.character_id,
                                       &MigrationTicket::character_id);
  if (found == tickets_.end()) {
    return MigrationRejected{.reason = "no migration ticket"};
  }
  MigrationTicket& ticket = *found;
  if (ticket.expire_at <= now) {
    return MigrationRejected{.reason = "the ticket expired"};
  }
  if (ticket.target != target ||
      std::cmp_not_equal(request.world_id,
                         std::to_underlying(target.world_id))) {
    return MigrationRejected{.reason = "the ticket is for another server"};
  }
  if (request.identity.client_key != ticket.identity.client_key) {
    return MigrationRejected{.reason = "wrong client key"};
  }
  if (request.identity.machine_id != ticket.identity.machine_id) {
    return MigrationRejected{.reason = "wrong machine id"};
  }
  if (ticket.resume) {
    return MigrationRejected{.reason = "another connection is already waiting"};
  }
  if (std::holds_alternative<CharacterLoading>(ticket.load)) {
    ticket.resume = std::move(resume);
    return MigrationWaiting{};
  }
  return TakeAt(tickets_, static_cast<size_t>(found - tickets_.begin()));
}

void MigrationRegistry::Sweep(const MigrationClock::time_point now) {
  std::vector<MigrationTicket> expired;
  {
    const std::scoped_lock lock(mutex_);
    for (size_t index = 0; index < tickets_.size();) {
      if (tickets_[index].expire_at > now) {
        ++index;
        continue;
      }
      expired.push_back(TakeAt(tickets_, index));
    }
  }
  for (MigrationTicket& ticket : expired) {
    util::LogWarn("[Migration] Character {} never arrived, ticket expired.",
                  ticket.character_id);
    Abandon(std::move(ticket));
  }
}

void MigrationRegistry::ExpireAll() {
  Sweep(MigrationClock::time_point::max());
}

void MigrationRegistry::OnIssuerClosed(const uint32_t character_id,
                                       const SessionId session) {
  const std::scoped_lock lock(mutex_);
  const auto found =
      std::ranges::find_if(tickets_, [&](const MigrationTicket& ticket) {
        return ticket.character_id == character_id && ticket.session == session;
      });
  if (found != tickets_.end()) {
    found->issuer_connected = false;
  }
}

bool MigrationRegistry::AbandonUntaken(const uint32_t account_id) {
  std::optional<MigrationTicket> untaken;
  {
    const std::scoped_lock lock(mutex_);
    const auto found =
        std::ranges::find_if(tickets_, [account_id](const MigrationTicket& t) {
          return t.account_id == account_id && !t.resume && !t.issuer_connected;
        });
    if (found == tickets_.end()) {
      return false;
    }
    untaken = TakeAt(tickets_, static_cast<size_t>(found - tickets_.begin()));
  }
  util::LogInfo(
      "[Migration] Account {} logged in again, the ticket of character {} is "
      "abandoned.",
      account_id, untaken->character_id);
  Abandon(std::move(*untaken));
  return true;
}

void MigrationRegistry::Revoke(const uint32_t account_id) {
  std::vector<MigrationTicket> revoked;
  {
    const std::scoped_lock lock(mutex_);
    for (size_t index = 0; index < tickets_.size();) {
      MigrationTicket& ticket = tickets_[index];
      if (ticket.account_id != account_id) {
        ++index;
        continue;
      }
      if (ticket.resume) {
        ticket.revoked = true;
        ++index;
        continue;
      }
      revoked.push_back(TakeAt(tickets_, index));
    }
  }
  for (MigrationTicket& ticket : revoked) {
    util::LogInfo("[Migration] The ticket of character {} is revoked.",
                  ticket.character_id);
    Abandon(std::move(ticket));
  }
}

void MigrationRegistry::Abandon(MigrationTicket ticket) {
  if (ticket.source == MigrationSource::kGame && on_game_ticket_abandoned_) {
    on_game_ticket_abandoned_(ticket);
  }
  if (auto* load = std::get_if<CharacterLoad>(&ticket.load);
      load != nullptr && ticket.unsaved_save_seq) {
    user::SaveCharacter(
        database_, user::CharacterSnapshot{
                       .character = std::move(load->character),
                       .key_mapped = load->key_mapped,
                       .save_seq = *ticket.unsaved_save_seq,
                       .cash_charges = load->account.SealCashCharges(),
                       .account_services = load->account.changed_services(),
                       .account_star_planet =
                           load->account.changed_star_planet_rewards()});
  }
  sessions_.Release(ticket.account_id, ticket.session);
}

size_t MigrationRegistry::size() const {
  const std::scoped_lock lock(mutex_);
  return tickets_.size();
}

}  // namespace lonems::server
