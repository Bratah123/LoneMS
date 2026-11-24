#ifndef LONEMS_GAME_ITEM_ITEM_SLOT_H_
#define LONEMS_GAME_ITEM_ITEM_SLOT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <variant>

#include "game/android/android_info.h"
#include "game/constants/companion/pet_constants.h"
#include "net/packet.h"

namespace lonems::game::item {

// GW_ItemSlotBase::CreateItem 0x6BEB90: the type byte before every item
enum class ItemSlotType : uint8_t {
  kEquip = 1,
  kBundle = 2,
  kPet = 3,
};

// GW_ItemSlotEquip / GW_ItemSlotBundle sTitle and GW_ItemSlotPet sPetName
inline constexpr size_t kItemTitleLength = 13;
// GW_ItemSlotEquip RawDecode 0x6C98C0: seven u16 potential option lines
inline constexpr size_t kEquipOptionCount = 7;
// RawDecode 0x6C98C0: three u16 sockets after the socket state
inline constexpr size_t kEquipSocketCount = 3;
// GW_ItemSlotEquip::GetPotentialOption 0x922D60: three main, three bonus
inline constexpr size_t kPotentialOptionCount = 6;
inline constexpr size_t kMainPotentialOptionCount = 3;
// GW_CashItemOption::Decode 0x6B4A40: three u32 anOption
inline constexpr size_t kCashItemOptionCount = 3;

// GW_ItemSlotBase::GW_ItemSlotBase 0x6BC6D0 -> nBagIndex, a bag not opened
inline constexpr int32_t kNoBagIndex = -1;

struct ItemSlotBase {
  int32_t item_id = 0;
  int64_t cash_item_sn = 0;
  int64_t date_expire = 0;
  int32_t bag_index = kNoBagIndex;

  [[nodiscard]] bool IsCashItem() const { return cash_item_sn != 0; }
  // A date_expire of 0 never expires
  [[nodiscard]] bool IsExpired(const int64_t now_unix_millis) const {
    return date_expire != 0 && date_expire <= now_unix_millis;
  }

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

struct ItemSlotEquipBase {
  uint8_t ruc = 0;
  uint8_t cuc = 0;
  int16_t str = 0;
  int16_t dex = 0;
  int16_t int_ = 0;
  int16_t luk = 0;
  int16_t max_hp = 0;
  int16_t max_mp = 0;
  int16_t pad = 0;
  int16_t mad = 0;
  int16_t pdd = 0;
  int16_t mdd = 0;
  int16_t acc = 0;
  int16_t eva = 0;
  int16_t craft = 0;
  int16_t speed = 0;
  int16_t jump = 0;
  int16_t attribute = 0;
  uint8_t level_up_type = 0;
  uint8_t level = 0;
  int64_t exp = 0;
  int32_t durability = -1;
  int32_t iuc = 0;
  int16_t pvp_damage = 0;
  uint8_t reduce_req = 0;
  int16_t special_attribute = 0;
  int32_t durability_max = -1;
  uint8_t inc_req = 0;
  uint8_t growth_enchant = 0;
  uint8_t ps_enchant = 0;
  uint8_t bdr = 0;
  uint8_t imdr = 0;
  uint8_t dam_r = 0;
  uint8_t stat_r = 0;
  uint8_t cuttable = 0;
  int64_t ex_grade_option = 0;
  int32_t item_state = 0;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct ItemSlotEquipOpt {
  uint8_t grade = 0;
  uint8_t chuc = 0;
  std::array<uint16_t, kEquipOptionCount> options{};
  int16_t socket_state = 0;
  std::array<uint16_t, kEquipSocketCount> sockets{};
  int16_t soul_option_id = 0;
  int16_t soul_socket_id = 0;
  uint16_t soul_option = 0;
};

// GW_CashItemOption::GetCashItemOptionType 0x6AC390: option id / 1000
inline constexpr int32_t kCashItemOptionTypeDivisor = 1000;

// What BasicStat::ApplyCashItemOption 0xD0A200 / SecondaryStat's 0xD09670 raise
enum class CashItemOptionType : int32_t {
  kInt = 11,
  kDex = 12,
  kStr = 13,
  kLuk = 14,
  kPad = 21,
  kMad = 22,
  kPdd = 31,
  kMdd = 32,
  kAcc = 41,
  kEva = 42,
  kJump = 43,
  kSpeed = 44,
};

struct CashItemOption {
  int64_t cash_item_sn = 0;
  int64_t expire_date = 0;
  int32_t grade = 0;
  std::array<int32_t, kCashItemOptionCount> options{};

