#ifndef LONEMS_DB_LINKED_SKILL_ROWS_H_
#define LONEMS_DB_LINKED_SKILL_ROWS_H_

#include <cstddef>
#include <cstdint>

#include "util/fixed_string.h"

namespace lonems::db {

using util::FixedString;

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

}  // namespace lonems::db

#endif  // LONEMS_DB_LINKED_SKILL_ROWS_H_
