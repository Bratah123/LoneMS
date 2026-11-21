#include "game/item/soul_weapon.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/constants/item/enchant_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/zero_weapon.h"
#include "game/stat/real_equip.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/wz_package.h"

namespace lonems::game::item {

namespace {

// 0259.img/02590016/req, a sibling of info the client never reads
constexpr std::string_view kEnchanterReqKey = "req";
[[nodiscard]] bool IsWeaponPart(const int32_t item_id) {
  return character::GetBodyPartFromItem(item_id, character::Gender::kNone) ==
         BodyPart::kWeapon;
}

// The checks 0x70D130 and 0x70CF10 share after their own
[[nodiscard]] UpgradeRefusal CheckSoulEquip(const int32_t use_item_id,
                                            const UpgradeTarget& target) {
  const ItemSlotEquip& equip = target.equip;
  if (equip.IsProtectedItem()) {
    return "equip sealed";
  }
  if (equip.IsVestige()) {
    return "equipment trace";
  }
  if (equip.base.IsCashItem() || target.equip_item.cash() != 0) {
    return "cash equip";
  }
  if (!IsOnlyUpgradeItem(use_item_id, target.equip_item)) {
    return "not in the equip's onlyUpgrade list";
  }
  return std::nullopt;
}

// The enchanter's req weapon list, any weapon when it has none
[[nodiscard]] bool IsEnchanterReqWeapon(const wz::ItemTemplate& enchanter,
                                        const int32_t equip_id) {
  bool any = false;
  for (const wz::WzProperty entry : enchanter.property()[kEnchanterReqKey]) {
    any = true;
    if (entry.GetInt(0) == equip_id) {
      return true;
    }
  }
  return !any;
}

}  // namespace

UpgradeRefusal CheckItemSkillSocketModifyEquipItem(
    const wz::ItemTemplate& enchanter, const bool enchanter_protected,
    const UpgradeTarget& target) {
  if (enchanter_protected) {
    return "enchanter sealed";
  }
  const ItemSlotEquip& equip = target.equip;
  if (equip.option.soul_socket_id > 0) {
    return "already a Soul Weapon";
  }
  // CItemOptionInfo::IsValidSkillSocketType 0x9880A0
  const wz::ItemSkillSocket* socket =
      wz::ItemOptionInfo::Get().GetItemSkillSocket(
          GetItemSkillSocketId(enchanter.item_id()));
  const int32_t req_level = target.equip_item.req_level();
  if (socket == nullptr || req_level < socket->req_level_min ||
      req_level > socket->req_level_max || !IsWeaponPart(equip.base.item_id)) {
    return "not a weapon the socket takes";
  }
  if (UpgradeRefusal refused = CheckSoulEquip(enchanter.item_id(), target)) {
    return refused;
  }
  if (!IsEnchanterReqWeapon(enchanter, equip.base.item_id)) {
    return "not in the enchanter's req list";
  }
  return std::nullopt;
}

UpgradeRefusal CheckItemSkillOptionModifyEquipItem(
    const wz::ItemTemplate& soul, const bool soul_protected,
    const UpgradeTarget& target) {
  if (soul_protected) {
    return "soul sealed";
  }
  const ItemSlotEquip& equip = target.equip;
  // CItemOptionInfo::IsValidSkillOptionType 0x9881A0
  const wz::ItemSkillOption* option =
      wz::ItemOptionInfo::Get().GetItemSkillOption(
          GetItemSkillOptionId(soul.item_id()));
  if (option == nullptr || option->req_level > target.equip_item.req_level() ||
      !IsWeaponPart(equip.base.item_id)) {
    return "not a weapon the soul takes";
  }
  if (equip.option.soul_socket_id <= 0) {
    return "not a Soul Weapon";
  }
  return CheckSoulEquip(soul.item_id(), target);
}

bool RollItemSkillUpgrade(const wz::ItemTemplate& item, util::Rng& rng) {
  return rng.NextInt(1, constants::kMaxSuccessPercent) <= item.success();
}

uint16_t RollSoulOption(const wz::ItemSkillOption& option, util::Rng& rng) {
  int32_t total = 0;
  for (const wz::ItemSkillTempOption& temp : option.temp_options) {
    total += std::max(temp.prob, 0);
  }
  if (total <= 0) {
    return 0;
  }
  int32_t roll = rng.NextInt(1, total);
  for (const wz::ItemSkillTempOption& temp : option.temp_options) {
    roll -= std::max(temp.prob, 0);
    if (roll <= 0) {
      return static_cast<uint16_t>(temp.option_id);
    }
  }
  return 0;
}

void SetSoulSocket(ItemSlotEquip& equip, const int32_t socket_id) {
  equip.option.soul_socket_id = static_cast<int16_t>(socket_id);
}

void SetSoul(ItemSlotEquip& equip, const int32_t option_id,
             const uint16_t soul_option) {
  equip.option.soul_option_id = static_cast<int16_t>(option_id);
  equip.option.soul_option = soul_option;
}

WornSoulWeapon FindWornSoulWeapon(const stat::EquippedItems& equipped) {
  const stat::EquippedItem* weapon =
      equipped.Find(std::to_underlying(BodyPart::kWeapon), false);
  if (weapon == nullptr || weapon->equip == nullptr ||
      weapon->equip->option.soul_socket_id <= 0) {
    return {};
  }
  const ItemSlotEquip& equip = *weapon->equip;
  const wz::ItemOptionInfo& options = wz::ItemOptionInfo::Get();
  const wz::ItemSkillSocket* socket =
      options.GetItemSkillSocket(equip.option.soul_socket_id);
  if (socket == nullptr || socket->soul_max <= 0) {
    return {};
  }
  WornSoulWeapon worn;
  worn.worn = true;
  worn.sn = equip.sn;
  // A Zero Beta wears the pair's -10 copy, so the gauge keys on the -11 one
  if (weapon->position == kZeroLapisPosition && equipped.character != nullptr) {
    if (const auto* lazuli = equipped.character->GetItem(
            inventory::InventoryType::kEquip, kZeroLazuliPosition)) {
      if (const auto* lazuli_equip = std::get_if<ItemSlotEquip>(lazuli)) {
        worn.sn = lazuli_equip->sn;
      }
    }
  }
  worn.soul_max = socket->soul_max;
  if (equip.option.soul_option != 0) {
    if (const wz::ItemSkillOption* soul =
            options.GetItemSkillOption(equip.option.soul_option_id)) {
      worn.option_id = soul->option_id;
      worn.skill_id = soul->skill_id;
    }
  }
  return worn;
}

}  // namespace lonems::game::item
