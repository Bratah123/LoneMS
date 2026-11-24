#include "game/item/item_slot.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "game/item/equipment_enchant.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::game::item {

namespace {

// IsTimeLimitedItem 0x5E7FA0: dateExpire below 2079-01-01 is time limited
constexpr int64_t kPermanentFileTime = 150842304000000000;
// GW_ItemSlotEquip ctor 0x6BC8E0: ftEquipped and ftExpireDate 1900-01-01
constexpr int64_t kUnsetEquipFileTime = 94354848000000000;
// GW_ItemSlotEquip::GetLookItemID 0x6C0E50: last option is the anvil look
constexpr size_t kAnvilOption = kEquipOptionCount - 1;
// GW_ItemSlotEquip::GetLookItemID 0x6C0E50: anvil keeps the id / 10000 group
constexpr int32_t kEquipGroupDivisor = 10000;
// RawDecode 0x6C9C00: these item id / 10000 groups carry a liSN
constexpr std::array<int32_t, 5> kBundleSerialGroups = {207, 233, 287, 288,
                                                        289};

template <typename T>
void EncodeValue(net::OutPacket& packet, T value) {
  static_assert(std::is_integral_v<T>);
  if constexpr (sizeof(T) == 1) {
    packet.Encode1(static_cast<uint8_t>(value));
  } else if constexpr (sizeof(T) == 2) {
    packet.Encode2(static_cast<uint16_t>(value));
  } else if constexpr (sizeof(T) == 4) {
    packet.Encode4(static_cast<uint32_t>(value));
  } else {
    packet.Encode8(static_cast<uint64_t>(value));
  }
}

template <typename T>
T DecodeValue(net::InPacket& packet) {
  static_assert(std::is_integral_v<T>);
  if constexpr (sizeof(T) == 1) {
    return static_cast<T>(packet.Decode1());
  } else if constexpr (sizeof(T) == 2) {
    return static_cast<T>(packet.Decode2());
  } else if constexpr (sizeof(T) == 4) {
    return static_cast<T>(packet.Decode4());
  } else {
    return static_cast<T>(packet.Decode8());
  }
}

std::string DecodeTitle(net::InPacket& packet) {
  const std::string_view title = packet.DecodeStr();
  return std::string(title.substr(0, kItemTitleLength - 1));
}

// GW_ItemSlotEquipBase::Decode 0x6B8D70: bit n of the first mask is field n
template <typename Self, typename Visitor>
void VisitFirstMask(Self& self, const Visitor& visit) {
  visit(self.ruc, 0);
  visit(self.cuc, 0);
  visit(self.str, 0);
  visit(self.dex, 0);
  visit(self.int_, 0);
  visit(self.luk, 0);
  visit(self.max_hp, 0);
  visit(self.max_mp, 0);
  visit(self.pad, 0);
  visit(self.mad, 0);
  visit(self.pdd, 0);
  visit(self.mdd, 0);
  visit(self.acc, 0);
  visit(self.eva, 0);
  visit(self.craft, 0);
  visit(self.speed, 0);
  visit(self.jump, 0);
  visit(self.attribute, 0);
  visit(self.level_up_type, 0);
  visit(self.level, 0);
  visit(self.exp, 0);
  visit(self.durability, -1);
  visit(self.iuc, 0);
  visit(self.pvp_damage, 0);
  visit(self.reduce_req, 0);
  visit(self.special_attribute, 0);
  visit(self.durability_max, -1);
  visit(self.inc_req, 0);
  visit(self.growth_enchant, 0);
  visit(self.ps_enchant, 0);
  visit(self.bdr, 0);
  visit(self.imdr, 0);
}

// GW_ItemSlotEquipBase::Decode 0x6B8D70: the second mask, after the first
template <typename Self, typename Visitor>
void VisitSecondMask(Self& self, const Visitor& visit) {
  visit(self.dam_r, 0);
  visit(self.stat_r, 0);
  visit(self.cuttable, 0);
  visit(self.ex_grade_option, 0);
  visit(self.item_state, 0);
}

template <typename Self, typename Visit>
void EncodeMasked(net::OutPacket& packet, const Self& self, Visit visit) {
  uint32_t mask = 0;
  uint32_t bit = 1;
  visit(self, [&](const auto& field, int64_t unset) {
    if (static_cast<int64_t>(field) != unset) {
      mask |= bit;
    }
    bit <<= 1U;
  });
  packet.Encode4(mask);
  visit(self, [&](const auto& field, int64_t unset) {
    if (static_cast<int64_t>(field) != unset) {
      EncodeValue(packet, field);
    }
  });
}

template <typename Self, typename Visit>
void DecodeMasked(net::InPacket& packet, Self& self, Visit visit) {
  const uint32_t mask = packet.Decode4();
  uint32_t bit = 1;
  visit(self, [&](auto& field, int64_t unset) {
    using Field = std::remove_reference_t<decltype(field)>;
    field = (mask & bit) != 0 ? DecodeValue<Field>(packet)
                              : static_cast<Field>(unset);
    bit <<= 1U;
  });
}

}  // namespace

