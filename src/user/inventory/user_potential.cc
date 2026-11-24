#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/item/enchant_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/potential.h"
#include "game/item/zero_weapon.h"
#include "game/stat/real_equip.h"
#include "game/stat/stat_bonus.h"
#include "net/client_socket.h"
#include "net/packets/user/item_upgrade_packet.h"
#include "net/packets/wvs_context/cube_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/script/user_conversation.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::user {

namespace {

using game::inventory::InventoryType;

using game::constants::ItemUpgradeResult;

using game::item::UpgradeItemUseRequest;

using game::item::UpgradeTarget;

using game::item::CubeCashSlotItemType;

namespace cube_packet = net::packets::wvs_context;

// CWhiteAdditionalCubeDlg and CMemorialCubeDlg results CP 218 sends
enum class MemorialCubeChoice : uint16_t {
  kAfter = 6,
  kBefore = 7,
};

// CUIAdditionalSlotExtend takes the 20482xx Bonus Potential Stamps
[[nodiscard]] constexpr bool IsAdditionalSlotExtendItem(const int32_t item_id) {
  return item_id / 100 == 20482;
}

// LP 452 for the Memory Cube, LP 453 for the bonus cube, else LP 450
[[nodiscard]] net::OutPacket MakeCubeEffect(const uint32_t character_id,
                                            const int32_t cube_id,
                                            const bool success) {
  namespace user_packet = net::packets::user;
  switch (game::item::GetCubeCashSlotItemType(cube_id)) {
    case CubeCashSlotItemType::kMemorialCube:
      return user_packet::UserShowItemMemorialCubeEffect(character_id, success,
                                                         cube_id);
    case CubeCashSlotItemType::kAdditionalUnrelease:
      return user_packet::UserShowItemAdditionalUnReleaseEffect(
          character_id, success, cube_id);
    default:
      return user_packet::UserShowItemUnreleaseEffect(character_id, success,
                                                      cube_id);
  }
}

[[nodiscard]] bool IsMemorialCube(const int32_t cube_id) {
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  return type == CubeCashSlotItemType::kWhiteCube ||
         type == CubeCashSlotItemType::kMemorialCube;
}

// The item used up and, for a cash cube, its fragment in one change
[[nodiscard]] std::expected<game::inventory::InventoryChange,
                            game::inventory::InventoryError>
PlanCubeUse(const game::character::CharacterData& character,
            const InventoryType tab, const int16_t position,
            const int32_t item_id, const bool fragment,
            const size_t available_sns) {
  auto used = game::inventory::PlanUse(character, tab, position, item_id, 1,
                                       util::NowUnixMillis());
  if (!used || !fragment) {
    return used;
  }
  game::inventory::PlanBuilder builder(character);
  builder.Add(game::item::GetCubeBonusItemId(item_id), 1, 0);
  const auto bonus = builder.Finish(available_sns);
  if (!bonus) {
    return std::unexpected(bonus.error());
  }
  for (const game::inventory::InventoryOperation& operation :
       bonus->operations()) {
    if (!used->Push(operation)) {
      return std::unexpected(
          game::inventory::InventoryError::kTooManyOperations);
    }
  }
  return used;
}

}  // namespace

int64_t UserItemUpgrade::GetItemReleaseFee(const UpgradeTarget& target) const {
  return game::item::GetItemReleaseCostAppliedGlass(
      game::item::GetPotentialLevel(target.equip, target.equip_item),
      game::item::GetMagnifyingGlassesIdFromInsight(
          user_.stat().basic_stat().insight));
}

void UserItemUpgrade::OnAdvancedPotentialUse(
    const int16_t cash_position, const int32_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const auto& equip_bag =
      user_.character_data().inventory(InventoryType::kEquip);
  const auto target = FindUpgradeTarget(equip_position);
  const auto current_time = util::NowUnixMillis();
  if (CheckUpgradeRequest(now) || equip_position <= 0 || !target ||
      std::cmp_greater(equip_position, equip_bag.slot_count()) ||
      equip_bag.held(static_cast<int16_t>(equip_position)) != 0 ||
      target->equip.base.IsExpired(current_time) ||
      user_.field()->field_template().field_type() ==
          game::stat::kFieldTypePvp ||
      target->equip.IsProtectedItem() || target->equip.GetGrade() != 0 ||
      game::item::CheckPotentialEquip(*target)) {
    user_.inventory().ApplyInventoryChange({}, true);
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kCash, cash_position,
      game::item::kTimsSecretLab, 1, current_time);
  if (!used) {
    user_.inventory().ApplyInventoryChange({}, true);
    return;
  }
  auto equip = target->equip;
  game::item::SetHiddenPotential(equip, game::item::PotentialGrade::kRare,
                                 false);
  ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &equip, true);
}

