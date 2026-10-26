#ifndef LONEMS_GAME_ITEM_ITEM_SLOT_H_
#define LONEMS_GAME_ITEM_ITEM_SLOT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include "net/packet.h"

namespace lonems::game::item {

// GW_ItemSlotBase::CreateItem 0x6BEB90: the type byte before every item.
enum class ItemSlotType : uint8_t {
  kEquip = 1,
  kBundle = 2,
  kPet = 3,
};

// GW_ItemSlotEquip / GW_ItemSlotBundle sTitle and GW_ItemSlotPet sPetName.
inline constexpr size_t kItemTitleLength = 13;
// GW_ItemSlotEquip RawDecode 0x6C98C0: seven u16 potential option lines.
inline constexpr size_t kEquipOptionCount = 7;
// RawDecode 0x6C98C0: three u16 sockets after the socket state.
inline constexpr size_t kEquipSocketCount = 3;
// GW_CashItemOption::Decode 0x6B4A40: three u32 anOption.
inline constexpr size_t kCashItemOptionCount = 3;

struct ItemSlotBase {
  int32_t item_id = 0;
  int64_t cash_item_sn = 0;
  int64_t date_expire = 0;
  int32_t bag_index = 0;

  [[nodiscard]] bool IsCashItem() const { return cash_item_sn != 0; }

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

struct CashItemOption {
  int64_t cash_item_sn = 0;
  int64_t expire_date = 0;
  int32_t grade = 0;
  std::array<int32_t, kCashItemOptionCount> options{};

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct ItemSlotEquip {
  ItemSlotBase base;
  int64_t sn = 0;
  std::string title;
  int64_t equipped_at = 0;
  int32_t prev_bonus_exp_rate = -1;
  ItemSlotEquipBase item;
  ItemSlotEquipOpt option;
  CashItemOption cash_item_option;

  [[nodiscard]] int32_t LookItemId() const;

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
  int32_t pet_hue = 0;
  int16_t giant_rate = 0;

  void RawEncode(net::OutPacket& packet) const;
  void RawDecode(net::InPacket& packet);
};

using ItemSlot = std::variant<ItemSlotEquip, ItemSlotBundle, ItemSlotPet>;

[[nodiscard]] const ItemSlotBase& Base(const ItemSlot& item);
[[nodiscard]] ItemSlotType Type(const ItemSlot& item);

// GW_ItemSlotBase::Decode 0x6C1670: type byte, then the type's RawDecode.
void Encode(net::OutPacket& packet, const ItemSlot& item);
[[nodiscard]] std::optional<ItemSlot> Decode(net::InPacket& packet);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_SLOT_H_
