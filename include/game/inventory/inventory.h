#ifndef LONEMS_GAME_INVENTORY_INVENTORY_H_
#define LONEMS_GAME_INVENTORY_INVENTORY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::wz {
class ItemTemplate;
struct EquipItem;
}  // namespace lonems::wz

namespace lonems::game::inventory {

// CharacterData::GetItem(nTI, nPOS) 0x4AC0D0: aaItemSlot is indexed by nTI
enum class InventoryType : uint8_t {
  kHeld = 0,
  kEquip = 1,
  kConsume = 2,
  kInstall = 3,
  kEtc = 4,
  kCash = 5,
};

inline constexpr size_t kInventoryTypeCount = 6;

// Equipped items sit in kEquip at negative positions: -part for aEquipped,
// -(100 + part) for aEquipped2 (cash), -position for NonBPEquip (1000-5201)
inline constexpr int16_t kCashEquipOffset = 100;

[[nodiscard]] constexpr int16_t EquippedPosition(const item::BodyPart part,
                                                 const bool cash) {
  const auto value = std::to_underlying(part);
  return static_cast<int16_t>(-(cash ? value + kCashEquipOffset : value));
}
// NonBPEquip::Decode 0x6C4810 ranges: Zero beta parts 1500-1513
inline constexpr int16_t kZeroPartFirst = 1500;
inline constexpr int16_t kZeroPartCount = 14;
// get_bodypart_from_zeropart 0x6A03A0: zero part 1500 + index -> body part
inline constexpr std::array<int16_t, kZeroPartCount> kZeroPartBodyParts = {
    3, 1, 2, 4, 9, 5, 8, 11, 6, 7, 12, 13, 17, 65};
// NonBPEquip::Decode ranges: totems 5000-5002
inline constexpr int16_t kTotemFirst = 5000;
// NonBPEquip::Decode table 0x1AD9EB8 / 0x1AD9EDC: [first, end) per array
inline constexpr std::array<int16_t, 9> kNonBpEquipFirst = {
    1000, 1100, 1200, 1300, 1400, 1500, 5100, 5000, 5200};
inline constexpr std::array<int16_t, 9> kNonBpEquipEnd = {
    1004, 1105, 1207, 1305, 1425, 1514, 5106, 5003, 5201};
// NonBPEquip array 2, the android's costume parts 1200-1206
[[nodiscard]] constexpr bool IsAndroidCostumePart(const int16_t part) {
  return part >= kNonBpEquipFirst[2] && part < kNonBpEquipEnd[2];
}
// NonBPEquip array 7, the totem parts 5000-5002
[[nodiscard]] constexpr bool IsTotemPart(const int16_t part) {
  return part >= kNonBpEquipFirst[7] && part < kNonBpEquipEnd[7];
}
// CharacterData::IsEquiped 0x70B490 walks the normal parts 1 to 65
inline constexpr int16_t kFirstEquipedPart = 1;
inline constexpr int16_t kLastEquipedPart = 65;
// VirtualEquipInventory::Decode 0x6C2EB0: positions 20000-20023 (kEquip)
inline constexpr int16_t kVirtualEquipFirst = 20000;
inline constexpr int16_t kVirtualEquipEnd = 20024;

// CharacterData::CheckBitsCase 0x6CFAE0 -> QuestEx e and c
inline constexpr uint16_t kBitsCaseQuest = 7022;
// CUIBitsInventory::SetBitsCaseIcon 0x13FAC20 -> case item ID
inline constexpr int32_t kBitsCaseItemBase = 3090000;
// CUIBitsInventory::CanPutItemIntoSlot 0x13FC990 -> case item category
inline constexpr int32_t kBitsCaseSubtype = 309;

[[nodiscard]] int32_t ActiveBitsCaseSlots(
    const character::CharacterData& character, int64_t now);
// CharacterData::DecodeUnk1922ItemSlots 0x6C3020 0x1AD9F08: Commerci, VesselUI
inline constexpr std::array<int16_t, 2> kCommerceItemSlotFirst = {20001, 20049};
inline constexpr std::array<int16_t, 2> kCommerceItemSlotLast = {20048, 20051};
// Server layout of bag contents: position 10000 + bag * 100 + slot
inline constexpr int16_t kBagPositionBase = 10000;
inline constexpr int16_t kBagPositionStride = 100;
// BagData::Decode 0x6C2D50 keeps slots 0-11
inline constexpr int16_t kBagSlotCount = 12;
// Bag arrays per tab: aINSBagItemSlot[2] (kInstall), aETCBagItemSlot[6]
inline constexpr uint8_t kInstallBagCount = 2;
inline constexpr uint8_t kEtcBagCount = 6;
// Server layout of kHeld: ReturnEffectInfo and MemorialCubeInfo items
inline constexpr int16_t kReturnEffectItemPosition = 1;
inline constexpr int16_t kMemorialCubeItemPosition = 2;

[[nodiscard]] constexpr int16_t BagItemPosition(uint8_t bag, int16_t slot) {
  return static_cast<int16_t>(kBagPositionBase + (bag * kBagPositionStride) +
                              slot);
}

struct InventoryItem {
  int16_t position = 0;
  int64_t sn = 0;
  item::ItemSlot item;
};

class Inventory {
 public:
  [[nodiscard]] uint8_t slot_count() const { return slot_count_; }
  [[nodiscard]] size_t size() const { return items_.size(); }
  [[nodiscard]] const InventoryItem* Find(int16_t position) const;

