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

#include "account/account.h"
#include "db/account_rows.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/item/cube_constants.h"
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

// The cubes of that id a slot gives a Theme Park Owner roll, 0 if any is barred
[[nodiscard]] int32_t CarriedCubeCount(
    const game::inventory::Inventory& bag,
    const game::inventory::InventoryItem& slot, const int32_t cube_id,
    const int64_t now) {
  const auto* cube = std::get_if<game::item::ItemSlotBundle>(&slot.item);
  if (cube == nullptr || cube->base.item_id != cube_id ||
      cube->base.IsExpired(now) || bag.held(slot.position) != 0 ||
      (cube->attribute & game::item::kProtectedAttribute) != 0) {
    return 0;
  }
  return cube->number;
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

std::expected<UserItemUpgrade::CubeTarget, std::string_view>
UserItemUpgrade::CheckCubeTarget(const int32_t cube_id,
                                 const int32_t equip_position) const {
  const CubeCashSlotItemType type =
      game::item::GetCubeCashSlotItemType(cube_id);
  if (type == CubeCashSlotItemType::kNone &&
      !game::item::IsFreeMiracleCubeItem(cube_id)) {
    return std::unexpected("not a cube");
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), equip_position,
          game::item::kZeroLapisPosition)) {
    return std::unexpected(*refused);
  }
  const wz::ItemTemplate* cube = wz::ItemInfo::Get().GetItem(cube_id);
  if (cube == nullptr) {
    return std::unexpected("cube has no template");
  }
  auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    return std::unexpected(target.error());
  }
  const bool additional = type == CubeCashSlotItemType::kAdditionalUnrelease;
  if (const auto refused =
          additional ? game::item::CheckAdditionalUnRelease(*target)
                     : game::item::CheckUnReleaseEquipItem(*cube, *target)) {
    return std::unexpected(*refused);
  }
  const int64_t fee =
      game::item::IsCashCube(cube_id) ? GetItemReleaseFee(*target) : 0;
  return CubeTarget{.target = *std::move(target), .fee = fee};
}

game::item::CubeOutcome UserItemUpgrade::RollCubeTarget(
    const int32_t cube_id, const int32_t equip_position,
    const CubeTarget& checked) {
  game::item::CubeOutcome outcome =
      game::item::RollCube(cube_id, checked.target, *user_.field()->rng());
  if (cube_id == game::item::kHermesCubeItemId) {
    outcome.equip.item.attribute = static_cast<int16_t>(
        outcome.equip.item.attribute | game::item::kBindedAttribute);
  }
  util::LogDebug("[Item] {} cube {} on {}: grade 0x{:X} -> 0x{:X}",
                 user_.character_id(), cube_id, equip_position,
                 checked.target.equip.option.grade, outcome.equip.option.grade);
  if (checked.fee > 0 && !user_.inventory().IncMoney(-checked.fee, false)) {
    util::LogError("[Item] {} cube {} fee {} not charged", user_.character_id(),
                   cube_id, checked.fee);
  }
  return outcome;
}

const game::inventory::InventoryItem* UserItemUpgrade::FindCarriedCube(
    const int32_t cube_id) const {
  const std::optional<InventoryType> tab =
      game::item::GetInventoryType(cube_id);
  if (!tab) {
    return nullptr;
  }
  const auto& bag = user_.character_data().inventory(*tab);
  const int64_t now = util::NowUnixMillis();
  return bag.FindIf([&](const game::inventory::InventoryItem& slot) {
    return CarriedCubeCount(bag, slot, cube_id, now) > 0;
  });
}

int32_t UserItemUpgrade::CountCarriedCubes(const int32_t cube_id) const {
  const std::optional<InventoryType> tab =
      game::item::GetInventoryType(cube_id);
  if (!tab) {
    return 0;
  }
  const auto& bag = user_.character_data().inventory(*tab);
  const int64_t now = util::NowUnixMillis();
  int32_t count = 0;
  bag.ForEachItem([&](const game::inventory::InventoryItem& slot) {
    if (slot.position >= 1) {
      count += CarriedCubeCount(bag, slot, cube_id, now);
    }
  });
  return count;
}

