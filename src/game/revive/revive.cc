#include "game/revive/revive.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/constants/boss/boss_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"

namespace lonems::game::revive {

namespace {

using inventory::InventoryType;

// get_cashslot_item_type 0x55A1D0: id / 10000 513 is the Safety Charm group
constexpr int32_t kSafetyCharmGroup = 513;
constexpr int32_t kCashSlotGroupDivisor = 10000;
// get_cashslot_item_type 0x55A1D0 type 111, outside the 513 type 7 group
constexpr int32_t kBuffFreezerItemId = 5133000;
// get_cashslot_item_type 0x55A1D0 type 121, outside the 513 type 7 group
constexpr int32_t kType121ItemId = 5134000;

// is_upgradetomb_usable_field 0x63E390: the field types it refuses
constexpr auto kNoUpgradeTombFieldTypes =
    std::to_array<int32_t>({1, 3, 4, 5, 7, 10, 11, 73, 96, 109});

struct FieldIdRange {
  int32_t first = 0;
  int32_t last = 0;
};

constexpr auto kNoUpgradeTombFields = std::to_array<FieldIdRange>({
    {.first = 900000000, .last = 999999999},
    {.first = 200090000, .last = 200090999},
    {.first = 390000000, .last = 390999999},
    {.first = 350000000, .last = 350099999},
    {.first = 401060100, .last = 401060100},
    {.first = 401060200, .last = 401060200},
    {.first = 272020200, .last = 272020200},
    {.first = 272020210, .last = 272020210},
    {.first = 401060300, .last = 401060398},
    {.first = 301050200, .last = 301050209},
    {.first = 301050300, .last = 301050304},
    {.first = 689898600, .last = 689898699},
});

bool IsExpired(const item::ItemSlotBase& base, const int64_t now) {
  return base.date_expire != 0 && base.date_expire <= now;
}

template <typename Predicate>
std::optional<HeldItem> FindCashItem(const character::CharacterData& character,
                                     const int64_t now,
                                     const Predicate& predicate) {
  const inventory::Inventory& inventory =
      character.inventory(InventoryType::kCash);
  std::optional<HeldItem> found;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    const inventory::InventoryItem* slot = inventory.Find(position);
    const auto* bundle = slot != nullptr
                             ? std::get_if<item::ItemSlotBundle>(&slot->item)
                             : nullptr;
    if (bundle == nullptr || bundle->number == 0 ||
        !predicate(bundle->base.item_id) || IsExpired(bundle->base, now) ||
        inventory.held(position) != 0) {
      continue;
    }
    if (!found) {
      found = HeldItem{.position = position,
                       .item_id = bundle->base.item_id,
                       .date_expire = bundle->base.date_expire,
                       .count = 0};
    }
    if (bundle->base.item_id == found->item_id) {
      found->count += bundle->number;
    }
  }
  return found;
}

}  // namespace

bool IsSafetyCharmItem(const int32_t item_id) {
  return item_id / kCashSlotGroupDivisor == kSafetyCharmGroup &&
         item_id != kBuffFreezerItemId && item_id != kType121ItemId;
}

bool IsBuffProtectorItem(const int32_t item_id) {
  return item_id == kBuffFreezerItemId;
}

std::optional<HeldItem> FindSafetyCharm(
    const character::CharacterData& character, const int64_t now) {
  return FindCashItem(character, now, IsSafetyCharmItem);
}

std::optional<HeldItem> FindBuffProtector(
    const character::CharacterData& character, const int64_t now) {
  return FindCashItem(character, now, IsBuffProtectorItem);
}

std::optional<HeldItem> FindUpgradeTomb(
    const character::CharacterData& character, const int64_t now) {
  if (std::optional<HeldItem> pass =
          FindCashItem(character, now, [](const int32_t item_id) {
            return item_id == kPremiumUpgradeTombItemId;
          })) {
    return pass;
  }
  return FindCashItem(character, now, [](const int32_t item_id) {
    return item_id == kUpgradeTombItemId;
  });
}

bool IsUpgradeTombUsableField(const int32_t field_type,
                              const int32_t field_id) {
  if (std::ranges::contains(kNoUpgradeTombFieldTypes, field_type)) {
    return false;
  }
  return std::ranges::none_of(
      kNoUpgradeTombFields, [field_id](const FieldIdRange& range) {
        return field_id >= range.first && field_id <= range.last;
      });
}

std::optional<std::string_view> FindDeathCountUpgradeTombRefusal(
    const UpgradeTombDeathCount& death_count, const int32_t field_type) {
  if (death_count.death_count_info_open) {
    return "the death count window offers only OK";
  }
  if (death_count.remain_life_open &&
      field_type == constants::kRemainLifeType45FieldType &&
      death_count.remain_life_deaths ==
          constants::kRemainLifeNoWheelDeathCount) {
    return "the remaining lives window hides the Wheel at this death count";
  }
  if (death_count.out_of_lives) {
    return "no lives left in this field";
  }
  return std::nullopt;
}

}  // namespace lonems::game::revive