  void set_slot_count(uint8_t slot_count);
  void Reserve(size_t count) { items_.reserve(count); }
  void Put(InventoryItem item);
  bool Remove(int16_t position);

  // A mini room offer or listing. The item stays, planners leave the slot
  [[nodiscard]] int32_t held(int16_t position) const;
  [[nodiscard]] bool has_held() const { return !held_.empty(); }
  void Hold(int16_t position, int32_t count);
  void Release(int16_t position);

  template <typename Visit>
  void ForEachItem(const Visit& visit) const {
    auto sparse = sparse_.begin();
    for (; sparse != sparse_.end() && sparse->position < 1; ++sparse) {
      visit(items_[sparse->index]);
    }
    for (size_t position = 1; position < bag_.size(); ++position) {
      if (bag_[position] != kEmptySlot) {
        visit(items_[bag_[position] - 1]);
      }
    }
    for (; sparse != sparse_.end(); ++sparse) {
      visit(items_[sparse->index]);
    }
  }

  // The first item of the main slots that passes, by ascending position
  template <typename Predicate>
  [[nodiscard]] const InventoryItem* FindIf(const Predicate& predicate) const {
    for (size_t position = 1; position < bag_.size(); ++position) {
      if (bag_[position] != kEmptySlot &&
          predicate(items_[bag_[position] - 1])) {
        return &items_[bag_[position] - 1];
      }
    }
    return nullptr;
  }

 private:
  struct SparseSlot {
    int16_t position = 0;
    uint16_t index = 0;
  };

  static constexpr uint16_t kEmptySlot = 0;

  [[nodiscard]] bool InBag(int16_t position) const {
    return position >= 1 && std::cmp_less_equal(position, slot_count_);
  }
  [[nodiscard]] std::optional<size_t> IndexOf(int16_t position) const;
  void Link(int16_t position, size_t index);
  void Unlink(int16_t position);

  struct HeldSlot {
    int16_t position = 0;
    int32_t count = 0;
  };

