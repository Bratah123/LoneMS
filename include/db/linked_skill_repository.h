#ifndef LONEMS_DB_LINKED_SKILL_REPOSITORY_H_
#define LONEMS_DB_LINKED_SKILL_REPOSITORY_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "db/connection.h"
#include "db/linked_skill_rows.h"

namespace lonems::db {

// The account's other characters in the world, with their Zero link records
[[nodiscard]] Result<std::vector<AccountCharacter>> LoadAccountCharacters(
    Connection& connection, uint32_t account_id, uint8_t world_id,
    uint32_t character_id);

[[nodiscard]] Result<std::vector<LinkedSkill>> LoadLinkedSkillsForTarget(
    Connection& connection, uint32_t target_character_id);

[[nodiscard]] Result<std::optional<LinkTarget>> FindLinkTarget(
    Connection& connection, uint32_t character_id);

// The owner that already gave this target the original, if any
[[nodiscard]] Result<std::optional<LinkedSkillOwner>> FindLinkedSkillOwner(
    Connection& connection, uint32_t target_character_id,
    int32_t original_skill_id);

// An owner holds one link, so a new target replaces the old one
[[nodiscard]] Status SetLinkedSkill(Connection& connection,
                                    const LinkedSkill& link);

}  // namespace lonems::db

#endif  // LONEMS_DB_LINKED_SKILL_REPOSITORY_H_