std::expected<UserItemUpgrade::CubeTarget, std::string_view>
UserItemUpgrade::CheckNpcCube(const int32_t cube_id,
                              const int32_t equip_position,
                              const int64_t equip_sn) const {
  if (IsMemorialCube(cube_id)) {
    return std::unexpected("cube needs the client's choice window");
  }
  auto checked = CheckCubeTarget(cube_id, equip_position);
  if (!checked) {
    return checked;
  }
  if (checked->target.equip.sn != equip_sn ||
      checked->target.equip.base.IsExpired(util::NowUnixMillis()) ||
      user_.character_data()
              .inventory(InventoryType::kEquip)
              .held(static_cast<int16_t>(equip_position)) != 0) {
    return std::unexpected("equip moved");
  }
  return checked;
}

std::expected<int64_t, std::string_view> UserItemUpgrade::QuoteNpcCube(
    const int32_t cube_id, const int32_t equip_position,
    const int64_t equip_sn) const {
  return CheckNpcCube(cube_id, equip_position, equip_sn)
      .transform([](const CubeTarget& checked) { return checked.fee; });
}

std::expected<game::item::ItemSlotEquip, std::string_view>
UserItemUpgrade::UseNpcCube(const NpcCubeRequest& request) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} NPC cube {} on {} refused: {}",
                   user_.character_id(), request.cube_id,
                   request.equip_position, why);
    return std::unexpected(why);
  };
  if (const auto refused = CheckUpgradeState()) {
    return refuse(*refused);
  }
  if (request.maple_points < 0 ||
      (!request.carried && request.maple_points == 0)) {
    return refuse("no payment");
  }
  if (user_.account().maple_point() < request.maple_points) {
    return refuse("not enough Maple Points");
  }
  const auto checked =
      CheckNpcCube(request.cube_id, request.equip_position, request.equip_sn);
  if (!checked) {
    return refuse(checked.error());
  }
  if (user_.character_data().character_stat().money < checked->fee) {
    return refuse("not enough meso for the reveal fee");
  }
  const game::inventory::InventoryItem* carried =
      FindCarriedCube(request.cube_id);
  if ((carried != nullptr) != request.carried) {
    return refuse("cube supply changed");
  }
  const bool cash = game::item::GetCubeCashSlotItemType(request.cube_id) !=
                    CubeCashSlotItemType::kNone;
  const InventoryType tab =
      cash ? InventoryType::kCash : InventoryType::kConsume;
  const size_t sns = user_.inventory().available_item_sns();
  const size_t charge_sns =
      request.maple_points > 0 &&
              !user_.account().CanAppendCharge(db::CashCurrency::kMaplePoint, 0,
                                               -request.maple_points)
          ? 1
          : 0;
  if (sns < charge_sns) {
    return refuse("no item serial free");
  }
  std::expected<game::inventory::InventoryChange,
                game::inventory::InventoryError>
      change;
  if (carried != nullptr) {
    change = PlanCubeUse(user_.character_data(), tab, carried->position,
                         request.cube_id, cash, sns - charge_sns);
  } else if (cash) {
    game::inventory::PlanBuilder builder(user_.character_data());
    builder.Add(game::item::GetCubeBonusItemId(request.cube_id), 1, 0);
    change = builder.Finish(sns - charge_sns);
  }
  if (!change) {
    return refuse("cube or fragment does not fit");
  }
  if (request.maple_points > 0 &&
      !user_.inventory().IncMaplePoint(-request.maple_points, false)) {
    return refuse("Maple Points not charged");
  }
  const game::item::CubeOutcome outcome =
      RollCubeTarget(request.cube_id, request.equip_position, *checked);
  ApplyEquipUpgrade(*change, static_cast<int16_t>(request.equip_position),
                    &outcome.equip, false);
  ShowCubeEffect(request.cube_id, true);
  return outcome.equip;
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
  const auto checked = CheckCubeTarget(cube_id, equip_position);
  if (!checked) {
    refuse(checked.error());
    return;
  }
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(tab, cube_position);
  if (slot == nullptr || game::item::Base(*slot).item_id != cube_id) {
    refuse("cube not at the position");
    return;
  }
  const UpgradeTarget* target = &checked->target;
  const int64_t fee = checked->fee;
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
  const game::item::CubeOutcome outcome =
      RollCubeTarget(cube_id, equip_position, *checked);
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