void UserItemUpgrade::ShowCubeEffect(const int32_t cube_id,
                                     const bool success) {
  const net::OutPacket packet =
      MakeCubeEffect(user_.character_id(), cube_id, success);
  if (!success || user_.field() == nullptr) {
    user_.socket().SendPacket(packet);
    return;
  }
  user_.field()->user_pool().Broadcast(packet);
}

void UserItemUpgrade::RefuseCube(const int32_t cube_id,
                                 const int32_t equip_position,
                                 const std::string_view why,
                                 const bool inventory_full) {
  util::LogDebug("[Item] {} cube {} on {} refused: {}", user_.character_id(),
                 cube_id, equip_position, why);
  user_.inventory().ApplyInventoryChange({}, true);
  if (game::item::IsCashCube(cube_id) && !inventory_full) {
    return;
  }
  ShowCubeEffect(cube_id, false);
}

void UserItemUpgrade::ClearMemorialCube(const bool send) {
  user_.mutable_character_data()
      .mutable_inventory(InventoryType::kHeld)
      .Remove(game::inventory::kMemorialCubeItemPosition);
  auto& ex = user_.mutable_character_data().mutable_ex();
  ex.memorial_cube_item_id = 0;
  ex.memorial_cube_equip_position = 0;
  user_.MarkDirty();
  if (send) {
    user_.socket().SendPacket(cube_packet::MemorialCubeModified({}));
  }
}

void UserItemUpgrade::UseCubeItem(
    const InventoryType tab, const int16_t cube_position, const int32_t cube_id,
    const int32_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why,
                          const bool inventory_full = false) {
    RefuseCube(cube_id, equip_position, why, inventory_full);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  const bool cash = tab == InventoryType::kCash;
  if (cash ? type == CubeCashSlotItemType::kNone
           : !game::item::IsFreeMiracleCubeItem(cube_id)) {
    refuse("not a cube");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused);
    return;
  }
  const wz::ItemTemplate* cube = wz::ItemInfo::Get().GetItem(cube_id);
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(tab, cube_position);
  if (cube == nullptr || slot == nullptr ||
      game::item::Base(*slot).item_id != cube_id) {
    refuse("cube not at the position");
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool additional = type == CubeCashSlotItemType::kAdditionalUnrelease;
  if (const auto refused =
          additional ? game::item::CheckAdditionalUnRelease(*target)
                     : game::item::CheckUnReleaseEquipItem(*cube, *target)) {
    refuse(*refused);
    return;
  }
  const int64_t fee =
      game::item::IsCashCube(cube_id) ? GetItemReleaseFee(*target) : 0;
  if (user_.character_data().character_stat().money < fee) {
    refuse("not enough meso for the reveal fee");
    return;
  }
  const bool memorial = IsMemorialCube(cube_id);
  const size_t held_sns = memorial ? 1 : 0;
  const size_t sns = user_.inventory().available_item_sns();
  if (sns < held_sns) {
    refuse("no item serial free");
    return;
  }
  const auto change = PlanCubeUse(user_.character_data(), tab, cube_position,
                                  cube_id, cash, sns - held_sns);
  if (!change) {
    refuse("cube or fragment does not fit",
           change.error() == game::inventory::InventoryError::kInventoryFull);
    return;
  }
  const int64_t equip_sn = target->equip.sn;
  const auto position = static_cast<int16_t>(equip_position);
  game::item::CubeOutcome outcome =
      game::item::RollCube(cube_id, *target, *user_.field()->rng());
  if (cube_id == game::item::kHermesCubeItemId) {
    outcome.equip.item.attribute = static_cast<int16_t>(
        outcome.equip.item.attribute | game::item::kBindedAttribute);
  }
  util::LogDebug("[Item] {} cube {} on {}: grade 0x{:X} -> 0x{:X}",
                 user_.character_id(), cube_id, equip_position,
                 target->equip.option.grade, outcome.equip.option.grade);
  if (fee > 0 && !user_.inventory().IncMoney(-fee, false)) {
    util::LogError("[Item] {} cube {} fee {} not charged", user_.character_id(),
                   cube_id, fee);
  }
  if (!memorial) {
    ApplyEquipUpgrade(*change, position, &outcome.equip, true);
    if (type == CubeCashSlotItemType::kInGameCube) {
      user_.socket().SendPacket(net::packets::user::UserRedCubeResult(
          user_.character_id(), outcome.grade_up, cube_id, position,
          outcome.equip));
    }
    ShowCubeEffect(cube_id, true);
    return;
  }
  if (user_.character_data().GetItem(
          InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition) !=
      nullptr) {
    ClearMemorialCube(false);
  }
  const std::optional<int64_t> held_sn = user_.inventory().TakeSerialNumber();
  if (!held_sn) {
    util::LogError("[Item] {} cube {} lost its held serial",
                   user_.character_id(), cube_id);
    user_.inventory().ApplyInventoryChange(*change, true);
    return;
  }
  game::item::ItemSlotEquip held = outcome.equip;
  held.sn = *held_sn;
  user_.mutable_character_data()
      .mutable_inventory(InventoryType::kHeld)
      .Put({.position = game::inventory::kMemorialCubeItemPosition,
            .sn = *held_sn,
            .item = held});
  auto& ex = user_.mutable_character_data().mutable_ex();
  ex.memorial_cube_item_id = cube_id;
  ex.memorial_cube_equip_position = equip_position;
  user_.MarkDirty();
  user_.inventory().ApplyInventoryChange(*change, true);
  const cube_packet::MemorialCubeInfo info{.item = &held,
                                           .equip_sn = equip_sn,
                                           .cube_item_id = cube_id,
                                           .equip_position = equip_position};
  const auto token = static_cast<uint64_t>(equip_sn);
  user_.socket().SendPacket(
      type == CubeCashSlotItemType::kWhiteCube
          ? cube_packet::WhiteAddtionalCubeResult(token, info)
          : cube_packet::MemorialCubeResult(token, info));
  user_.socket().SendPacket(cube_packet::MemorialCubeModified(info));
}

