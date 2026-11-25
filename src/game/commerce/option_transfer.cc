#include "game/commerce/option_transfer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/potential.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/commerce_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/commerce_info.h"
#include "wz/item_info.h"

namespace lonems::game::commerce {

namespace {

using constants::CommerceTransferResult;
using inventory::InventoryType;

// CItemInfo_CheckTransferIngredient 0x98A360 reqLevel bounds, else 1004
constexpr int32_t kIngredientMinReqLevel = 140;
constexpr int32_t kIngredientMaxReqLevel = 150;
// CItemInfo_CheckTransferTarget 0x98A410 reqLevel bounds, else 1005
constexpr int32_t kTargetMinReqLevel = 160;
constexpr int32_t kTargetMaxReqLevel = 250;
// is_nonbodypart 0x4A8590: every part from 1000 up refuses with 1000
constexpr int16_t kFirstNonBodyPart = 1000;
// CheckTransferSamePart 0x91FF00 compares item id / 10000
constexpr int32_t kItemKindDivisor = 10000;
// IsTransferableSuperiorItem 0x101F510: the only superior ingredients
constexpr std::array<std::pair<int32_t, int32_t>, 4> kTransferableSuperiorIds{{
    {1072743, 1072747},
    {1082543, 1082547},
    {1102481, 1102485},
    {1132174, 1132178},
}};
// No client reader of nItemState tests this bit: it marks a used target
constexpr int32_t kTransferReceivedItemState = 0x1000;
constexpr int32_t kStarForceItemStates =
    item::kHyperUpgradeItemState | item::kAmazingHyperUpgradeItemStates;
constexpr uint8_t kStarsLostOnTransfer = 1;

// CUIItemMixer_CheckIngredient 0x1020720 compares these against the template
constexpr std::array kTransferredStats{
    &item::ItemSlotEquipBase::str,    &item::ItemSlotEquipBase::dex,
    &item::ItemSlotEquipBase::int_,   &item::ItemSlotEquipBase::luk,
    &item::ItemSlotEquipBase::max_hp, &item::ItemSlotEquipBase::max_mp,
    &item::ItemSlotEquipBase::pad,    &item::ItemSlotEquipBase::mad,
    &item::ItemSlotEquipBase::pdd,    &item::ItemSlotEquipBase::mdd,
    &item::ItemSlotEquipBase::acc,    &item::ItemSlotEquipBase::eva,
    &item::ItemSlotEquipBase::craft,  &item::ItemSlotEquipBase::speed,
    &item::ItemSlotEquipBase::jump,
};

struct TransferItem {
  const item::ItemSlotEquip* equip = nullptr;
  const wz::ItemTemplate* source = nullptr;
};

struct TransferCost {
  int32_t item_id = 0;
  int32_t count = 0;
  int32_t prop = 0;
};

void SendTransferResult(user::User& user, const CommerceTransferResult result,
                        const int32_t from_item_id, const int32_t to_item_id) {
  user.socket().SendPacket(net::packets::wvs_context::CommerciTransferResult(
      result, from_item_id, to_item_id));
}

std::optional<TransferItem> FindTransferEquip(const user::User& user,
                                              const int16_t position) {
  if (position <= 0) {
    return std::nullopt;
  }
  const inventory::InventoryItem* found =
      user.character_data().inventory(InventoryType::kEquip).Find(position);
  const auto* equip = found != nullptr
                          ? std::get_if<item::ItemSlotEquip>(&found->item)
                          : nullptr;
  const wz::ItemTemplate* source =
      equip != nullptr ? wz::ItemInfo::Get().GetItem(equip->base.item_id)
                       : nullptr;
  if (source == nullptr) {
    return std::nullopt;
  }
  return TransferItem{.equip = equip, .source = source};
}

bool HasPendingMemorialCube(const user::User& user, const int16_t position) {
  const character::CharacterData& character = user.character_data();
  return character.ex().memorial_cube_equip_position == position &&
         character.GetItem(InventoryType::kHeld,
                           inventory::kMemorialCubeItemPosition) != nullptr;
}

int16_t TransferBodyPart(const user::User& user, const int32_t item_id) {
  return std::to_underlying(character::GetBodyPartFromItem(
      item_id, static_cast<character::Gender>(
                   user.character_data().character_stat().gender)));
}

std::optional<CommerceTransferResult> CheckTransferTemplate(
    const user::User& user, const TransferItem& item, const int32_t min_level,
    const int32_t max_level, const CommerceTransferResult level_result) {
  const wz::ItemTemplate& source = *item.source;
  const int16_t part = TransferBodyPart(user, source.item_id());
  if (item::GetItemSlotType(source.item_id()) != item::ItemSlotType::kEquip ||
      source.cash() != 0 || item.equip->base.IsCashItem() ||
      part == std::to_underlying(item::BodyPart::kNone) ||
      part >= kFirstNonBodyPart) {
    return CommerceTransferResult::kBindingRefused;
  }
  if (source.time_limited() != 0) {
    return CommerceTransferResult::kExpired;
  }
  if (source.trade_block() == 0 && source.equip_trade_block() == 0) {
    return CommerceTransferResult::kBindingRefusedTarget;
  }
  if (source.req_level() < min_level || source.req_level() > max_level) {
    return level_result;
  }
  return std::nullopt;
}

bool IsTransferableSuperior(const int32_t item_id) {
  return std::ranges::any_of(
      kTransferableSuperiorIds, [item_id](const auto& range) {
        return item_id >= range.first && item_id <= range.second;
      });
}

bool HasStatAboveTemplate(const item::ItemSlotEquipBase& item,
                          const item::ItemSlotEquipBase& base) {
  return std::ranges::any_of(kTransferredStats, [&](const auto member) {
    return item.*member > base.*member;
  });
}

std::optional<CommerceTransferResult> CheckTransferIngredient(
    const user::User& user, const TransferItem& from,
    const item::ItemSlotEquipBase& base) {
  if (const auto refusal = CheckTransferTemplate(
          user, from, kIngredientMinReqLevel, kIngredientMaxReqLevel,
          CommerceTransferResult::kIngredientLevel)) {
    return refusal;
  }
  const item::ItemSlotEquip& equip = *from.equip;
  if (equip.item.ruc != 0 || equip.GetGrade() == 0 ||
      !HasStatAboveTemplate(equip.item, base) || !equip.IsReleased() ||
      !equip.IsAdditionalReleased() || equip.IsProtectedItem() ||
      equip.IsVestige() ||
      (from.source->superior_eqp() != 0 &&
       !IsTransferableSuperior(equip.base.item_id))) {
    return CommerceTransferResult::kOtherError;
  }
  return std::nullopt;
}

std::optional<CommerceTransferResult> CheckTransferTarget(
    const user::User& user, const TransferItem& to) {
  if (to.source->no_potential() != 0 ||
      !wz::CommerceInfo::Get().transfer().IsTarget(to.equip->base.item_id)) {
    return CommerceTransferResult::kBindingRefused;
  }
  if (const auto refusal = CheckTransferTemplate(
          user, to, kTargetMinReqLevel, kTargetMaxReqLevel,
          CommerceTransferResult::kTargetLevel)) {
    return refusal;
  }
  if (to.equip->IsVestige()) {
    return CommerceTransferResult::kOtherError;
  }
  if ((to.equip->item.item_state & kTransferReceivedItemState) != 0) {
    return CommerceTransferResult::kAlreadyUsed;
  }
  return std::nullopt;
}

std::optional<TransferCost> FindTransferCost(const user::User& user,
                                             const int32_t anvil_item_id) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return std::nullopt;
  }
  const wz::CommerceTransfer& transfer = wz::CommerceInfo::Get().transfer();
  if (anvil_item_id != 0) {
    const wz::CommerceTransferItem* anvil = transfer.FindItem(anvil_item_id);
    if (anvil == nullptr) {
      return std::nullopt;
    }
    return TransferCost{
        .item_id = anvil->item_id, .count = 1, .prop = anvil->prop};
  }
  if (transfer.npc_cost <= 0 ||
      field->npc_pool().FindByTemplate(constants::kPietrenoNpc) == nullptr) {
    return std::nullopt;
  }
  return TransferCost{.item_id = constants::kDenaroItemId,
                      .count = transfer.npc_cost,
                      .prop = transfer.npc_prop};
}

