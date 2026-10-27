#include "game/inventory/inventory.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "wz/item_info.h"

namespace lonems::game::inventory {

const InventoryItem* Inventory::Find(const int16_t position) const {
  const std::optional<size_t> index = IndexOf(position);
  return index ? &items_[*index] : nullptr;
}

void Inventory::set_slot_count(const uint8_t slot_count) {
  slot_count_ = slot_count;
  bag_.assign(size_t{slot_count} + 1, kEmptySlot);
  sparse_.clear();
  for (size_t index = 0; index < items_.size(); ++index) {
    Link(items_[index].position, index);
  }
}

void Inventory::Put(InventoryItem item) {
  if (const std::optional<size_t> index = IndexOf(item.position)) {
    items_[*index] = std::move(item);
    return;
  }
  const int16_t position = item.position;
  items_.push_back(std::move(item));
  Link(position, items_.size() - 1);
}

bool Inventory::Remove(const int16_t position) {
  const std::optional<size_t> index = IndexOf(position);
  if (!index) {
    return false;
  }
  Unlink(position);
  const size_t last = items_.size() - 1;
  if (*index != last) {
    items_[*index] = std::move(items_[last]);
    Link(items_[*index].position, *index);
  }
  items_.pop_back();
  return true;
}

std::optional<size_t> Inventory::IndexOf(const int16_t position) const {
  if (InBag(position)) {
    const uint16_t slot = bag_[static_cast<size_t>(position)];
    return slot != kEmptySlot ? std::optional<size_t>(slot - 1) : std::nullopt;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  return found != sparse_.end() && found->position == position
             ? std::optional<size_t>(found->index)
             : std::nullopt;
}

void Inventory::Link(const int16_t position, const size_t index) {
  if (InBag(position)) {
    bag_[static_cast<size_t>(position)] = static_cast<uint16_t>(index + 1);
    return;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  if (found != sparse_.end() && found->position == position) {
    found->index = static_cast<uint16_t>(index);
    return;
  }
  sparse_.insert(found,
                 {.position = position, .index = static_cast<uint16_t>(index)});
}

void Inventory::Unlink(const int16_t position) {
  if (InBag(position)) {
    bag_[static_cast<size_t>(position)] = kEmptySlot;
    return;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  if (found != sparse_.end() && found->position == position) {
    sparse_.erase(found);
  }
}

namespace {

int32_t Number(const item::ItemSlot& item) {
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&item);
  return bundle != nullptr ? bundle->number : 1;
}

}  // namespace

int32_t GetItemCount(const character::CharacterData& character,
                     const int32_t item_id) {
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab) {
    return 0;
  }
  int32_t count = 0;
  character.inventory(*tab).ForEachItem([&](const InventoryItem& slot) {
    if (item::Base(slot.item).item_id == item_id) {
      count += Number(slot.item);
    }
  });
  return count;
}

int32_t GetSlotItemCount(const character::CharacterData& character,
                         const int32_t item_id) {
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab) {
    return 0;
  }
  const Inventory& inventory = character.inventory(*tab);
  int32_t count = 0;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    const InventoryItem* slot = inventory.Find(position);
    if (slot != nullptr && item::Base(slot->item).item_id == item_id) {
      count += Number(slot->item);
    }
  }
  return count;
}

int32_t GetEmptySlotCount(const Inventory& inventory) {
  int32_t empty = 0;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    empty += inventory.Find(position) == nullptr ? 1 : 0;
  }
  return empty;
}