void UserItemUpgrade::OnCubeItemUseRequest(
    const int16_t cube_position, const int32_t cube_id,
    const int32_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  if (type == CubeCashSlotItemType::kItemOptionSlotExtend ||
      type == CubeCashSlotItemType::kPerfectItemOptionSlotExtend) {
    UseItemSlotExtendItem(InventoryType::kCash, cube_position, cube_id,
                          equip_position, false, now);
    return;
  }
  UseCubeItem(InventoryType::kCash, cube_position, cube_id, equip_position,
              now);
}

void UserItemUpgrade::OnFreeCubeItemUseRequest(
    const int16_t cube_position, const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(InventoryType::kConsume, cube_position);
  UseCubeItem(InventoryType::kConsume, cube_position,
              slot != nullptr ? game::item::Base(*slot).item_id : 0,
              equip_position, now);
}

void UserItemUpgrade::UseItemSlotExtendItem(
    const InventoryType tab, const int16_t stamp_position,
    const int32_t stamp_id, const int32_t equip_position, const bool additional,
    const std::chrono::steady_clock::time_point now) {
  namespace user_packet = net::packets::user;
  const auto show = [&](const bool success, const bool destroyed) {
    const net::OutPacket packet =
        additional ? user_packet::UserShowItemAdditionalSlotExtendEffect(
                         user_.character_id(), success, stamp_id, destroyed)
                   : user_packet::UserShowItemUnreleaseEffect(
                         user_.character_id(), success, stamp_id);
    if (!success || user_.field() == nullptr) {
      user_.socket().SendPacket(packet);
      return;
    }
    user_.field()->user_pool().Broadcast(packet);
  };
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} stamp {} on {} refused: {}", user_.character_id(),
                   stamp_id, equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
    show(false, false);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const bool cash = tab == InventoryType::kCash;
  const bool family =
      additional ? IsAdditionalSlotExtendItem(stamp_id)
                 : game::item::IsItemOptionSlotExtendItem(stamp_id) ||
                       (cash &&
                        game::item::GetCubeCashSlotItemType(stamp_id) ==
                            CubeCashSlotItemType::kPerfectItemOptionSlotExtend);
  if (!family || game::item::GetInventoryType(stamp_id) != tab) {
    refuse("not a stamp of this request");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused);
    return;
  }
  const wz::ItemTemplate* stamp = wz::ItemInfo::Get().GetItem(stamp_id);
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(tab, stamp_position);
  if (stamp == nullptr || slot == nullptr ||
      game::item::Base(*slot).item_id != stamp_id) {
    refuse("stamp not at the position");
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  if (const auto refused =
          game::item::CheckItemOptionSlotExtend(additional, *target)) {
    refuse(*refused);
    return;
  }
  const bool fragment =
      cash && !game::item::IsItemOptionSlotExtendItem(stamp_id);
  const auto change =
      PlanCubeUse(user_.character_data(), tab, stamp_position, stamp_id,
                  fragment, user_.inventory().available_item_sns());
  if (!change) {
    refuse("stamp or fragment does not fit");
    return;
  }
  const auto position = static_cast<int16_t>(equip_position);
  const game::item::SlotExtendOutcome outcome =
      game::item::UseItemOptionSlotExtend(*stamp, additional, *target,
                                          *user_.field()->rng());
  util::LogDebug("[Item] {} stamp {} on {}: success {} destroyed {}",
                 user_.character_id(), stamp_id, equip_position,
                 outcome.success, outcome.destroyed);
  if (outcome.destroyed) {
    ApplyEquipUpgrade(*change, position, nullptr, true);
  } else if (outcome.success) {
    ApplyEquipUpgrade(*change, position, &outcome.equip, true);
  } else {
    user_.inventory().ApplyInventoryChange(*change, true);
  }
  show(outcome.success, outcome.destroyed);
}

