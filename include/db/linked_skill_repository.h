#ifndef LONEMS_DB_LINKED_SKILL_REPOSITORY_H_
#define LONEMS_DB_LINKED_SKILL_REPOSITORY_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "db/connection.h"
#include "util/fixed_string.h"

namespace lonems::db {

inline constexpr size_t kLinkCharacterNameLength = 13;

// Another character of the same account and world, for links and blessings
struct AccountCharacter {
  uint32_t id = 0;
  FixedString<kLinkCharacterNameLength> name;
  int16_t job = 0;
  int16_t sub_job = 0;
  uint8_t level = 0;
  // Its 100000280 record level, 0 without one (Zero's link level rule)
  int32_t zero_link_record = 0;

  LONEMS_COLUMNS(id, name, job, sub_job, level, zero_link_record)
};

// One link: the owner gave the copy of its original to the target
struct LinkedSkill {
  uint32_t owner_character_id = 0;
  uint32_t target_character_id = 0;
  int32_t original_skill_id = 0;

  LONEMS_COLUMNS(owner_character_id, target_character_id, original_skill_id)
};

struct LinkTarget {
  uint32_t id = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  int16_t job = 0;
  int16_t sub_job = 0;
  FixedString<kLinkCharacterNameLength> name;

  LONEMS_COLUMNS(id, account_id, world_id, job, sub_job, name)
};

struct LinkedSkillOwner {
  uint32_t id = 0;
  FixedString<kLinkCharacterNameLength> name;

  LONEMS_COLUMNS(id, name)
};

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
