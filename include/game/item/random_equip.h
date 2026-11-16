#ifndef LONEMS_GAME_ITEM_RANDOM_EQUIP_H_
#define LONEMS_GAME_ITEM_RANDOM_EQUIP_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/character_stat.h"
#include "util/rng.h"

namespace lonems::game::item {

// The Character.wz folders a random equip reward picks from
enum class RandomEquipKind : uint8_t {
  kArmor,
  kWeapon,
  kAccessory,
};

// At most this many equips one pick walks for the job and gender filter
inline constexpr size_t kMaxRandomEquipScan = 256;
// The reqLevel band below the character's level a pick draws from
inline constexpr int32_t kDefaultRandomEquipLevelSpan = 10;

[[nodiscard]] std::optional<RandomEquipKind> ParseRandomEquipKind(
    std::string_view name);
// Sorts every tradable, non-cash equip with a reqLevel by kind. Once, at boot
void InitRandomEquipPool();
// One wearable with reqLevel in [min, max], else in the band's highest below
[[nodiscard]] std::optional<int32_t> PickRandomEquip(
    RandomEquipKind kind, int32_t min_level, int32_t max_level, int32_t job,
    character::Gender gender, util::Rng& rng);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_RANDOM_EQUIP_H_
