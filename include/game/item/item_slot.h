#ifndef LONEMS_GAME_ITEM_ITEM_SLOT_H_
#define LONEMS_GAME_ITEM_ITEM_SLOT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "net/packet.h"
#include "util/cow_ptr.h"
#include "util/fixed_string.h"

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

struct ItemSlotBase {
  int64_t cash_item_sn = 0;
  int64_t date_expire = 0;
  int32_t item_id = 0;
  int32_t bag_index = 0;

  [[nodiscard]] bool IsCashItem() const { return cash_item_sn != 0; }

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

static_assert(sizeof(ItemSlotBase) == 24);

struct ItemSlotEquipBase {
  int64_t exp = 0;
  int64_t ex_grade_option = 0;
  int32_t durability = -1;
  int32_t iuc = 0;
  int32_t durability_max = -1;
  int32_t item_state = 0;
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
  int16_t pvp_damage = 0;
  int16_t special_attribute = 0;
  uint8_t ruc = 0;
  uint8_t cuc = 0;
  uint8_t level_up_type = 0;
  uint8_t level = 0;
  uint8_t reduce_req = 0;
  uint8_t inc_req = 0;
  uint8_t growth_enchant = 0;
  uint8_t ps_enchant = 0;
  uint8_t bdr = 0;
  uint8_t imdr = 0;
  uint8_t dam_r = 0;
  uint8_t stat_r = 0;
  uint8_t cuttable = 0;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

static_assert(sizeof(ItemSlotEquipBase) == 88);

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

// What BasicStat sub_D0A200 and SecondaryStat sub_D09670 raise by type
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
  // sub_D0A200 and sub_D09670 apply anOption only before ftExpireDate
  [[nodiscard]] bool IsActive(const int64_t now) const {
    return expire_date > now;
  }
  [[nodiscard]] bool IsDefault() const noexcept {
    return cash_item_sn == 0 && expire_date == 0 && grade == 0 &&
           options[0] == 0 && options[1] == 0 && options[2] == 0;
  }

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// 0x6BCCD0 reads nGrade bit 4
inline constexpr uint8_t kReleasedGrade = 0x10;
// 0x6BCCB0: bit 5 of nGrade hides the bonus lines
inline constexpr uint8_t kAdditionalHiddenGrade = 0x20;
// 0x6BCF70 reads bit 7 of nSpecialAttribute
inline constexpr int16_t kVestigeSpecialAttribute = 0x80;
// 0x922D10: nAttribute 0x800 gives cube option level 2, 0x400 gives 1
inline constexpr int16_t kCubeExOptLv2Attribute = 0x800;
inline constexpr int16_t kCubeExOptLv1Attribute = 0x400;
// GetPSEnchantID 0x6BCEB0: the scroll id is this plus the nPSEnchant byte
inline constexpr int32_t kPsEnchantItemBase = 2048599;
// The same function takes 100 off a byte above 100
inline constexpr int32_t kPsEnchantByteWrap = 100;

struct ItemSlotEquip {
  ItemSlotBase base;
  int64_t sn = 0;
  int64_t equipped_at = 0;
  util::FixedString<kItemTitleLength> title;
  util::CowPtr<CashItemOption> cash_option_;
  ItemSlotEquipBase item;
  int32_t prev_bonus_exp_rate = -1;
  ItemSlotEquipOpt option;

  [[nodiscard]] const CashItemOption& cash_item_option() const noexcept {
    static const CashItemOption kDefault{};
    return cash_option_ ? *cash_option_ : kDefault;
  }
  void set_cash_item_option(const CashItemOption& opt) {
    if (opt.IsDefault()) {
      cash_option_.reset();
    } else {
      cash_option_ = opt;
    }
  }

  [[nodiscard]] int32_t LookItemId() const;

  // GW_ItemSlotEquip::IsReleased (vtable +324, 0x6BCCD0)
  [[nodiscard]] bool IsReleased() const {
    return (option.grade & kReleasedGrade) != 0;
  }
  // GW_ItemSlotEquip::IsAdditionalReleased (vtable +316, 0x6BCCB0)
  [[nodiscard]] bool IsAdditionalReleased() const {
    return (option.grade & kAdditionalHiddenGrade) == 0;
  }
  // GW_ItemSlotEquip::IsVestige 0x6BCF70
  [[nodiscard]] bool IsVestige() const {
    return (item.special_attribute & kVestigeSpecialAttribute) != 0;
  }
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

// Bundle crafter signatures are almost always empty; CoW-box when non-empty so
// ItemSlotBundle stays 48 B with zero heap allocations on ordinary stacks.
class BundleTitle {
 public:
  [[nodiscard]] bool empty() const noexcept {
    return !text_ || text_->empty();
  }
  [[nodiscard]] std::string_view view() const noexcept {
    return text_ ? text_->view() : std::string_view{};
  }
  void assign(std::string_view value) {
    if (value.empty()) {
      text_.reset();
      return;
    }
    text_.GetOrCreate().assign(value);
  }

  friend bool operator==(const BundleTitle& a,
                         const BundleTitle& b) noexcept {
    return a.view() == b.view();
  }

 private:
  util::CowPtr<util::FixedString<kItemTitleLength>> text_;
};

struct ItemSlotBundle {
  ItemSlotBase base;
  int64_t sn = 0;
  BundleTitle title;
  uint16_t number = 1;
  int16_t attribute = 0;

