#ifndef LONEMS_DB_PARTY_REPOSITORY_H_
#define LONEMS_DB_PARTY_REPOSITORY_H_

#include <cstdint>
#include <tuple>
#include <vector>

#include "db/connection.h"
#include "util/fixed_string.h"

namespace lonems::db {

struct PartyRow {
  uint32_t id = 0;
  uint32_t leader_id = 0;
  uint8_t appliable = 0;
  FixedString<64> name;

  auto Columns() { return std::tie(id, leader_id, appliable, name); }
};

// A member with the name, job and level read from characters
struct PartyMemberRow {
  uint32_t party_id = 0;
  uint8_t slot = 0;
  uint32_t character_id = 0;
  FixedString<13> name;
  int16_t job = 0;
  int16_t sub_job = 0;
  uint8_t level = 0;

  auto Columns() {
    return std::tie(party_id, slot, character_id, name, job, sub_job, level);
  }
};

struct PartyRows {
  std::vector<PartyRow> parties;
  std::vector<PartyMemberRow> members;
};

[[nodiscard]] Result<PartyRows> LoadParties(Connection& connection,
                                            uint8_t world_id);
[[nodiscard]] Status SaveParty(Connection& connection, uint8_t world_id,
                               const PartyRow& party);
[[nodiscard]] Status DeleteParty(Connection& connection, uint8_t world_id,
                                 uint32_t party_id);
[[nodiscard]] Status SavePartyMember(Connection& connection, uint8_t world_id,
                                     uint32_t party_id, uint32_t character_id,
                                     uint8_t slot);
[[nodiscard]] Status DeletePartyMember(Connection& connection,
                                       uint32_t character_id);

}  // namespace lonems::db

#endif  // LONEMS_DB_PARTY_REPOSITORY_H_