namespace {

constexpr UserActivities kStoneShieldServiceBlockers{
    UserActivity::kShop,         UserActivity::kTrunk,
    UserActivity::kTrunkMove,    UserActivity::kMiniRoom,
    UserActivity::kMiniRoomSave, UserActivity::kStoreBank,
    UserActivity::kGachapon};

[[nodiscard]] const game::inventory::InventoryItem* FindBagEquip(
    const game::character::CharacterData& character, const int16_t position) {
  const auto& equips = character.inventory(InventoryType::kEquip);
  if (position < 1 || std::cmp_greater(position, equips.slot_count())) {
    return nullptr;
  }
  return equips.Find(position);
}

[[nodiscard]] std::expected<game::item::ItemSlotEquip, std::string_view>
CheckStoneShieldSlot(const game::character::CharacterData& character,
                     const game::inventory::InventoryItem& slot,
                     const int64_t now) {
  const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot.item);
  if (equip == nullptr ||
      equip->base.item_id != game::constants::kStoneShieldItemId) {
    return std::unexpected("Stone Shield changed");
  }
  if (character.inventory(InventoryType::kEquip).held(slot.position) != 0) {
    return std::unexpected("Stone Shield held");
  }
  if (equip->base.IsExpired(now)) {
    return std::unexpected("Stone Shield expired");
  }
  if (equip->IsProtectedItem()) {
    return std::unexpected("Stone Shield sealed");
  }
  if (equip->IsVestige()) {
    return std::unexpected("Stone Shield trace");
  }
  return *equip;
}

[[nodiscard]] std::expected<game::item::ItemSlotEquip, std::string_view>
CheckStoneShieldSource(const game::character::CharacterData& character,
                       const game::inventory::InventoryItem& slot,
                       const int64_t now) {
  const auto equip = CheckStoneShieldSlot(character, slot, now);
  if (!equip) {
    return equip;
  }
  if (const auto refused = game::item::CheckTransferablePotential(*equip)) {
    return std::unexpected(*refused);
  }
  return *equip;
}

[[nodiscard]] std::expected<game::item::ItemSlotEquip, std::string_view>
CheckEmptyStoneShieldTarget(const game::character::CharacterData& character,
                            const game::inventory::InventoryItem& slot,
                            const int64_t now) {
  const auto equip = CheckStoneShieldSlot(character, slot, now);
  if (!equip) {
    return equip;
  }
  if (equip->GetGrade() != 0 || equip->IsAdditionalOpt() ||
      !equip->IsAdditionalReleased()) {
    return std::unexpected("Stone Shield not empty");
  }
  return *equip;
}

[[nodiscard]] std::expected<game::item::ItemSlotEquip, std::string_view>
CheckBagSecondary(const game::character::CharacterData& character,
                  const game::inventory::InventoryItem& slot,
                  const bool require_potential, const int64_t now) {
  const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot.item);
  if (equip == nullptr) {
    return std::unexpected("secondary changed");
  }
  if (character.inventory(InventoryType::kEquip).held(slot.position) != 0) {
    return std::unexpected("secondary held");
  }
  if (equip->base.IsExpired(now)) {
    return std::unexpected("secondary expired");
  }
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(equip->base.item_id);
  if (item == nullptr) {
    return std::unexpected("secondary changed");
  }
  const game::item::UpgradeTarget target{.equip = *equip, .equip_item = *item};
  if (const auto refused =
          game::item::CheckSecondaryPotentialTransferEquip(target)) {
    return std::unexpected(*refused);
  }
  if (require_potential) {
    if (const auto refused = game::item::CheckTransferablePotential(*equip)) {
      return std::unexpected(*refused);
    }
  }
  return *equip;
}

[[nodiscard]] bool NeedsMaplePointChargeSerial(const User& user,
                                               const int32_t price) {
  return price > 0 && !user.account().CanAppendCharge(
                          db::CashCurrency::kMaplePoint, 0, -price);
}

}  // namespace

