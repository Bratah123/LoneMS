#ifndef LONEMS_GAME_ITEM_EX_GRADE_OPTION_H_
#define LONEMS_GAME_ITEM_EX_GRADE_OPTION_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>

#include "game/constants/item/enchant_constants.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// The client never reads the groups, so these codes are the server's own
enum class ExGradeOptionType : uint8_t {
  kStr = 0,
  kDex = 1,
  kInt = 2,
  kLuk = 3,
  kStrDex = 4,
  kStrInt = 5,
  kStrLuk = 6,
  kDexInt = 7,
  kDexLuk = 8,
  kIntLuk = 9,
  kPad = 10,
  kMad = 11,
  kDef = 12,
  kMaxHp = 13,
  kMaxMp = 14,
  kSpeed = 15,
  kJump = 16,
  kStatR = 17,
  kBdr = 18,
  kDamR = 19,
  kReduceReq = 20,
  kAcc = 21,
  kEva = 22,
};

inline constexpr size_t kExGradeOptionTypeCount = 23;

struct ExGradeLine {
  ExGradeOptionType type = ExGradeOptionType::kStr;
  uint8_t tier = 0;
};

struct ExGradeLines {
  std::array<ExGradeLine, constants::kMaxExGradeLines> lines{};
  uint8_t count = 0;

  [[nodiscard]] std::span<const ExGradeLine> all() const {
    return std::span(lines).first(count);
  }
};

[[nodiscard]] std::string_view ExGradeOptionTypeName(ExGradeOptionType type);

// Nullopt when a group is not a line the server writes
[[nodiscard]] std::optional<ExGradeLines> DecodeExGradeOption(
    int64_t ex_grade_option);
[[nodiscard]] int64_t EncodeExGradeOption(const ExGradeLines& lines);

// What the line adds to each of its fields, 0 when it cannot roll there
[[nodiscard]] int32_t GetExGradeLineValue(const ExGradeLine& line,
                                          const wz::ItemTemplate& equip_item);

// False, with the equip unchanged, when a field would pass its type's maximum
[[nodiscard]] bool ReplaceExGradeLines(const ExGradeLines& removed,
                                       const ExGradeLines& added,
                                       const wz::ItemTemplate& equip_item,
                                       ItemSlotEquipBase& equip);

[[nodiscard]] ExGradeLines RollExGradeLines(const wz::ItemTemplate& flame,
                                            const wz::ItemTemplate& equip_item,
                                            util::Rng& rng);

// A CP 204 flame that passed CheckUpgradeToExItemEquipItem
[[nodiscard]] std::expected<UpgradeOutcome, std::string_view>
UseExItemUpgradeItem(const wz::ItemTemplate& flame, const UpgradeTarget& target,
                     util::Rng& rng);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_EX_GRADE_OPTION_H_
