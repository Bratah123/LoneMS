#include "game/item/random_equip.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/inventory/inventory.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/string_info.h"

namespace lonems::game::item {

namespace {

struct RandomEquipEntry {
  int32_t req_level = 0;
  int32_t item_id = 0;
};

constexpr size_t kRandomEquipKindCount = 3;

using RandomEquipPool =
    std::array<std::vector<RandomEquipEntry>, kRandomEquipKindCount>;

RandomEquipPool& Pool() {
  static RandomEquipPool pool;
  return pool;
}

constexpr std::array<std::string_view, 8> kArmorFolders{
    "Cap", "Coat", "Longcoat", "Pants", "Shoes", "Glove", "Cape", "Shield"};
constexpr std::array<std::string_view, 2> kAccessoryFolders{"Accessory",
                                                            "Ring"};
constexpr std::string_view kWeaponFolder = "Weapon";

std::optional<RandomEquipKind> KindOfFolder(const std::string_view folder) {
  if (folder == kWeaponFolder) {
    return RandomEquipKind::kWeapon;
  }
  if (std::ranges::contains(kArmorFolders, folder)) {
    return RandomEquipKind::kArmor;
  }
  if (std::ranges::contains(kAccessoryFolders, folder)) {
    return RandomEquipKind::kAccessory;
  }
  return std::nullopt;
}

bool IsRewardable(const wz::ItemTemplate& item) {
  return item.req_level() > 0 && item.cash() == 0 && item.quest() == 0 &&
         item.only_() == 0 && item.trade_block() == 0 &&
         !wz::StringInfo::Get().GetItemName(item.item_id()).empty();
}

}  // namespace

std::optional<RandomEquipKind> ParseRandomEquipKind(
    const std::string_view name) {
  if (name == "armor") {
    return RandomEquipKind::kArmor;
  }
  if (name == "weapon") {
    return RandomEquipKind::kWeapon;
  }
  if (name == "accessory") {
    return RandomEquipKind::kAccessory;
  }
  return std::nullopt;
}

void InitRandomEquipPool() {
  for (std::vector<RandomEquipEntry>& kind : Pool()) {
    kind.clear();
  }
  for (const wz::ItemTemplate& item : wz::ItemInfo::Get().items()) {
    const std::optional<RandomEquipKind> kind = KindOfFolder(item.category());
    if (!kind || !IsRewardable(item)) {
      continue;
    }
    Pool()[std::to_underlying(*kind)].push_back(RandomEquipEntry{
        .req_level = item.req_level(), .item_id = item.item_id()});
  }
  for (std::vector<RandomEquipEntry>& kind : Pool()) {
    std::ranges::sort(kind, {}, &RandomEquipEntry::req_level);
    kind.shrink_to_fit();
  }
  util::LogInfo("[Item] Random equips: {} armor, {} weapons, {} accessories.",
                Pool()[std::to_underlying(RandomEquipKind::kArmor)].size(),
                Pool()[std::to_underlying(RandomEquipKind::kWeapon)].size(),
                Pool()[std::to_underlying(RandomEquipKind::kAccessory)].size());
}

std::optional<int32_t> PickRandomEquip(const RandomEquipKind kind,
                                       const int32_t min_level,
                                       const int32_t max_level,
                                       const int32_t job,
                                       const character::Gender gender,
                                       util::Rng& rng) {
  const std::vector<RandomEquipEntry>& entries =
      Pool()[std::to_underlying(kind)];
  const auto last = std::ranges::upper_bound(entries, max_level, {},
                                             &RandomEquipEntry::req_level);
  if (last == entries.begin()) {
    return std::nullopt;
  }
  // Past the highest equip of the kind, the band slides down to it
  const int32_t top = std::min(max_level, std::prev(last)->req_level);
  const auto first = std::ranges::lower_bound(
      entries, top - (max_level - min_level), {}, &RandomEquipEntry::req_level);
  if (first >= last) {
    return std::nullopt;
  }
  const auto band = static_cast<size_t>(last - first);
  const size_t scan = std::min(band, kMaxRandomEquipScan);
  const auto start =
      static_cast<size_t>(rng.Next() % static_cast<uint64_t>(band));
  for (size_t step = 0; step < scan; ++step) {
    const RandomEquipEntry& entry =
        *(first + static_cast<std::ptrdiff_t>((start + step) % band));
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(entry.item_id);
    if (item != nullptr && inventory::IsJobAllowed(job, *item) &&
        inventory::IsMatchedItemIdGender(entry.item_id, gender)) {
      return entry.item_id;
    }
  }
  return std::nullopt;
}

}  // namespace lonems::game::item