std::expected<int16_t, std::string_view> UserItemUpgrade::BuyStoneShield() {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} Stone Shield buy refused: {}",
                   user_.character_id(), why);
    return std::unexpected(why);
  };
  if (const auto refused = CheckUpgradeState()) {
    return refuse(*refused);
  }
  if (user_.Busy(kStoneShieldServiceBlockers)) {
    return refuse("busy");
  }
  const int32_t price = game::constants::kStoneShieldPrice;
  if (user_.account().maple_point() < price) {
    return refuse("not enough Maple Points");
  }
  const wz::ItemTemplate* shield_item =
      wz::ItemInfo::Get().GetItem(game::constants::kStoneShieldItemId);
  if (shield_item == nullptr) {
    return refuse("Stone Shield missing");
  }
  const size_t needed_sns =
      1U + (NeedsMaplePointChargeSerial(user_, price) ? 1U : 0U);
  if (user_.inventory().available_item_sns() < needed_sns) {
    return refuse("no item serial free");
  }
  const game::item::ItemSlot shield = game::item::MakeItem(
      *shield_item, game::constants::kStoneShieldItemId, 1, 0, 0);
  const auto change =
      game::inventory::PlanPlace(user_.character_data(), shield);
  if (!change) {
    return refuse("equip inventory full");
  }
  if (!user_.inventory().IncMaplePoint(-price, false)) {
    return refuse("Maple Points not charged");
  }
  const int16_t position = change->operations().front().position;
  user_.inventory().ApplyInventoryChange(*change, false);
  util::LogInfo("[Item] {} bought Stone Shield in slot {} for {} Cash",
                user_.character_id(), position, price);
  return position;
}

std::vector<SecondaryTransferEquip>
UserItemUpgrade::ListTransferableSecondaries(
    const bool require_potential) const {
  std::vector<SecondaryTransferEquip> list;
  const auto& character = user_.character_data();
  const auto& equips = character.inventory(InventoryType::kEquip);
  const int64_t now = util::NowUnixMillis();
  for (int16_t position = 1; std::cmp_less_equal(position, equips.slot_count());
       ++position) {
    const game::inventory::InventoryItem* slot = equips.Find(position);
    if (slot == nullptr) {
      continue;
    }
    const auto equip =
        CheckBagSecondary(character, *slot, require_potential, now);
    if (!equip) {
      continue;
    }
    list.push_back({.position = position,
                    .item_id = equip->base.item_id,
                    .sn = slot->sn,
                    .equip = *equip});
  }
  return list;
}

std::vector<SecondaryTransferEquip>
UserItemUpgrade::ListTransferableStoneShields() const {
  std::vector<SecondaryTransferEquip> list;
  const auto& character = user_.character_data();
  const auto& equips = character.inventory(InventoryType::kEquip);
  const int64_t now = util::NowUnixMillis();
  for (int16_t position = 1; std::cmp_less_equal(position, equips.slot_count());
       ++position) {
    const game::inventory::InventoryItem* slot = equips.Find(position);
    if (slot == nullptr || game::item::Base(slot->item).item_id !=
                               game::constants::kStoneShieldItemId) {
      continue;
    }
    const auto equip = CheckStoneShieldSource(character, *slot, now);
    if (!equip) {
      continue;
    }
    list.push_back({.position = position,
                    .item_id = game::constants::kStoneShieldItemId,
                    .sn = slot->sn,
                    .equip = *equip});
  }
  return list;
}

std::vector<SecondaryTransferEquip> UserItemUpgrade::ListEmptyStoneShields()
    const {
  std::vector<SecondaryTransferEquip> list;
  const auto& character = user_.character_data();
  const auto& equips = character.inventory(InventoryType::kEquip);
  const int64_t now = util::NowUnixMillis();
  for (int16_t position = 1; std::cmp_less_equal(position, equips.slot_count());
       ++position) {
    const game::inventory::InventoryItem* slot = equips.Find(position);
    if (slot == nullptr || game::item::Base(slot->item).item_id !=
                               game::constants::kStoneShieldItemId) {
      continue;
    }
    const auto equip = CheckEmptyStoneShieldTarget(character, *slot, now);
    if (!equip) {
      continue;
    }
    list.push_back({.position = position,
                    .item_id = game::constants::kStoneShieldItemId,
                    .sn = slot->sn,
                    .equip = *equip});
  }
  return list;
}