namespace {

using item::BodyPart;
using item::EquipCategory;
using item::WeaponType;

// is_correct_bodypart: items without a weapon type that still go to part 11
constexpr int32_t kWeaponlessGroupA = 16;
constexpr int32_t kWeaponlessGroupB = 17;
constexpr int32_t kItemGroupDivisor100k = 100'000;

// get_job_category 0x5807A0: job % 1000 / 100, with Evan 27xx and Xenon 36xx
constexpr int32_t kEvanBranch = 27;
constexpr int32_t kXenonBranch = 36;
constexpr int32_t kEvanCategory = 2;
constexpr int32_t kXenonCategory = 4;
// IsAbleToEquipStat 0x98B1F0: GM (9) and Super GM (8) categories skip checks
constexpr int32_t kGmCategory = 9;
constexpr int32_t kSuperGmCategory = 8;
// IsAbleToEquipStat: Xenon also counts as a thief (bit 16)
constexpr int32_t kXenonExtraMask = 16;
constexpr int32_t kXenonBeginner = 3002;
// IsAbleToEquipStat: reqJob -1 means beginners only
constexpr int32_t kBeginnerOnlyReqJob = -1;

bool OneOf(const int16_t part, const std::initializer_list<BodyPart> parts) {
  return std::ranges::contains(parts, static_cast<BodyPart>(part));
}

bool Is(const int16_t part, const BodyPart body_part) {
  return static_cast<BodyPart>(part) == body_part;
}

int32_t GetJobCategory(const int32_t job) {
  if (job / 100 == kXenonBranch) {
    return kXenonCategory;
  }
  return job / 100 == kEvanBranch ? kEvanCategory : job % 1000 / 100;
}

// is_res_hybrid_job 0x63DAC0 and is_davenger_job 0x471810
bool SkipsStatRequirement(const int32_t job) {
  return job / 100 == kXenonBranch || job == kXenonBeginner || job == 3101 ||
         job == 3120 || job == 3121 || job == 3122;
}

bool IsJobAllowed(const int32_t job, const wz::ItemTemplate& item) {
  const int32_t category = GetJobCategory(job);
  int32_t mask = category != 0 ? 1 << (category - 1) : 0;
  if (job / 100 == kXenonBranch || job == kXenonBeginner) {
    mask += kXenonExtraMask;
  }
  const int32_t race = job % 10000 / 1000;
  const int32_t race_bit = race != 0 ? 1 << (race - 1) : 0;
  const int32_t req_job = item.req_job();
  const int32_t req_job2 = item.req_job2();
  return req_job == 0 || (req_job == kBeginnerOnlyReqJob && mask == 0) ||
         (req_job2 == 0 && req_job > 0 && (req_job & mask) != 0) ||
         (req_job2 > 0 && (req_job2 & race_bit) != 0 && req_job > 0 &&
          (req_job & mask) != 0);
}

}  // namespace

bool IsTwoHandWeapon(const int32_t item_id) {
  const auto type = static_cast<int32_t>(character::GetWeaponType(item_id));
  return (type >= static_cast<int32_t>(WeaponType::kThSword) &&
          type <= static_cast<int32_t>(WeaponType::kHandCannon)) ||
         type == static_cast<int32_t>(WeaponType::kKatana) ||
         type == static_cast<int32_t>(WeaponType::kFan) ||
         type == static_cast<int32_t>(WeaponType::kBigSword) ||
         type == static_cast<int32_t>(WeaponType::kLongSword);
}