void AddTransferredStat(int16_t& stat, const int32_t gain) {
  stat = static_cast<int16_t>(
      std::min<int32_t>(stat + gain, std::numeric_limits<int16_t>::max()));
}

item::ItemSlotEquip TransferOptions(const item::ItemSlotEquip& from,
                                    const item::ItemSlotEquipBase& base,
                                    const TransferItem& to) {
  item::ItemSlotEquip updated = *to.equip;
  for (const auto member : kTransferredStats) {
    AddTransferredStat(updated.item.*member,
                       std::max(0, int32_t{from.item.*member} - base.*member));
  }
  const uint8_t carried_stars =
      from.option.chuc > kStarsLostOnTransfer
          ? static_cast<uint8_t>(from.option.chuc - kStarsLostOnTransfer)
          : uint8_t{0};
  const uint8_t stars = std::min(
      carried_stars, item::GetHyperUpgradeCapacity(updated, *to.source));
  if (stars > updated.option.chuc) {
    updated.option.chuc = stars;
    updated.item.item_state =
        (updated.item.item_state & ~kStarForceItemStates) |
        (from.item.item_state & kStarForceItemStates);
  }
  if (from.GetGrade() > updated.GetGrade()) {
    item::SetHiddenPotential(
        updated, static_cast<item::PotentialGrade>(from.GetGrade()), false);
  }
  updated.item.item_state |= kTransferReceivedItemState;
  return updated;
}