std::expected<StoneShieldTransferQuote, std::string_view>
UserItemUpgrade::QuoteSecondaryToStoneShield(
    const int16_t secondary_position, const int64_t secondary_sn,
    const std::optional<TargetStoneShield> target_shield) const {
  if (const auto refused = CheckUpgradeState()) {
    return std::unexpected(*refused);
  }
  if (user_.Busy(kStoneShieldServiceBlockers)) {
    return std::unexpected("busy");
  }
  const auto& character = user_.character_data();
  const int64_t now = util::NowUnixMillis();
  const game::inventory::InventoryItem* slot =
      FindBagEquip(character, secondary_position);
  if (slot == nullptr || slot->sn != secondary_sn) {
    return std::unexpected("secondary changed");
  }
  const auto equip = CheckBagSecondary(character, *slot, true, now);
  if (!equip) {
    return std::unexpected(equip.error());
  }
  std::optional<SecondaryTransferEquip> existing_shield;
  int32_t price = game::constants::kSecondaryTransferPrice;
  if (target_shield) {
    if (target_shield->position == secondary_position) {
      return std::unexpected("Stone Shield changed");
    }
    const game::inventory::InventoryItem* shield_slot =
        FindBagEquip(character, target_shield->position);
    if (shield_slot == nullptr || shield_slot->sn != target_shield->sn) {
      return std::unexpected("Stone Shield changed");
    }
    const auto shield_equip =
        CheckEmptyStoneShieldTarget(character, *shield_slot, now);
    if (!shield_equip) {
      return std::unexpected(shield_equip.error());
    }
    existing_shield =
        SecondaryTransferEquip{.position = target_shield->position,
                               .item_id = game::constants::kStoneShieldItemId,
                               .sn = shield_slot->sn,
                               .equip = *shield_equip};
    price = game::constants::kSecondaryTransferExistingShieldPrice;
  } else {
    if (wz::ItemInfo::Get().GetItem(game::constants::kStoneShieldItemId) ==
        nullptr) {
      return std::unexpected("Stone Shield missing");
    }
    if (game::inventory::GetEmptySlotCount(
            character.inventory(InventoryType::kEquip)) == 0) {
      return std::unexpected("equip inventory full");
    }
  }
  if (user_.account().maple_point() < price) {
    return std::unexpected("not enough Maple Points");
  }
  return StoneShieldTransferQuote{.secondary = {.position = secondary_position,
                                                .item_id = equip->base.item_id,
                                                .sn = slot->sn,
                                                .equip = *equip},
                                  .shield = std::move(existing_shield),
                                  .price = price};
}