bool IsCorrectBodyPart(const int32_t item_id, const int16_t part,
                       const character::Gender gender,
                       const bool zero_sub_weapon) {
  const auto category = static_cast<EquipCategory>(item::ItemSubType(item_id));
  if (category != EquipCategory::kEmblem && category != EquipCategory::kBits) {
    // is_correct_bodypart 0x582000 checks FP_WEAPON as a male wearer
    const character::Gender wearer =
        Is(part, BodyPart::kFpWeapon) ? character::Gender::kMale : gender;
    const character::Gender item_gender = character::GetGenderFromId(item_id);
    if (wearer != character::Gender::kNone &&
        item_gender != character::Gender::kNone && item_gender != wearer) {
      return false;
    }
  }
  using enum BodyPart;
  switch (category) {
    case EquipCategory::kCap:
      return OneOf(part, {kCap, kAndroidCap, kDressUpCap, kZeroCap});
    case EquipCategory::kFaceAccessory:
      return OneOf(part,
                   {kFaceAcc, kAndroidFaceAcc, kDressUpFaceAcc, kZeroFaceAcc});
    case EquipCategory::kEyeAccessory:
      return OneOf(part, {kEyeAcc, kZeroEyeAcc});
    case EquipCategory::kEarrings:
      return OneOf(part, {kEarAcc, kZeroEarAcc});
    case EquipCategory::kCoat:
    case EquipCategory::kLongcoat:
      return OneOf(part, {kClothes, kAndroidClothes, kZeroClothes});
    case EquipCategory::kPants:
      return OneOf(part, {kPants, kAndroidPants, kZeroPants});
    case EquipCategory::kShoes:
      return OneOf(part, {kShoes, kAndroidShoes, kZeroShoes});
    case EquipCategory::kGlove:
      return OneOf(part,
                   {kGloves, kAndroidGloves, kDressUpGloves, kZeroGloves});
    case EquipCategory::kShield:
    case EquipCategory::kKatara:
    case EquipCategory::kSecondary:
      return Is(part, kShield);
    case EquipCategory::kCape:
      return OneOf(part, {kCape, kAndroidCape, kDressUpCape, kZeroCape});
    case EquipCategory::kRing:
      return OneOf(part,
                   {kRing1, kRing2, kRing3, kRing4, kZeroRing1, kZeroRing2});
    case EquipCategory::kPendant:
      return OneOf(part, {kPendant, kPendant2, kZeroPendant1, kZeroPendant2});
    case EquipCategory::kBelt:
      return Is(part, kBelt);
    case EquipCategory::kMedal:
      return Is(part, kMedal);
    case EquipCategory::kShoulder:
      return Is(part, kShoulder);
    case EquipCategory::kPocket:
      return Is(part, kPocket);
    case EquipCategory::kMonsterBook:
      return Is(part, kMonsterBook);
    case EquipCategory::kBadge:
      return Is(part, kBadge);
    case EquipCategory::kEmblem:
      return Is(part, kEmblem);
    case EquipCategory::kTotem:
      return OneOf(part, {kTotem, kTotem2, kTotem3});
    case EquipCategory::kZeroSecondary:
      return zero_sub_weapon ? OneOf(part, {kShield, kWeapon})
                             : Is(part, kShield);
    case EquipCategory::kMechanicEngine:
      return Is(part, kMechanicEngine);
    case EquipCategory::kMechanicArm:
      return Is(part, kMechanicArm);
    case EquipCategory::kMechanicLeg:
      return Is(part, kMechanicLeg);
    case EquipCategory::kMechanicFrame:
      return Is(part, kMechanicFrame);
    case EquipCategory::kMechanicTransister:
      return Is(part, kMechanicTransister);
    case EquipCategory::kAndroid:
      return Is(part, kAndroid);
    case EquipCategory::kMachineHeart:
      return OneOf(part, {kMachineHeart, kEmblem});
    case EquipCategory::kBits:
      return part >= static_cast<int16_t>(kBits) &&
             part <= static_cast<int16_t>(kBitsLast);
    case EquipCategory::kPetEquip:
      return OneOf(part, {kPetWear, kPetWear2, kPetWear3});
    case EquipCategory::kMonsterBattleCap:
      return Is(part, kMonsterBattleCap);
    case EquipCategory::kMonsterBattleClothes:
      return Is(part, kMonsterBattleClothes);
    case EquipCategory::kMonsterBattleGloves:
      return Is(part, kMonsterBattleGloves);
    case EquipCategory::kMonsterBattleShoes:
      return Is(part, kMonsterBattleShoes);
    case EquipCategory::kMonsterBattleCape:
      return Is(part, kMonsterBattleCape);
    case EquipCategory::kMonsterBattleWeapon:
      return Is(part, kMonsterBattleWeapon);
    case EquipCategory::kTamingMob:
      return Is(part, kTamingMob);
    case EquipCategory::kSaddle:
      return Is(part, kSaddle);
    case EquipCategory::kMobEquip:
      return Is(part, kMobEquip);
    case EquipCategory::kDragonCap:
      return Is(part, kDragonCap);
    case EquipCategory::kDragonPendant:
      return Is(part, kDragonPendant);
    case EquipCategory::kDragonWing:
      return Is(part, kDragonWing);
    case EquipCategory::kDragonShoes:
      return Is(part, kDragonShoes);
    default:
      break;
  }
  const WeaponType type = character::GetWeaponType(item_id);
  if (type == WeaponType::kNone &&
      item_id / kItemGroupDivisor100k != kWeaponlessGroupA &&
      item_id / kItemGroupDivisor100k != kWeaponlessGroupB) {
    return false;
  }
  if (type == WeaponType::kFan) {
    return OneOf(part, {kWeapon, kFpWeapon});
  }
  return OneOf(part, {kWeapon, kZeroWeapon});
}

bool CanEquip(const character::CharacterData& character,
              const wz::ItemTemplate& item, const item::ItemSlotEquip& equip) {
  const character::CharacterStat& stat = character.character_stat();
  const int32_t job = stat.job;
  const int32_t category = GetJobCategory(job);
  if (category == kGmCategory || category == kSuperGmCategory) {
    return true;
  }
  const auto gender = static_cast<character::Gender>(stat.gender);
  const character::Gender item_gender =
      character::GetGenderFromId(item.item_id());
  if (gender != character::Gender::kNone &&
      item_gender != character::Gender::kNone && item_gender != gender) {
    return false;
  }
  const int32_t req_level =
      item.req_level() + equip.item.inc_req - equip.item.reduce_req;
  if (std::cmp_less(stat.level, req_level) || !IsJobAllowed(job, item)) {
    return false;
  }
  if (SkipsStatRequirement(job)) {
    return true;
  }
  return stat.str >= item.req_str() && stat.dex >= item.req_dex() &&
         stat.int_ >= item.req_int() && stat.luk >= item.req_luk() &&
         (item.req_pop() == 0 || stat.pop >= item.req_pop());
}

}  // namespace lonems::game::inventory
