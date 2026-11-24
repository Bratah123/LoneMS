#ifndef LONEMS_USER_KEY_MAPPED_KEY_MAPPED_DATA_H_
#define LONEMS_USER_KEY_MAPPED_KEY_MAPPED_DATA_H_

#include <cstdint>
#include <vector>

#include "db/key_mapped_tables.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/macro_sys_man.h"
#include "user/key_mapped/quickslot_key_mapped_man.h"
#include "util/fixed_string.h"

namespace lonems::game::character {
class CharacterData;
}
namespace lonems::game::skill {
enum class DecentSkill : uint8_t;
}

namespace lonems::user {

// Layout 0 is CFuncKeyMappedMan+9, layouts 1 to 5 the Beast Tamer ones
inline constexpr uint8_t kFuncKeyMappedMainLayout = 0;

struct FuncKeyMappedRecord {
  uint8_t layout = 0;
  uint8_t key_index = 0;
  uint8_t type = 0;
  int32_t id = 0;

  LONEMS_COLUMNS(layout, key_index, type, id)
};

struct QuickslotKeyMappedRecord {
  uint8_t slot = 0;
  int32_t key_code = 0;

  LONEMS_COLUMNS(slot, key_code)
};

struct SingleMacroRecord {
  uint8_t seq = 0;
  util::FixedString<kSingleMacroNameLength> name;
  uint8_t mute = 0;
  int32_t skill1 = 0;
  int32_t skill2 = 0;
  int32_t skill3 = 0;

  LONEMS_COLUMNS(seq, name, mute, skill1, skill2, skill3)
};

// consume_type is the CP 346 FuncKeyMappedModifiedType of the item
struct PetConsumeItemRecord {
  uint8_t consume_type = 0;
  int32_t item_id = 0;

  LONEMS_COLUMNS(consume_type, item_id)
};

#define LONEMS_KEY_MAPPED_MEMBER(Type, member, ...) std::vector<Type> member;

struct KeyMappedRecords {
  LONEMS_KEY_MAPPED_TABLES(LONEMS_KEY_MAPPED_MEMBER)
};

#undef LONEMS_KEY_MAPPED_MEMBER

// The keys, quick slots and macros a User owns, kept apart from CharacterData
struct KeyMappedData {
  FuncKeyMappedMan func_key_mapped_man;
  QuickslotKeyMappedMan quickslot_key_mapped_man;
  MacroSysData macro_sys_data;

  [[nodiscard]] static KeyMappedData Default(KeySettingType type);
  [[nodiscard]] static KeyMappedData FromRecords(
      const KeyMappedRecords& records);
  // Characters made before the key map was stored have no rows at all
  [[nodiscard]] static KeyMappedData LoadOrDefault(
      const KeyMappedRecords& records);
  [[nodiscard]] KeyMappedRecords ToRecords(bool beast_tamer) const;
  void ReplaceSkill(int32_t old_id, int32_t new_id);
  void ReplaceUnavailableDecentSkills(
      const game::character::CharacterData& character,
      game::skill::DecentSkill decent, int32_t new_id, int32_t equipped_id);

  friend bool operator==(const KeyMappedData&, const KeyMappedData&) = default;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_KEY_MAPPED_DATA_H_