std::expected<int16_t, std::string_view>
UserItemUpgrade::TransferSecondaryToStoneShield(
    const int16_t secondary_position, const int64_t secondary_sn,
    const std::optional<TargetStoneShield> target_shield) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} secondary->Stone Shield refused: {}",
                   user_.character_id(), why);
    return std::unexpected(why);
  };
  const auto quote = QuoteSecondaryToStoneShield(secondary_position,
                                                 secondary_sn, target_shield);
  if (!quote) {
    return refuse(quote.error());
  }
  const bool existing = quote->shield.has_value();
  const size_t needed_sns =
      (existing ? 0U : 1U) +
      (NeedsMaplePointChargeSerial(user_, quote->price) ? 1U : 0U);
  if (user_.inventory().available_item_sns() < needed_sns) {
    return refuse("no item serial free");
  }
  const auto clear_pending = [&](const int16_t pos) {
    if (pams_song_target_ && pams_song_target_->position == pos) {
      pams_song_target_.reset();
    }
    if (user_.character_data().ex().memorial_cube_equip_position == pos &&
        user_.character_data().GetItem(
            InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition) !=
            nullptr) {
      ClearMemorialCube(true);
    }
  };
  game::item::ItemSlotEquip cleared_secondary = quote->secondary.equip;
  game::item::ClearPotential(cleared_secondary);
  if (existing) {
    const int16_t shield_position = quote->shield->position;
    game::item::ItemSlotEquip updated_shield = quote->shield->equip;
    game::item::CopyPotential(quote->secondary.equip, updated_shield);
    game::inventory::InventoryChange change;
    if (!change.Push({.type = game::inventory::InventoryOperationType::kAdd,
                      .tab = InventoryType::kEquip,
                      .position = shield_position,
                      .value = 1,
                      .item_id = updated_shield.base.item_id,
                      .date_expire = updated_shield.base.date_expire,
                      .client_only = true}) ||
        !change.Push({.type = game::inventory::InventoryOperationType::kAdd,
                      .tab = InventoryType::kEquip,
                      .position = secondary_position,
                      .value = 1,
                      .item_id = cleared_secondary.base.item_id,
                      .date_expire = cleared_secondary.base.date_expire,
                      .client_only = true})) {
      return refuse("inventory change failed");
    }
    if (!user_.inventory().IncMaplePoint(-quote->price, false)) {
      return refuse("Maple Points not charged");
    }
    clear_pending(secondary_position);
    clear_pending(shield_position);
    auto& equips =
        user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
    if (const auto* found_shield = equips.Find(shield_position)) {
      game::inventory::InventoryItem updated = *found_shield;
      updated.item = std::move(updated_shield);
      equips.Put(std::move(updated));
    }
    if (const auto* found_secondary = equips.Find(secondary_position)) {
      game::inventory::InventoryItem updated = *found_secondary;
      updated.item = std::move(cleared_secondary);
      equips.Put(std::move(updated));
    }
    user_.inventory().ApplyInventoryChange(change, false);
    util::LogInfo(
        "[Item] {} transferred secondary {} (slot {}, sn {}) potential to "
        "existing Stone Shield (slot {}, sn {}) for {} Cash",
        user_.character_id(), quote->secondary.item_id, secondary_position,
        secondary_sn, shield_position, quote->shield->sn, quote->price);
    return shield_position;
  }
  const wz::ItemTemplate* shield_item =
      wz::ItemInfo::Get().GetItem(game::constants::kStoneShieldItemId);
  if (shield_item == nullptr) {
    return refuse("Stone Shield missing");
  }
  game::item::ItemSlot new_shield_slot = game::item::MakeItem(
      *shield_item, game::constants::kStoneShieldItemId, 1, 0, 0);
  game::item::CopyPotential(
      quote->secondary.equip,
      std::get<game::item::ItemSlotEquip>(new_shield_slot));
  auto change =
      game::inventory::PlanPlace(user_.character_data(), new_shield_slot);
  if (!change) {
    return refuse("equip inventory full");
  }
  const int16_t shield_position = change->operations().front().position;
  if (!change->Push({.type = game::inventory::InventoryOperationType::kAdd,
                     .tab = InventoryType::kEquip,
                     .position = secondary_position,
                     .value = 1,
                     .item_id = cleared_secondary.base.item_id,
                     .date_expire = cleared_secondary.base.date_expire,
                     .client_only = true})) {
    return refuse("inventory change failed");
  }
  if (!user_.inventory().IncMaplePoint(-quote->price, false)) {
    return refuse("Maple Points not charged");
  }
  clear_pending(secondary_position);
  auto& equips =
      user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  if (const auto* found = equips.Find(secondary_position)) {
    game::inventory::InventoryItem updated = *found;
    updated.item = std::move(cleared_secondary);
    equips.Put(std::move(updated));
  }
  user_.inventory().ApplyInventoryChange(*change, false, &new_shield_slot);
  const auto* created = equips.Find(shield_position);
  util::LogInfo(
      "[Item] {} transferred secondary {} (slot {}, sn {}) potential to new "
      "Stone Shield in slot {} (sn {}) for {} Cash",
      user_.character_id(), quote->secondary.item_id, secondary_position,
      secondary_sn, shield_position, created != nullptr ? created->sn : 0,
      quote->price);
  return shield_position;
}