void ItemSlotBase::RawEncode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode1(IsCashItem() ? 1 : 0);
  if (IsCashItem()) {
    packet.Encode8(static_cast<uint64_t>(cash_item_sn));
  }
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(date_expire, kPermanentFileTime)));
  packet.Encode4(static_cast<uint32_t>(bag_index));
}

void ItemSlotBase::RawDecode(net::InPacket& packet) {
  item_id = static_cast<int32_t>(packet.Decode4());
  cash_item_sn =
      packet.Decode1() != 0 ? static_cast<int64_t>(packet.Decode8()) : 0;
  date_expire = util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                                   kPermanentFileTime);
  bag_index = static_cast<int32_t>(packet.Decode4());
}

void ItemSlotEquipBase::Encode(net::OutPacket& packet) const {
  EncodeMasked(packet, *this, [](const auto& self, const auto& visit) {
    VisitFirstMask(self, visit);
  });
  EncodeMasked(packet, *this, [](const auto& self, const auto& visit) {
    VisitSecondMask(self, visit);
  });
}

void ItemSlotEquipBase::Decode(net::InPacket& packet) {
  DecodeMasked(packet, *this, [](auto& self, const auto& visit) {
    VisitFirstMask(self, visit);
  });
  DecodeMasked(packet, *this, [](auto& self, const auto& visit) {
    VisitSecondMask(self, visit);
  });
}

void CashItemOption::Encode(net::OutPacket& packet) const {
  packet.Encode8(static_cast<uint64_t>(cash_item_sn));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(expire_date, kUnsetEquipFileTime)));
  packet.Encode4(static_cast<uint32_t>(grade));
  for (const int32_t value : options) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
}

void CashItemOption::Decode(net::InPacket& packet) {
  cash_item_sn = static_cast<int64_t>(packet.Decode8());
  expire_date = util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                                   kUnsetEquipFileTime);
  grade = static_cast<int32_t>(packet.Decode4());
  for (int32_t& value : options) {
    value = static_cast<int32_t>(packet.Decode4());
  }
}

void ItemSlotEquip::RawEncode(net::OutPacket& packet) const {
  base.RawEncode(packet);
  GetEquipStats(*this).Encode(packet);
  packet.EncodeStr(title);
  packet.Encode1(option.grade);
  packet.Encode1(option.chuc);
  for (const uint16_t value : option.options) {
    packet.Encode2(value);
  }
  packet.Encode2(static_cast<uint16_t>(option.socket_state));
  for (const uint16_t socket : option.sockets) {
    packet.Encode2(socket);
  }
  if (!base.IsCashItem()) {
    packet.Encode8(static_cast<uint64_t>(sn));
  }
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(equipped_at, kUnsetEquipFileTime)));
  packet.Encode4(static_cast<uint32_t>(prev_bonus_exp_rate));
  cash_item_option.Encode(packet);
  packet.Encode2(static_cast<uint16_t>(option.soul_option_id));
  packet.Encode2(static_cast<uint16_t>(option.soul_socket_id));
  packet.Encode2(option.soul_option);
}

void ItemSlotEquip::RawDecode(net::InPacket& packet) {
  base.RawDecode(packet);
  item.Decode(packet);
  title = DecodeTitle(packet);
  option.grade = packet.Decode1();
  option.chuc = packet.Decode1();
  for (uint16_t& value : option.options) {
    value = packet.Decode2();
  }
  option.socket_state = static_cast<int16_t>(packet.Decode2());
  for (uint16_t& socket : option.sockets) {
    socket = packet.Decode2();
  }
  sn = base.IsCashItem() ? 0 : static_cast<int64_t>(packet.Decode8());
  equipped_at = util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                                   kUnsetEquipFileTime);
  prev_bonus_exp_rate = static_cast<int32_t>(packet.Decode4());
  cash_item_option.Decode(packet);
  option.soul_option_id = static_cast<int16_t>(packet.Decode2());
  option.soul_socket_id = static_cast<int16_t>(packet.Decode2());
  option.soul_option = packet.Decode2();
}