  [[nodiscard]] bool HasSerialNumber() const;

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

static_assert(sizeof(ItemSlotBundle) == 48);

struct ItemSlotPet {
  ItemSlotBase base;
  int64_t date_dead = 0;
  util::FixedString<kItemTitleLength> pet_name;
  int32_t remain_life = 0;
  int32_t auto_buff_skill = 0;
  int32_t pet_hue = 0;
  int16_t tameness = 0;
  int16_t pet_attribute = 0;
  uint16_t pet_skill = 0;
  int16_t attribute = 0;
  int16_t giant_rate = 0;
  uint8_t level = 1;
  uint8_t repleteness = 0;
  uint8_t active_state = 0;

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

static_assert(sizeof(ItemSlotPet) == 88);

// Value-semantic CoW handle keeping ItemSlotEquip and ItemSlotPet off the
// inline ItemSlot variant while supporting zero-allocation copies.
template <typename T>
class BoxedItemSlot {
 public:
  constexpr BoxedItemSlot() noexcept = default;
  // NOLINTNEXTLINE(google-explicit-constructor)
  BoxedItemSlot(const T& value) : ptr_(value) {}
  // NOLINTNEXTLINE(google-explicit-constructor)
  BoxedItemSlot(T&& value) : ptr_(std::move(value)) {}

  [[nodiscard]] const T& get() const noexcept {
    static const T kDefault{};
    return ptr_ ? *ptr_ : kDefault;
  }
  [[nodiscard]] const T& operator*() const noexcept { return get(); }
  [[nodiscard]] const T* operator->() const noexcept { return &get(); }

  [[nodiscard]] T& mutable_get() { return ptr_.GetOrCreate(); }

 private:
  util::CowPtr<T> ptr_;
};

using BoxedEquip = BoxedItemSlot<ItemSlotEquip>;
using BoxedPet = BoxedItemSlot<ItemSlotPet>;

using ItemSlot = std::variant<BoxedEquip, ItemSlotBundle, BoxedPet>;

static_assert(sizeof(ItemSlot) == 56);

[[nodiscard]] inline const ItemSlotEquip* GetEquip(
    const ItemSlot& item) noexcept {
  const auto* box = std::get_if<BoxedEquip>(&item);
  return box != nullptr ? &box->get() : nullptr;
}
[[nodiscard]] inline const ItemSlotEquip* GetEquip(
    const ItemSlot* item) noexcept {
  return item != nullptr ? GetEquip(*item) : nullptr;
}
[[nodiscard]] inline ItemSlotEquip* GetMutableEquip(ItemSlot& item) {
  auto* box = std::get_if<BoxedEquip>(&item);
  return box != nullptr ? &box->mutable_get() : nullptr;
}
[[nodiscard]] inline ItemSlotEquip* GetMutableEquip(ItemSlot* item) {
  return item != nullptr ? GetMutableEquip(*item) : nullptr;
}

[[nodiscard]] inline const ItemSlotBundle* GetBundle(
    const ItemSlot& item) noexcept {
  return std::get_if<ItemSlotBundle>(&item);
}
[[nodiscard]] inline const ItemSlotBundle* GetBundle(
    const ItemSlot* item) noexcept {
  return item != nullptr ? std::get_if<ItemSlotBundle>(item) : nullptr;
}
[[nodiscard]] inline ItemSlotBundle* GetMutableBundle(ItemSlot& item) noexcept {
  return std::get_if<ItemSlotBundle>(&item);
}
[[nodiscard]] inline ItemSlotBundle* GetMutableBundle(ItemSlot* item) noexcept {
  return item != nullptr ? std::get_if<ItemSlotBundle>(item) : nullptr;
}

[[nodiscard]] inline const ItemSlotPet* GetPet(const ItemSlot& item) noexcept {
  const auto* box = std::get_if<BoxedPet>(&item);
  return box != nullptr ? &box->get() : nullptr;
}
[[nodiscard]] inline const ItemSlotPet* GetPet(const ItemSlot* item) noexcept {
  return item != nullptr ? GetPet(*item) : nullptr;
}
[[nodiscard]] inline ItemSlotPet* GetMutablePet(ItemSlot& item) {
  auto* box = std::get_if<BoxedPet>(&item);
  return box != nullptr ? &box->mutable_get() : nullptr;
}
[[nodiscard]] inline ItemSlotPet* GetMutablePet(ItemSlot* item) {
  return item != nullptr ? GetMutablePet(*item) : nullptr;
}

[[nodiscard]] inline const ItemSlotBase& Base(const ItemSlot& item) noexcept {
  if (const auto* box = std::get_if<BoxedEquip>(&item)) {
    return box->get().base;
  }
  if (const auto* bundle = std::get_if<ItemSlotBundle>(&item)) {
    return bundle->base;
  }
  return std::get<BoxedPet>(item)->base;
}
[[nodiscard]] inline const ItemSlotBase& GetSlotBase(
    const ItemSlot& item) noexcept {
  return Base(item);
}
[[nodiscard]] inline ItemSlotBase& MutableBase(ItemSlot& item) {
  if (auto* box = std::get_if<BoxedEquip>(&item)) {
    return box->mutable_get().base;
  }
  if (auto* bundle = std::get_if<ItemSlotBundle>(&item)) {
    return bundle->base;
  }
  return std::get<BoxedPet>(item).mutable_get().base;
}

[[nodiscard]] inline ItemSlotType Type(const ItemSlot& item) noexcept {
  if (std::holds_alternative<BoxedEquip>(item)) {
    return ItemSlotType::kEquip;
  }
  return std::holds_alternative<ItemSlotBundle>(item) ? ItemSlotType::kBundle
                                                      : ItemSlotType::kPet;
}

// GW_ItemSlotBase::Decode 0x6C1670: type byte, then the type's RawDecode
void Encode(net::OutPacket& packet, const ItemSlot& item);
[[nodiscard]] std::optional<ItemSlot> Decode(net::InPacket& packet);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_SLOT_H_
