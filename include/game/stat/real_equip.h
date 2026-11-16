#ifndef LONEMS_GAME_STAT_REAL_EQUIP_H_
#define LONEMS_GAME_STAT_REAL_EQUIP_H_

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "wz/item_info.h"

namespace lonems::game::character {
class CharacterData;
}
namespace lonems::wz {
class ItemOptionLevelData;
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::stat {

class TemporaryStats;
struct PassiveSkillData;

// Normal and cash body parts 1 to 65, the range BasicStat::SetFrom walks
inline constexpr int16_t kMaxStatBodyPart = 65;
inline constexpr size_t kMaxEquippedItems =
    size_t{2} * static_cast<size_t>(kMaxStatBodyPart);
// Distinct sets a full equip can wear at once
inline constexpr size_t kMaxEquippedSetItems = kMaxEquippedItems;
// The NonBPEquip arrays get_real_equip writes (CWvsContext +26340)
inline constexpr size_t kNonBpEquipArrayCount = 9;
// 4 + 5 + 7 + 5 + 25 + 14 + 6 + 3 + 1 slots
inline constexpr size_t kMaxNonBpEquippedItems = 70;
// Mob categories and elements, the Additional tables' size
inline constexpr size_t kAdditionalTableSize = 9;

// KMST FIELDTYPE_PVP: item options count for nothing in this field type
inline constexpr int32_t kFieldTypePvp = 36;

// What item options depend on besides the items themselves
struct ItemOptionContext {
  // Unix millis, for the cash item option expiry
  int64_t now = 0;
  // The user's field type, 0 with no field
  int32_t field_type = 0;
  // n of CTS DispelItemOption (SecondaryStat +5820)
  int32_t dispel_item_option = 0;
  // n of CTS DispelItemOptionByField (SecondaryStat +5856)
  int32_t dispel_item_option_by_field = 0;
  // n of CTS RideVehicle: a 190xxxx mount makes the taming mob parts count
  int32_t ride_vehicle_id = 0;
};

// The ItemOption.img nodes of an equip's lines and soul, nullptr for none
struct EquippedItemOptions {
  std::array<const wz::ItemOptionLevelData*, item::kPotentialOptionCount>
      lines{};
  const wz::ItemOptionLevelData* soul = nullptr;
  // Nebulites of filled sockets, GW_ItemSlotEquip::IsSocketStateSet 0x6DAC00
  std::array<const wz::ItemOptionLevelData*, item::kEquipSocketCount> sockets{};
  // GetPotentialOptionLines of the equip
  uint8_t first_line = 0;
  uint8_t last_line = 0;
};

struct EquippedItem {
  const item::ItemSlotEquip* equip = nullptr;
  // nullptr for an item Item.wz does not have
  const wz::ItemTemplate* item = nullptr;
  // The body part, or the kEquip position of a NonBP item
  int16_t part = 0;
  // -part, -(100 + part) or NonBP (-10 for a Zero beta's part 11)
  int16_t position = 0;
  bool cash = false;
  // A Zero in beta form ignores its cash parts but the pet wear ones
  bool zero_beta_hidden = false;
  EquippedItemOptions options;
};

// One worn NonBPEquip item. real is false once get_real_equip took it off
struct NonBpEquippedItem {
  EquippedItem worn;
  uint8_t array = 0;
  bool real = false;
};

// CharacterData +3459 .. +3519, Additional::STAT_INC summed
struct AdditionalStatInc {
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  int32_t pad = 0;
  int32_t mad = 0;
  int32_t pdd = 0;
  int32_t mdd = 0;
  int32_t acc = 0;
  int32_t eva = 0;
  int32_t speed = 0;
  int32_t jump = 0;
  int32_t mhp = 0;
  int32_t mmp = 0;
  int32_t mhp_r = 0;
  int32_t mmp_r = 0;
};

// One CharacterData Additional aSkill entry (+3367)
struct AdditionalSkill {
  int32_t skill_id = 0;
  int32_t level = 0;
};

// CharacterData +3527: per DamageByEquipUpgrade group, the worn items' nCUC
struct EquipUpgradeCounts {
  std::array<int32_t, wz::kMaxDamageByEquipUpgradeGroups> count{};
  // CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0: listed item worn, even at 0
  std::array<bool, wz::kMaxDamageByEquipUpgradeGroups> worn{};

  void Add(const uint8_t group, const int32_t cuc) {
    if (group < count.size()) {
      count[group] += cuc;
      worn[group] = true;
    }
  }
  // ZMap_ZXStringKey_GetAt 0x925B40 by group name, nullopt when none is worn
  [[nodiscard]] std::optional<int32_t> Find(const uint8_t group) const {
    if (group >= count.size() || !worn[group]) {
      return std::nullopt;
    }
    return count[group];
  }
};

// CharacterData +3367 .. +3527, rebuilt by ValidateAdditionalItemEffect
struct AdditionalItemEffect {
  std::array<AdditionalSkill, kMaxStatBodyPart> skill_entries{};
  size_t skill_count = 0;
  // +3371, indexed by the mob's category (1 .. 8 written)
  std::array<int32_t, kAdditionalTableSize> mob_category_damage{};
  // +3407, indexed by the element
  std::array<int32_t, kAdditionalTableSize> elem_boost{};
  int32_t critical_prob = 0;
  int32_t critical_damage = 0;
  int32_t boss_prob = 0;
  int32_t boss_damage = 0;
  AdditionalStatInc stat_inc;
  // +3523, read against get_rand(100, 0) by the melee senders
  int32_t knockback_prob = 0;
  // A worn item with an elemBoost block, whose client lookup is not traced
  bool unread_elem_boost = false;
  EquipUpgradeCounts equip_upgrade;

  [[nodiscard]] std::span<const AdditionalSkill> skills() const {
    return std::span(skill_entries).first(skill_count);
  }
};

// ValidateAdditionalItemEffect 0x169E300: raw parts, requirements unchecked
[[nodiscard]] AdditionalItemEffect ValidateAdditionalItemEffect(
    const character::CharacterData& character, int64_t now);

struct EquippedItems {
  // The real normal parts in part order, then the real cash parts
  std::array<EquippedItem, kMaxEquippedItems> items{};
  size_t count = 0;
  // The worn normal parts not in items, which the attack scan still reads
  std::array<EquippedItem, kMaxStatBodyPart> left_out_items{};
  size_t left_out_count = 0;
  // The raw NonBP items in array and slot order
  std::array<NonBpEquippedItem, kMaxNonBpEquippedItems> non_bp_items{};
  size_t non_bp_count = 0;
  // CharacterData::CheckBitsCase 0x6CFAE0
  bool bits_case = false;
  // The part 65 slot expiry (CharacterData +1759) has passed
  bool pendant_expired = false;
  // The Additional STAT_INC block the stat passes add
  AdditionalStatInc stat_inc;
  // A worn elemBoost item (ValidateAdditionalItemEffect)
  bool unread_elem_boost = false;
  const character::CharacterData* character = nullptr;

  [[nodiscard]] std::span<const EquippedItem> view() const {
    return std::span(items).first(count);
  }
  [[nodiscard]] std::span<const EquippedItem> left_out() const {
    return std::span(left_out_items).first(left_out_count);
  }
  [[nodiscard]] std::span<const NonBpEquippedItem> non_bp() const {
    return std::span(non_bp_items).first(non_bp_count);
  }
  [[nodiscard]] const EquippedItem* Find(int16_t part, bool cash) const;
};

// What get_real_equip 0xD25840 reads besides the items, nullptr for none
struct RealEquipInput {
  const character::CharacterData& character;
  const TemporaryStats* temporary = nullptr;
  const PassiveSkillData* psd = nullptr;
  const AdditionalItemEffect* additional = nullptr;
  ItemOptionContext options;
  inventory::LeftOutEquips left_out{};
};

// get_real_equip 0xD25840: drops refused items until nothing more comes off
[[nodiscard]] EquippedItems GetRealEquip(const RealEquipInput& input);
// The same with no buffs or passives, the Additional block built from now
[[nodiscard]] EquippedItems GetRealEquip(
    const character::CharacterData& character, int64_t now);

// CharacterData::GetEqpLevMinus 0x6B4F40: QuestEx 12300-12320 level cut
[[nodiscard]] int32_t GetEqpLevMinus(const character::CharacterData& character,
                                     int16_t part, int32_t item_id);
// CharacterData::CheckBitsCase 0x6CFAE0
[[nodiscard]] bool CheckBitsCase(const character::CharacterData& character);

struct EquippedSetItem {
  const wz::SetItemInfo* info = nullptr;
  int32_t count = 0;
};

struct EquippedSetItems {
  std::array<EquippedSetItem, kMaxEquippedSetItems> sets{};
  size_t count = 0;

  [[nodiscard]] std::span<const EquippedSetItem> view() const {
    return std::span(sets).first(count);
  }
  [[nodiscard]] const EquippedSetItem* Find(int32_t set_item_id) const;
};

// CheckEquippedSetItem 0x1691E90: real parts, jokers, pets and NonBP arrays
[[nodiscard]] EquippedSetItems CheckEquippedSetItem(
    const character::CharacterData& character, const EquippedItems& equipped);
[[nodiscard]] EquippedSetItems CheckEquippedSetItem(
    const EquippedItems& equipped);

// Effect n of a set applies once n parts are worn, for n = 1 .. 67
template <typename Visit>
void ForEachActiveSetEffect(const EquippedSetItems& sets, Visit visit) {
  for (const EquippedSetItem& set : sets.view()) {
    for (const wz::SetItemEffect& effect : set.info->effects) {
      if (effect.count <= set.count) {
        visit(set, effect);
      }
    }
  }
}

// CUserLocal::ValidateSkillBonus 0x14CF8F0 at 0x14D0454: active set incAllskill
[[nodiscard]] int32_t GetSetItemAllSkillBonus(const EquippedSetItems& sets);

// IsDisabledSetItemSkill 0x16DBB80: its set has fewer parts than it needs
[[nodiscard]] bool IsDisabledSetItemSkill(const EquippedSetItems& sets,
                                          const wz::SkillEntry& skill);

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_REAL_EQUIP_H_