int32_t ItemSlotEquip::LookItemId() const {
  const int32_t anvil = option.options[kAnvilOption];
  return anvil == 0
             ? base.item_id
             : (anvil % kEquipGroupDivisor) +
                   (kEquipGroupDivisor * (base.item_id / kEquipGroupDivisor));
}

bool ItemSlotEquip::SetLookItemId(const int32_t look_id) {
  if (look_id <= 0 ||
      look_id / kEquipGroupDivisor != base.item_id / kEquipGroupDivisor) {
    return false;
  }
  const int32_t suffix = (look_id - 1) % kEquipGroupDivisor + 1;
  option.options[kAnvilOption] =
      look_id == base.item_id ? 0 : static_cast<uint16_t>(suffix);
  return true;
}

bool ItemSlotBundle::HasSerialNumber() const {
  return std::ranges::contains(kBundleSerialGroups,
                               base.item_id / kEquipGroupDivisor);
}

void ItemSlotBundle::RawEncode(net::OutPacket& packet) const {
  base.RawEncode(packet);
  packet.Encode2(number);
  packet.EncodeStr(title);
  packet.Encode2(static_cast<uint16_t>(attribute));
  if (HasSerialNumber()) {
    packet.Encode8(static_cast<uint64_t>(sn));
  }
}

void ItemSlotBundle::RawDecode(net::InPacket& packet) {
  base.RawDecode(packet);
  number = packet.Decode2();
  title = DecodeTitle(packet);
  attribute = static_cast<int16_t>(packet.Decode2());
  sn = HasSerialNumber() ? static_cast<int64_t>(packet.Decode8()) : 0;
}

void ItemSlotPet::RawEncode(net::OutPacket& packet) const {
  base.RawEncode(packet);
  packet.EncodeFixedStr(pet_name, kItemTitleLength);
  packet.Encode1(level);
  packet.Encode2(static_cast<uint16_t>(tameness));
  packet.Encode1(repleteness);
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(date_dead, kPermanentFileTime)));
  packet.Encode2(static_cast<uint16_t>(pet_attribute));
  packet.Encode2(pet_skill);
  packet.Encode4(static_cast<uint32_t>(remain_life));
  packet.Encode2(static_cast<uint16_t>(attribute));
  packet.Encode1(active_state);
  packet.Encode4(static_cast<uint32_t>(auto_buff_skill));
  packet.Encode4(static_cast<uint32_t>(pet_hue));
  packet.Encode2(static_cast<uint16_t>(giant_rate));
}

void ItemSlotPet::RawDecode(net::InPacket& packet) {
  base.RawDecode(packet);
  pet_name = std::string(packet.DecodeFixedStr(kItemTitleLength));
  level = packet.Decode1();
  tameness = static_cast<int16_t>(packet.Decode2());
  repleteness = packet.Decode1();
  date_dead = util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                                 kPermanentFileTime);
  pet_attribute = static_cast<int16_t>(packet.Decode2());
  pet_skill = packet.Decode2();
  remain_life = static_cast<int32_t>(packet.Decode4());
  attribute = static_cast<int16_t>(packet.Decode2());
  active_state = packet.Decode1();
  auto_buff_skill = static_cast<int32_t>(packet.Decode4());
  pet_hue = static_cast<int32_t>(packet.Decode4());
  giant_rate = static_cast<int16_t>(packet.Decode2());
}

const ItemSlotBase& Base(const ItemSlot& item) {
  return std::visit(
      [](const auto& slot) -> const ItemSlotBase& { return slot.base; }, item);
}

ItemSlotType Type(const ItemSlot& item) {
  if (std::holds_alternative<ItemSlotEquip>(item)) {
    return ItemSlotType::kEquip;
  }
  return std::holds_alternative<ItemSlotBundle>(item) ? ItemSlotType::kBundle
                                                      : ItemSlotType::kPet;
}

void Encode(net::OutPacket& packet, const ItemSlot& item) {
  packet.Encode1(std::to_underlying(Type(item)));
  std::visit([&packet](const auto& slot) { slot.RawEncode(packet); }, item);
}

std::optional<ItemSlot> Decode(net::InPacket& packet) {
  switch (static_cast<ItemSlotType>(packet.Decode1())) {
    case ItemSlotType::kEquip: {
      ItemSlotEquip equip;
      equip.RawDecode(packet);
      return equip;
    }
    case ItemSlotType::kBundle: {
      ItemSlotBundle bundle;
      bundle.RawDecode(packet);
      return bundle;
    }
    case ItemSlotType::kPet: {
      ItemSlotPet pet;
      pet.RawDecode(packet);
      return pet;
    }
  }
  return std::nullopt;
}

}  // namespace lonems::game::item