void UserItemUpgrade::OnItemSlotExtendItemUseRequest(
    const int16_t stamp_position, const int16_t equip_position,
    const bool additional, const std::chrono::steady_clock::time_point now) {
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(InventoryType::kConsume, stamp_position);
  UseItemSlotExtendItem(InventoryType::kConsume, stamp_position,
                        slot != nullptr ? game::item::Base(*slot).item_id : 0,
                        equip_position, additional, now);
}

void UserItemUpgrade::OnItemReleaseRequest(
    const int16_t glass_position, const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} reveal at {} with {} refused: {}",
                   user_.character_id(), equip_position, glass_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool insight = glass_position == game::item::kInsightReleaseSlot;
  int32_t glass_id = 0;
  int64_t fee = 0;
  if (insight) {
    fee = GetItemReleaseFee(*target);
    if (user_.character_data().character_stat().money < fee) {
      refuse("not enough meso");
      return;
    }
  } else {
    const game::item::ItemSlot* slot =
        user_.character_data().GetItem(InventoryType::kConsume, glass_position);
    const auto* glass = slot != nullptr
                            ? std::get_if<game::item::ItemSlotBundle>(slot)
                            : nullptr;
    if (glass == nullptr || !game::item::IsReleaseItem(glass->base.item_id)) {
      refuse("no glass at the position");
      return;
    }
    if ((glass->attribute & game::item::kProtectedAttribute) != 0) {
      refuse("glass sealed");
      return;
    }
    glass_id = glass->base.item_id;
    if (game::item::GetItemReleaseCostAppliedGlass(
            game::item::GetPotentialLevel(target->equip, target->equip_item),
            glass_id) != 0) {
      refuse("glass is not free at the equip's level");
      return;
    }
  }
  if (const auto refused = game::item::CheckItemRelease(glass_id, *target)) {
    refuse(*refused);
    return;
  }
  game::inventory::InventoryChange glass_use;
  if (!insight) {
    const auto used = game::inventory::PlanUse(
        user_.character_data(), InventoryType::kConsume, glass_position,
        glass_id, 1, util::NowUnixMillis());
    if (!used) {
      refuse("glass cannot be used");
      return;
    }
    glass_use = *used;
  }
  const game::item::ReleaseOutcome outcome =
      game::item::ReleasePotential(*target, *user_.field()->rng());
  if (fee > 0 && !user_.inventory().IncMoney(-fee, false)) {
    util::LogError("[Item] {} reveal fee {} not charged", user_.character_id(),
                   fee);
  }
  util::LogDebug("[Item] {} revealed {} for {} meso", user_.character_id(),
                 equip_position, fee);
  ApplyEquipUpgrade(glass_use, equip_position, &outcome.equip, true);
  user_.socket().SendPacket(net::packets::user::UserShowItemReleaseEffect(
      user_.character_id(), equip_position, outcome.additional_only));
}