  uint8_t slot_count_ = 0;
  std::vector<InventoryItem> items_;
  std::vector<HeldSlot> held_;
  std::vector<uint16_t> bag_ = std::vector<uint16_t>(1, kEmptySlot);
  std::vector<SparseSlot> sparse_;
};

// CQuestMan::CheckStartDemand 0xBFA120: every copy in the tab, worn included
[[nodiscard]] int32_t GetItemCount(const character::CharacterData& character,
                                   int32_t item_id);

// Copies in the main slots and the bags, the ones a plan can take
[[nodiscard]] int32_t GetSlotItemCount(
    const character::CharacterData& character, int32_t item_id);

[[nodiscard]] bool IsItemWorn(const character::CharacterData& character,
                              int32_t item_id);

[[nodiscard]] int32_t GetEmptySlotCount(const Inventory& inventory);

// is_two_hand_weapon 0x6457C0
[[nodiscard]] bool IsTwoHandWeapon(int32_t item_id);

// is_correct_bodypart 0x582000: part is a body part, never -position
[[nodiscard]] bool IsCorrectBodyPart(int32_t item_id, int16_t part,
                                     character::Gender gender,
                                     bool zero_sub_weapon);

// CharacterData::IsEquiped 0x70B490: normal parts, then NonBPEquip::Find
[[nodiscard]] bool IsEquiped(const character::CharacterData& character,
                             int32_t item_id);

// The first normal part the item fits, an empty one first, or nullopt
[[nodiscard]] std::optional<item::BodyPart> FindWearBodyPart(
    const character::CharacterData& character, int32_t item_id);

// CItemInfo::IsAbleToEquip 0x98B420 a19 for a normal body part
inline constexpr int32_t kNormalEquipCheckPosition = -1;

// What CItemInfo::IsAbleToEquip 0x98B420 checks an equip against
struct EquipCheck {
  character::Gender gender = character::Gender::kNone;
  int32_t level = 0;
  int32_t job = 0;
  int32_t sub_job = 0;
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  int32_t pop = 0;
  int32_t pvp_grade = 0;
  // The active pet a pet equip is worn by, nullptr when there is none
  const item::ItemSlotPet* pet = nullptr;
  // The items of a16 parts 11, 53 and 54, 0 when empty
  int32_t weapon_item_id = 0;
  int32_t android_item_id = 0;
  int32_t machine_heart_item_id = 0;
  // a19: the cash body part or NonBP position, else the normal part value
  int32_t position = kNormalEquipCheckPosition;
};

// CItemInfo::IsAbleToEquip 0x98B420
[[nodiscard]] bool IsAbleToEquip(const wz::EquipItem& item,
                                 const item::ItemSlotEquip& equip,
                                 const EquipCheck& check);
[[nodiscard]] bool IsAbleToEquip(const wz::ItemTemplate& item,
                                 const item::ItemSlotEquip& equip,
                                 const EquipCheck& check);
// IsAbleToEquip compares reqSTR .. reqLUK (not GM, hybrid or Davenger jobs)
[[nodiscard]] bool ChecksEquipStats(int32_t job);
// The reqJob / reqRace part of IsAbleToEquipStat 0x98B1F0 alone
[[nodiscard]] bool IsJobAllowed(int32_t job, const wz::ItemTemplate& item);
// is_matched_itemid_gender 0x581FB0
[[nodiscard]] bool IsMatchedItemIdGender(int32_t item_id,
                                         character::Gender gender);

// CharacterData::FindActivePetItemSlotPosition 0x5B5300: the first pet in
// cash slots 1 to the slot count with nActiveState index + 1
[[nodiscard]] const item::ItemSlotPet* FindActivePet(
    const character::CharacterData& character, int32_t index);

// g_anPetWearBodyPart 0x1DFE3C8: parts 14, 30 and 38 for pets 0-2
[[nodiscard]] bool IsPetWearBodyPart(int16_t part);

// CharacterData::GetActivePetItemSlot_ForPetEquip 0x70AF00: the pet worn
// at part 14, 30 or 38
[[nodiscard]] const item::ItemSlotPet* GetActivePetForPetEquip(
    const character::CharacterData& character, int16_t part);

// EquipHelper::WearEquipItem 0x713670 checks the BasicStat totals, not the AP
struct EquipStatTotals {
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
};

// get_real_equip 0xD25840 a7 / a8: worn positions it reads as empty, 0 none
using LeftOutEquips = std::array<int16_t, 2>;

// IsAbleToEquip for an equip moved to part (cash or normal)
[[nodiscard]] bool CanEquip(const character::CharacterData& character,
                            const EquipStatTotals& stats,
                            const wz::ItemTemplate& item,
                            const item::ItemSlotEquip& equip, int16_t part,
                            bool cash);

// CItemInfo::IsUnchangeable 0x956510 bag item for the empty shield slot
[[nodiscard]] std::optional<int32_t> FindBaggedUnchangeableShield(
    const character::CharacterData& character);

}  // namespace lonems::game::inventory

#endif  // LONEMS_GAME_INVENTORY_INVENTORY_H_