bool IsTransferBlocked(const user::User& user) {
  return user.dead() ||
         user.Busy(
             {user::UserActivity::kShop, user::UserActivity::kTrunk,
              user::UserActivity::kTrunkMove, user::UserActivity::kMiniRoom,
              user::UserActivity::kMiniRoomSave, user::UserActivity::kStoreBank,
              user::UserActivity::kGachapon});
}

}  // namespace

void OnCommerciEquipUpgradeRequest(user::User& user,
                                   const int16_t from_position,
                                   const int16_t to_position,
                                   const int32_t anvil_item_id) {
  const auto refuse = [&](const CommerceTransferResult result,
                          const int32_t from_item_id, const int32_t to_item_id,
                          const std::string_view reason) {
    util::LogInfo("[Commerce] {} transfer {} -> {} refused: {}",
                  user.character_id(), from_position, to_position, reason);
    SendTransferResult(user, result, from_item_id, to_item_id);
  };
  const game::field::Field* field = user.field();
  if (IsTransferBlocked(user) || field == nullptr || field->rng() == nullptr) {
    refuse(CommerceTransferResult::kOtherError, 0, 0, "busy");
    return;
  }
  const auto from = FindTransferEquip(user, from_position);
  const auto to = FindTransferEquip(user, to_position);
  if (!from || !to || from_position == to_position ||
      HasPendingMemorialCube(user, from_position) ||
      HasPendingMemorialCube(user, to_position)) {
    refuse(CommerceTransferResult::kOtherError, 0, 0, "bad positions");
    return;
  }
  const int32_t from_id = from->equip->base.item_id;
  const int32_t to_id = to->equip->base.item_id;
  item::ItemSlotEquipBase base;
  item::ApplyEquipTemplate(*from->source, base);
  if (const auto refusal = CheckTransferIngredient(user, *from, base)) {
    refuse(*refusal, from_id, to_id, "ingredient");
    return;
  }
  if (const auto refusal = CheckTransferTarget(user, *to)) {
    refuse(*refusal, from_id, to_id, "target");
    return;
  }
  if (TransferBodyPart(user, from_id) != TransferBodyPart(user, to_id) ||
      from_id / kItemKindDivisor != to_id / kItemKindDivisor) {
    refuse(CommerceTransferResult::kOtherError, from_id, to_id,
           "different parts");
    return;
  }
  const auto cost = FindTransferCost(user, anvil_item_id);
  if (!cost) {
    refuse(CommerceTransferResult::kOtherError, from_id, to_id, "no payment");
    return;
  }
  const bool success = field->rng()->NextInt(1, util::kPercent32) <= cost->prop;
  inventory::PlanBuilder builder(user.character_data());
  builder.Remove(cost->item_id, cost->count);
  if (success) {
    builder.RemoveAt(InventoryType::kEquip, from_position, from_id, 1);
  }
  auto change = builder.Finish(user.inventory().available_item_sns());
  if (!change) {
    refuse(CommerceTransferResult::kOtherError, from_id, to_id, "cannot pay");
    return;
  }
  if (!success) {
    user.inventory().ApplyInventoryChange(*change, false);
    util::LogInfo("[Commerce] {} transfer {} -> {} failed at {}%",
                  user.character_id(), from_id, to_id, cost->prop);
    SendTransferResult(user, CommerceTransferResult::kFailed, from_id, to_id);
    return;
  }
  item::ItemSlotEquip updated = TransferOptions(*from->equip, base, *to);
  if (!change->Push({.type = inventory::InventoryOperationType::kAdd,
                     .tab = InventoryType::kEquip,
                     .position = to_position,
                     .value = 1,
                     .item_id = to_id,
                     .date_expire = updated.base.date_expire,
                     .client_only = true})) {
    refuse(CommerceTransferResult::kOtherError, from_id, to_id,
           "change too large");
    return;
  }
  inventory::Inventory& equips =
      user.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  inventory::InventoryItem placed = *equips.Find(to_position);
  placed.item = std::move(updated);
  equips.Put(std::move(placed));
  user.inventory().ApplyInventoryChange(*change, false);
  util::LogInfo("[Commerce] {} transferred {} onto {} at {}%",
                user.character_id(), from_id, to_id, cost->prop);
  SendTransferResult(user, CommerceTransferResult::kSuccess, from_id, to_id);
}

}  // namespace lonems::game::commerce