void UserItemUpgrade::OnMemorialCubeOptionRequest(const uint16_t choice,
                                                  const uint64_t token) {
  const game::item::ItemSlot* held_slot = user_.character_data().GetItem(
      InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition);
  const auto* held = held_slot != nullptr
                         ? std::get_if<game::item::ItemSlotEquip>(held_slot)
                         : nullptr;
  const auto picked = static_cast<MemorialCubeChoice>(choice);
  if (held == nullptr || (picked != MemorialCubeChoice::kAfter &&
                          picked != MemorialCubeChoice::kBefore)) {
    util::LogDebug("[Item] {} CP 218 choice {} dropped: nothing pending",
                   user_.character_id(), choice);
    return;
  }
  const game::character::CharacterDataEx& ex = user_.character_data().ex();
  const int32_t cube_id = ex.memorial_cube_item_id;
  const int32_t equip_position = ex.memorial_cube_equip_position;
  const auto target = FindUpgradeTarget(equip_position);
  const bool matches = target && std::cmp_equal(target->equip.sn, token) &&
                       target->equip.base.item_id == held->base.item_id;
  if (!matches) {
    util::LogDebug("[Item] {} CP 218 token for {} is stale or forged",
                   user_.character_id(), equip_position);
  }
  const bool apply = matches && picked == MemorialCubeChoice::kAfter;
  game::item::ItemSlotEquip updated;
  if (apply) {
    updated = target->equip;
    updated.option.grade = static_cast<uint8_t>(
        (updated.option.grade & game::item::kAdditionalHiddenGrade) |
        (held->option.grade & ~game::item::kAdditionalHiddenGrade));
    std::copy_n(held->option.options.begin(),
                game::item::kMainPotentialOptionCount,
                updated.option.options.begin());
  }
  ClearMemorialCube(true);
  if (apply) {
    ApplyEquipUpgrade({}, static_cast<int16_t>(equip_position), &updated,
                      false);
  }
  if (matches && game::item::GetCubeCashSlotItemType(cube_id) ==
                     CubeCashSlotItemType::kMemorialCube) {
    ShowCubeEffect(cube_id, true);
  }
}

void UserItemUpgrade::OnItemOptionUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request, const bool additional,
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const int32_t scroll_id = request.scroll_id;
  const bool family = additional
                          ? game::item::IsAdditionalOptionUpgradeItem(scroll_id)
                          : game::item::IsItemOptionUpgradeItem(scroll_id) ||
                                game::item::IsEpicUpgradeItem(scroll_id) ||
                                game::item::IsUniqueUpgradeItem(scroll_id);
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* scroll_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* scroll = wz::ItemInfo::Get().GetItem(scroll_id);
  if (!family || scroll_slot == nullptr ||
      scroll_slot->base.item_id != scroll_id || scroll == nullptr ||
      scroll->cash() != 0) {
    RefuseUpgradeItemUse(request, "potential scroll not at the position");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), request.equip_position,
          game::item::kZeroLapisPosition)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    RefuseUpgradeItemUse(request, target.error());
    return;
  }
  const bool scroll_protected =
      (scroll_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = additional
                               ? game::item::CheckAdditionalOptModifyEquipItem(
                                     *scroll, scroll_protected, *target)
                               : game::item::CheckItemOptionModifyEquipItem(
                                     *scroll, scroll_protected, *target)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, request.scroll_position,
      scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    RefuseUpgradeItemUse(request, "potential scroll cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const game::item::UpgradeOutcome outcome =
      additional
          ? game::item::UseAdditionalOptUpgradeItem(
                *scroll, *target, GetUpgradeRates(), *user_.field()->rng())
          : game::item::UseItemOptionUpgradeItem(
                *scroll, *target, GetUpgradeRates(), *user_.field()->rng());
  util::LogDebug("[Item] {} potential scroll {} on {}: result {}",
                 user_.character_id(), scroll_id, equip_id,
                 static_cast<int>(std::to_underlying(outcome.result)));
  ApplyEquipUpgrade(*used, request.equip_position,
                    outcome.result == ItemUpgradeResult::kDestroyed
                        ? nullptr
                        : &outcome.equip,
                    true);
  ShowItemUpgradeEffect(request, equip_id, outcome.result);
}

}  // namespace lonems::user
