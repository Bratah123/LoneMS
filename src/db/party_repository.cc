#include "db/party_repository.h"

#include <cstdint>
#include <expected>
#include <utility>

#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

namespace {

template <typename Row>
Status ReadAll(Rows& rows, std::vector<Row>& out) {
  for (;;) {
    Row row;
    auto found = rows.NextRow(row);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return {};
    }
    out.push_back(row);
  }
}

}  // namespace

Result<PartyRows> LoadParties(Connection& connection, const uint8_t world_id) {
  PartyRows result;
  {
    auto rows = connection.statement(StatementId::kSelectPartiesByWorld)
                    .Query(world_id);
    if (!rows) {
      return std::unexpected(std::move(rows.error()));
    }
    if (auto status = ReadAll(*rows, result.parties); !status) {
      return std::unexpected(std::move(status.error()));
    }
  }
  auto rows = connection.statement(StatementId::kSelectPartyMembersByWorld)
                  .Query(world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  if (auto status = ReadAll(*rows, result.members); !status) {
    return std::unexpected(std::move(status.error()));
  }
  return result;
}

Status SaveParty(Connection& connection, const uint8_t world_id,
                 const PartyRow& party) {
  return connection.statement(StatementId::kUpsertParty)
      .Execute(world_id, party.id, party.leader_id, party.appliable,
               party.name);
}

Status DeleteParty(Connection& connection, const uint8_t world_id,
                   const uint32_t party_id) {
  return connection.statement(StatementId::kDeleteParty)
      .Execute(world_id, party_id);
}

Status SavePartyMember(Connection& connection, const uint8_t world_id,
                       const uint32_t party_id, const uint32_t character_id,
                       const uint8_t slot) {
  return connection.statement(StatementId::kUpsertPartyMember)
      .Execute(character_id, world_id, party_id, slot);
}

Status DeletePartyMember(Connection& connection, const uint32_t character_id) {
  return connection.statement(StatementId::kDeletePartyMember)
      .Execute(character_id);
}

}  // namespace lonems::db
