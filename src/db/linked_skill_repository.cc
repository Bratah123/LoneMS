#include "db/linked_skill_repository.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/statements.h"
#include "game/skill/skill_id.h"

namespace lonems::db {

namespace {

template <typename Row, typename... Params>
Result<std::vector<Row>> QueryRows(Connection& connection, const StatementId id,
                                   const Params&... params) {
  auto rows = connection.statement(id).Query(params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  std::vector<Row> result;
  while (true) {
    Row row;
    auto found = rows->NextRow(row);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return result;
    }
    result.push_back(std::move(row));
  }
}

template <typename Row, typename... Params>
Result<std::optional<Row>> QueryFirst(Connection& connection,
                                      const StatementId id,
                                      const Params&... params) {
  auto rows = QueryRows<Row>(connection, id, params...);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  if (rows->empty()) {
    return std::nullopt;
  }
  return rows->front();
}

}  // namespace

Result<std::vector<AccountCharacter>> LoadAccountCharacters(
    Connection& connection, const uint32_t account_id, const uint8_t world_id,
    const uint32_t character_id) {
  return QueryRows<AccountCharacter>(
      connection, StatementId::kSelectAccountCharactersForSkills,
      game::skill::SkillIdValue(game::skill::SkillId::kUnknownZeroJrSkill280),
      account_id, world_id, character_id);
}

Result<std::vector<LinkedSkill>> LoadLinkedSkillsForTarget(
    Connection& connection, const uint32_t target_character_id) {
  return QueryRows<LinkedSkill>(connection,
                                StatementId::kSelectLinkedSkillsByTarget,
                                target_character_id);
}

Result<std::optional<LinkTarget>> FindLinkTarget(Connection& connection,
                                                 const uint32_t character_id) {
  return QueryFirst<LinkTarget>(connection, StatementId::kSelectLinkTarget,
                                character_id);
}

Result<std::optional<LinkedSkillOwner>> FindLinkedSkillOwner(
    Connection& connection, const uint32_t target_character_id,
    const int32_t original_skill_id) {
  return QueryFirst<LinkedSkillOwner>(connection,
                                      StatementId::kSelectLinkedSkillOwner,
                                      target_character_id, original_skill_id);
}

Status SetLinkedSkill(Connection& connection, const LinkedSkill& link) {
  return connection.statement(StatementId::kUpsertLinkedSkill)
      .Execute(link.owner_character_id, link.target_character_id,
               link.original_skill_id);
}

}  // namespace lonems::db