  [[nodiscard]] static CashItemOptionType GetCashItemOptionType(
      const int32_t option) {
    return static_cast<CashItemOptionType>(option / kCashItemOptionTypeDivisor);
  }
  // GW_CashItemOption::GetCashItemOptionValue 0x6AC3B0
  [[nodiscard]] static int32_t GetCashItemOptionValue(const int32_t option) {
    return option % kCashItemOptionTypeDivisor;
  }
  // ApplyCashItemOption 0xD0A200 / 0xD09670 apply anOption before ftExpireDate
  [[nodiscard]] bool IsActive(const int64_t now) const {
    return expire_date > now;
  }

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_ItemSlotEquip::GetGrade 0x6BCCF0: the low nibble of nGrade is the rank
inline constexpr uint8_t kRankMask = 0xF;
// 0x6BCCD0 reads nGrade bit 4
inline constexpr uint8_t kReleasedGrade = 0x10;
// GetAdditionalGrade 0x6BCDB0: line 3 below 10 is a hidden bonus rank
inline constexpr uint16_t kAdditionalGradeLineMin = 10;
// The same function grades a revealed line 3 by id / 10000
inline constexpr uint16_t kOptionGradeDivisor = 10'000;
// 0x6BCCB0: bit 5 of nGrade hides the bonus lines
inline constexpr uint8_t kAdditionalHiddenGrade = 0x20;
// 0x6BCF70 reads bit 7 of nSpecialAttribute
inline constexpr int16_t kVestigeSpecialAttribute = 0x80;
// CheckUpgradeToExItemEquipItem 0x70E860 bit 3, KMST IsItemExtended
inline constexpr int16_t kItemExtendedSpecialAttribute = 0x8;
// 0x922D10: nAttribute 0x800 gives cube option level 2, 0x400 gives 1
inline constexpr int16_t kCubeExOptLv2Attribute = 0x800;
inline constexpr int16_t kCubeExOptLv1Attribute = 0x400;
// GW_ItemSlotEquip::SetProtected 0x6BD070 sets bit 0, the item seal
inline constexpr int16_t kProtectedAttribute = 0x1;
// GW_ItemSlotEquip::IsBindedItem 0x6BCAF0 reads bit 3: not tradeable
inline constexpr int16_t kBindedAttribute = 0x8;
// GW_ItemSlotEquip vtable 0x1ADA2E8 +36 IsBarrierEffectApplied
inline constexpr int16_t kBarrierAttribute = 0x100;
// The same vtable +40 IsLuckyDayEffectApplied
inline constexpr int16_t kLuckyDayAttribute = 0x200;
// GW_ItemSlotEquip::ResetNonCombatStatExpUpItem 0x6BD330 sets bit 5
inline constexpr int16_t kNonCombatStatExpUpResetAttribute = 0x20;
// The same vtable +44 IsAppliedAccountShareTag
inline constexpr int16_t kAccountShareTagAttribute = 0x1000;
// The same vtable +48 IsRUCBarrierApplied
inline constexpr int16_t kRucBarrierAttribute = 0x2000;
// The same vtable +52 IsScrollBarrierApplied
inline constexpr int16_t kScrollBarrierAttribute = 0x4000;
// The same vtable +56 IsReturnEffectApplied, the sign bit of nAttribute
inline constexpr int16_t kReturnEffectAttribute = static_cast<int16_t>(0x8000U);
// GW_ItemSlotEquip::IsItemStateBit7Set 0x70A3A0: upgrade count reset was used
inline constexpr int32_t kRucInnocentUsedItemState = 0x80;
// IsAmazingHyperUpgradeUsed 0x6AFE40: stars without it block Star Force
inline constexpr int32_t kHyperUpgradeItemState = 0x100;
// The same function: either bit also marks the stars as amazing
inline constexpr int32_t kAmazingHyperUpgradeItemStates = 0x600;
// GW_ItemSlotEquip::GetIUC 0x6BCD10 vtable +332: nIUC low byte, hammers used
inline constexpr int32_t kIucUsedMask = 0xFF;
// GetPSEnchantID 0x6BCEB0: the scroll id is this plus the nPSEnchant byte
inline constexpr int32_t kPsEnchantItemBase = 2048599;
// The same function takes 100 off a byte above 100
inline constexpr int32_t kPsEnchantByteWrap = 100;

struct ItemSlotEquip {
  uint8_t donor_slots = 0;
  ItemSlotBase base;
  int64_t sn = 0;
  std::string title;
  int64_t equipped_at = 0;
  int32_t prev_bonus_exp_rate = -1;
  ItemSlotEquipBase item;
  ItemSlotEquipOpt option;
  CashItemOption cash_item_option;
  // An android item's look, not part of RawEncode
  android::AndroidInfo android;

  [[nodiscard]] int32_t LookItemId() const;
  [[nodiscard]] bool SetLookItemId(int32_t look_id);