std::expected<StoneShieldTransferQuote, std::string_view>
UserItemUpgrade::QuoteStoneShieldToSecondary(const int16_t shield_position,
                                             const int64_t shield_sn,
                                             const int16_t secondary_position,
                                             const int64_t secondary_sn) const {
  if (const auto refused = CheckUpgradeState()) {
    return std::unexpected(*refused);
  }
  if (user_.Busy(kStoneShieldServiceBlockers)) {
    return std::unexpected("busy");
  }
  if (shield_position == secondary_position) {
    return std::unexpected("Stone Shield changed");
  }
  const auto& character = user_.character_data();
  const int64_t now = util::NowUnixMillis();
  const game::inventory::InventoryItem* shield_slot =
      FindBagEquip(character, shield_position);
  if (shield_slot == nullptr || shield_slot->sn != shield_sn) {
    return std::unexpected("Stone Shield changed");
  }
  const auto shield_equip =
      CheckStoneShieldSource(character, *shield_slot, now);
  if (!shield_equip) {
    return std::unexpected(shield_equip.error());
  }
  const game::inventory::InventoryItem* secondary_slot =
      FindBagEquip(character, secondary_position);
  if (secondary_slot == nullptr || secondary_slot->sn != secondary_sn) {
    return std::unexpected("secondary changed");
  }
  const auto secondary_equip =
      CheckBagSecondary(character, *secondary_slot, false, now);
  if (!secondary_equip) {
    return std::unexpected(secondary_equip.error());
  }
  if (user_.account().maple_point() <
      game::constants::kSecondaryTransferPrice) {
    return std::unexpected("not enough Maple Points");
  }
  return StoneShieldTransferQuote{
      .secondary = {.position = secondary_position,
                    .item_id = secondary_equip->base.item_id,
                    .sn = secondary_slot->sn,
                    .equip = *secondary_equip},
      .shield =
          SecondaryTransferEquip{.position = shield_position,
                                 .item_id = game::constants::kStoneShieldItemId,
                                 .sn = shield_slot->sn,
                                 .equip = *shield_equip},
      .price = game::constants::kSecondaryTransferPrice};
}

std::expected<void, std::string_view>
UserItemUpgrade::TransferStoneShieldToSecondary(
    const int16_t shield_position, const int64_t shield_sn,
    const int16_t secondary_position, const int64_t secondary_sn) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} Stone Shield->secondary refused: {}",
                   user_.character_id(), why);
    return std::unexpected(why);
  };
  const auto quote = QuoteStoneShieldToSecondary(
      shield_position, shield_sn, secondary_position, secondary_sn);
  if (!quote || !quote->shield) {
    return refuse(quote ? std::string_view("Stone Shield changed")
                        : quote.error());
  }
  const size_t needed_sns =
      NeedsMaplePointChargeSerial(user_, quote->price) ? 1U : 0U;
  if (user_.inventory().available_item_sns() < needed_sns) {
    return refuse("no item serial free");
  }
  const auto remove_shield = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kEquip, shield_position,
      game::constants::kStoneShieldItemId, 1, util::NowUnixMillis());
  if (!remove_shield) {
    return refuse("Stone Shield changed");
  }
  if (!user_.inventory().IncMaplePoint(-quote->price, false)) {
    return refuse("Maple Points not charged");
  }
  if (pams_song_target_ && pams_song_target_->position == shield_position) {
    pams_song_target_.reset();
  }
  if (user_.character_data().ex().memorial_cube_equip_position ==
          shield_position &&
      user_.character_data().GetItem(
          InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition) !=
          nullptr) {
    ClearMemorialCube(true);
  }
  game::item::ItemSlotEquip updated_secondary = quote->secondary.equip;
  game::item::CopyPotential(quote->shield->equip, updated_secondary);
  ApplyEquipUpgrade(*remove_shield, secondary_position, &updated_secondary,
                    false);
  util::LogInfo(
      "[Item] {} transferred Stone Shield (slot {}, sn {}) potential to "
      "secondary {} (slot {}, sn {}) for {} Cash",
      user_.character_id(), shield_position, shield_sn,
      quote->secondary.item_id, secondary_position, secondary_sn, quote->price);
  return {};
}

}  // namespace lonems::user