  // GW_ItemSlotEquip::IsReleased (vtable +324, 0x6BCCD0)
  [[nodiscard]] bool IsReleased() const {
    return (option.grade & kReleasedGrade) != 0;
  }
  // GW_ItemSlotEquip::IsAdditionalReleased (vtable +316, 0x6BCCB0)
  [[nodiscard]] bool IsAdditionalReleased() const {
    return (option.grade & kAdditionalHiddenGrade) == 0;
  }
  // GW_ItemSlotEquip::GetGrade (vtable +184, 0x6BCCF0)
  [[nodiscard]] uint8_t GetGrade() const { return option.grade & kRankMask; }
  // GW_ItemSlotEquip::GetAdditionalGrade (vtable +212, 0x6BCDB0)
  [[nodiscard]] int32_t GetAdditionalGrade() const {
    const uint16_t line = option.options[kMainPotentialOptionCount];
    return line >= kAdditionalGradeLineMin ? line / kOptionGradeDivisor : line;
  }
  // GW_ItemSlotEquip::IsAdditionalOPT 0x6BCD80
  [[nodiscard]] bool IsAdditionalOpt() const {
    return option.options[kMainPotentialOptionCount] != 0;
  }
  // GW_ItemSlotEquip::IsVestige 0x6BCF70
  [[nodiscard]] bool IsVestige() const {
    return (item.special_attribute & kVestigeSpecialAttribute) != 0;
  }
  [[nodiscard]] bool HasAttribute(const int16_t bit) const {
    return (item.attribute & bit) != 0;
  }
  // GW_ItemSlotEquip vtable +8 IsProtectedItem
  [[nodiscard]] bool IsProtectedItem() const {
    return HasAttribute(kProtectedAttribute);
  }
  // GW_ItemSlotEquip vtable +28 IsNonCombatStatExpUpItem 0x6BCB10
  [[nodiscard]] bool IsNonCombatStatExpUpItem() const {
    return !HasAttribute(kNonCombatStatExpUpResetAttribute);
  }
  // GW_ItemSlotEquip::ResetNonCombatStatExpUpItem 0x6BD330
  void ResetNonCombatStatExpUpItem() {
    item.attribute = static_cast<int16_t>(item.attribute |
                                          kNonCombatStatExpUpResetAttribute);
  }
  // GW_ItemSlotEquip vtable +332 GW_ItemSlotEquip::GetIUC 0x6BCD10
  [[nodiscard]] int32_t GetIucUsed() const { return item.iuc & kIucUsedMask; }
  // GW_ItemSlotEquip::GetCubeExOptLv 0x922D10
  [[nodiscard]] int32_t GetCubeExOptLv() const {
    if ((item.attribute & kCubeExOptLv2Attribute) != 0) {
      return 2;
    }
    return (item.attribute & kCubeExOptLv1Attribute) != 0 ? 1 : 0;
  }
  // GW_ItemSlotEquip::GetPotentialOption 0x922D60, line 0 to 5
  [[nodiscard]] int32_t GetPotentialOption(const size_t line) const {
    return line < kPotentialOptionCount ? option.options[line] : 0;
  }
  // GW_ItemSlotEquip::GetPSEnchantID 0x6BCEB0, 0 when not enchanted
  [[nodiscard]] int32_t GetPsEnchantId() const {
    const int32_t enchant = item.ps_enchant;
    if (enchant == 0) {
      return 0;
    }
    return kPsEnchantItemBase + (enchant > kPsEnchantByteWrap
                                     ? enchant - kPsEnchantByteWrap
                                     : enchant);
  }

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

struct ItemSlotBundle {
  ItemSlotBase base;
  uint16_t number = 1;
  std::string title;
  int16_t attribute = 0;
  int64_t sn = 0;

  [[nodiscard]] bool HasSerialNumber() const;

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

struct ItemSlotPet {
  ItemSlotBase base;
  std::string pet_name;
  uint8_t level = 1;
  int16_t tameness = 0;
  uint8_t repleteness = 0;
  int64_t date_dead = 0;
  int16_t pet_attribute = 0;
  uint16_t pet_skill = 0;
  int32_t remain_life = 0;
  int16_t attribute = 0;
  uint8_t active_state = 0;
  int32_t auto_buff_skill = 0;
  // GW_ItemSlotPet ctor 0x6BDEF0 defaults
  int32_t pet_hue = -1;
  int16_t giant_rate = 100;
  // Saved with the item, sent by LP 495. Not part of RawEncode
  std::array<int32_t, constants::kPetExceptionListMax> exception_items{};
  uint8_t exception_count = 0;

  [[nodiscard]] std::span<const int32_t> exception_list() const {
    return std::span(exception_items).first(exception_count);
  }

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

using ItemSlot = std::variant<ItemSlotEquip, ItemSlotBundle, ItemSlotPet>;

[[nodiscard]] const ItemSlotBase& Base(const ItemSlot& item);
[[nodiscard]] ItemSlotType Type(const ItemSlot& item);
// A bundle's number, 1 for an equip or a pet
[[nodiscard]] inline int32_t SlotNumber(const ItemSlot& item) {
  const auto* bundle = std::get_if<ItemSlotBundle>(&item);
  return bundle != nullptr ? bundle->number : 1;
}

// GW_ItemSlotBase::Decode 0x6C1670: type byte, then the type's RawDecode
void Encode(net::OutPacket& packet, const ItemSlot& item);
[[nodiscard]] std::optional<ItemSlot> Decode(net::InPacket& packet);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_SLOT_H_
