#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <string_view>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/nebulite.h"
#include "game/item/zero_weapon.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/real_equip.h"
#include "net/client_socket.h"
#include "net/packets/user/nebulite_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/string_info.h"

namespace lonems::user {

namespace {

using game::inventory::InventoryType;

using game::item::UpgradeTarget;

}  // namespace

std::optional<std::string_view> UserItemUpgrade::CheckNebuliteRequest(
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    return refused;
  }
  if (user_.field()->field_template().field_type() ==
      game::stat::kFieldTypePvp) {
    return "battle mode field";
  }
  return std::nullopt;
}

std::expected<UpgradeTarget, std::string_view>
UserItemUpgrade::FindSocketTarget(const int32_t position) const {
  if (position == game::constants::kZeroEgoEquipPosition) {
    if (!game::job::IsZeroJob(user_.character_data().character_stat().job)) {
      return std::unexpected("Zero weapon position for a non Zero");
    }
    if (const auto refused = game::item::CheckZeroWeaponUpgrade(
            user_.character_data(), position, game::item::kZeroLapisPosition)) {
      return std::unexpected(*refused);
    }
  } else if (position <= 0) {
    return std::unexpected("worn equip");
  }
  return FindUpgradeTarget(position);
}

void UserItemUpgrade::ShowNebuliteEffect(const bool success,
                                         const std::string_view chat_line) {
  const net::OutPacket packet = net::packets::user::UserShowNebuliteEffect(
      user_.character_id(), success, chat_line);
  if (!success || user_.field() == nullptr) {
    user_.socket().SendPacket(packet);
    return;
  }
  user_.field()->user_pool().Broadcast(packet);
}

void UserItemUpgrade::OnSocketCreateRequest(
    const int16_t creator_position, const int32_t creator_id,
    const int32_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::SocketAddResult;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} socket creator {} on {} refused: {}",
                   user_.character_id(), creator_id, equip_position, why);
    enchant_session_.socket_create_roll.reset();
    user_.socket().SendPacket(
        net::packets::user::SocketAddResult(SocketAddResult::kFailure));
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const wz::ItemTemplate* creator = wz::ItemInfo::Get().GetItem(creator_id);
  if (!game::item::IsSocketCreatorItem(creator_id) || creator == nullptr) {
    refuse("not a socket creator");
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, creator_position,
      creator_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("creator not at the position");
    return;
  }
  const auto target = FindSocketTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const auto gender = static_cast<game::character::Gender>(
      user_.character_data().character_stat().gender);
  if (const auto refused = game::item::CheckSocketCreate(*target, gender)) {
    refuse(*refused);
    return;
  }
  const bool success =
      game::item::RollSocketCreate(*creator, *user_.field()->rng());
  util::LogDebug("[Item] {} socket creator {} on {}: {}", user_.character_id(),
                 creator_id, equip_position, success ? "added" : "failed");
  if (success) {
    game::item::ItemSlotEquip updated = target->equip;
    game::item::AddSocket(updated);
    ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &updated,
                      false);
  } else {
    user_.inventory().ApplyInventoryChange(*used, false);
  }
  if (equip_position == game::constants::kZeroEgoEquipPosition) {
    enchant_session_.socket_create_roll.reset();
  } else {
    enchant_session_.socket_create_roll =
        EquipmentEnchantSession::PendingRoll{.success = success};
  }
  user_.socket().SendPacket(net::packets::user::SocketAddResult(
      success ? SocketAddResult::kRolledSuccess
              : SocketAddResult::kRolledFailure));
}

void UserItemUpgrade::OnSocketCreateResultAck() {
  using game::constants::SocketAddResult;
  if (!enchant_session_.socket_create_roll) {
    util::LogDebug("[Item] {} CP 170 with no socket roll",
                   user_.character_id());
    return;
  }
  user_.socket().SendPacket(net::packets::user::SocketAddResult(
      enchant_session_.socket_create_roll->success
          ? SocketAddResult::kSuccess
          : SocketAddResult::kFailure));
  enchant_session_.socket_create_roll.reset();
}

void UserItemUpgrade::OnNebuliteMountRequest(
    const int16_t nebulite_position, const int32_t nebulite_id,
    const int32_t equip_position, const uint32_t socket,
    const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} nebulite {} mount on {} refused: {}",
                   user_.character_id(), nebulite_id, equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
    ShowNebuliteEffect(false, nc::kNebuliteMountFailureText);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  if (socket != nc::kMountableSocketIndex) {
    refuse("socket index is not 0");
    return;
  }
  if (!game::item::IsNebuliteItem(nebulite_id) ||
      wz::ItemOptionInfo::Get().GetNebulite(nebulite_id) == nullptr) {
    refuse("not a nebulite");
    return;
  }
  const auto used = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kInstall, nebulite_position,
      nebulite_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("nebulite not at the position");
    return;
  }
  const auto target = FindSocketTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const auto gender = static_cast<game::character::Gender>(
      user_.character_data().character_stat().gender);
  if (const auto refused =
          game::item::CheckNebuliteMount(*target, gender, nebulite_id)) {
    refuse(*refused);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  game::item::MountNebulite(updated, nebulite_id);
  util::LogDebug("[Item] {} nebulite {} mounted on {}", user_.character_id(),
                 nebulite_id, equip_position);
  ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &updated,
                    true);
  ShowNebuliteEffect(true, nc::kNebuliteMountSuccessText);
}

void UserItemUpgrade::OnAlienCubeUse(
    const int16_t cube_position, const int32_t nebulite_position,
    const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why,
                          const bool inventory_full = false) {
    util::LogDebug("[Item] {} Alien Cube on {} refused: {}",
                   user_.character_id(), nebulite_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
    if (inventory_full) {
      ShowNebuliteEffect(false, nc::kNebuliteInventoryFullText);
    }
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  if (nebulite_position <= 0 ||
      nebulite_position > std::numeric_limits<int16_t>::max()) {
    refuse("bad nebulite position");
    return;
  }
  const auto position = static_cast<int16_t>(nebulite_position);
  const game::item::ItemSlot* nebulite =
      user_.character_data().GetItem(InventoryType::kInstall, position);
  if (nebulite == nullptr) {
    refuse("no nebulite at the position");
    return;
  }
  if (const auto refused = game::item::CheckRerollableNebulite(*nebulite)) {
    refuse(*refused);
    return;
  }
  const int32_t nebulite_id = game::item::Base(*nebulite).item_id;
  const int32_t rolled =
      game::item::RollAlienCube(nebulite_id, *user_.field()->rng());
  if (rolled == 0) {
    refuse("no nebulite of the grade");
    return;
  }
  const int64_t now_millis = util::NowUnixMillis();
  const int64_t nebulite_expire = game::item::Base(*nebulite).date_expire;
  if ((nebulite_expire != 0 && nebulite_expire <= now_millis) ||
      !game::inventory::PlanRemoveAt(user_.character_data(),
                                     InventoryType::kCash, cube_position,
                                     nc::kAlienCubeItemId, 1, now_millis)) {
    refuse("cube missing or an item expired");
    return;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.RemoveAt(InventoryType::kCash, cube_position, nc::kAlienCubeItemId,
                   1);
  builder.RemoveAt(InventoryType::kInstall, position, nebulite_id, 1);
  builder.Add(rolled, 1, 0);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse("cube or nebulite does not fit",
           change.error() == game::inventory::InventoryError::kInventoryFull);
    return;
  }
  util::LogDebug("[Item] {} Alien Cube: nebulite {} -> {}",
                 user_.character_id(), nebulite_id, rolled);
  user_.inventory().ApplyInventoryChange(*change, true);
  const wz::SocketOption* option =
      wz::ItemOptionInfo::Get().GetNebulite(rolled);
  ShowNebuliteEffect(true,
                     std::format(nc::kAlienCubeResultFormat,
                                 wz::StringInfo::Get().GetItemName(rolled),
                                 option != nullptr ? option->string : ""));
}

void UserItemUpgrade::OnNebuliteDiffuserUse(
    const int16_t diffuser_position, const int32_t equip_position,
    const uint32_t socket, const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} Nebulite Diffuser on {} refused: {}",
                   user_.character_id(), equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
    ShowNebuliteEffect(false, nc::kNebuliteDiffuseFailureText);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  if (socket != nc::kMountableSocketIndex) {
    refuse("socket index is not 0");
    return;
  }
  const auto used = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kCash, diffuser_position,
      nc::kNebuliteDiffuserItemId, 1, util::NowUnixMillis());
  if (!used) {
    refuse("diffuser not at the position");
    return;
  }
  const auto target = FindSocketTarget(equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const auto gender = static_cast<game::character::Gender>(
      user_.character_data().character_stat().gender);
  if (const auto refused = game::item::CheckNebuliteDiffuse(*target, gender)) {
    refuse(*refused);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  util::LogDebug("[Item] {} Nebulite Diffuser on {} destroyed socket {}",
                 user_.character_id(), equip_position,
                 updated.option.sockets[0]);
  game::item::EmptySocket(updated);
  ApplyEquipUpgrade(*used, static_cast<int16_t>(equip_position), &updated,
                    true);
  ShowNebuliteEffect(true, nc::kNebuliteDiffuseSuccessText);
}

void UserItemUpgrade::OnNebuliteFusionRequest(
    const game::item::NebuliteFusionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  namespace nc = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} nebulite fusion {} + {} refused: {}",
                   user_.character_id(), request.first_id, request.second_id,
                   why);
    user_.socket().SendPacket(net::packets::user::UserNebuliteFusionResult(
        user_.character_id(), false, nc::kNoFusionResultItemId));
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const game::character::SkillRecord* skill =
      user_.character_data().GetSkillRecord(game::skill::SkillIdValue(
          game::skill::SkillId::kCommonNebuliteFusion));
  if (skill == nullptr || skill->level < 1) {
    refuse("no Nebulite Fusion skill");
    return;
  }
  const auto input = [&](const int16_t position, const int32_t item_id)
      -> std::expected<const game::item::ItemSlot*, std::string_view> {
    const game::item::ItemSlot* item =
        position > 0
            ? user_.character_data().GetItem(InventoryType::kInstall, position)
            : nullptr;
    if (item == nullptr || game::item::Base(*item).item_id != item_id) {
      return std::unexpected("nebulite not at the position");
    }
    if (const auto refused = game::item::CheckRerollableNebulite(*item)) {
      return std::unexpected(*refused);
    }
    if (game::item::Base(*item).IsCashItem()) {
      return std::unexpected("cash nebulite");
    }
    const int64_t expire = game::item::Base(*item).date_expire;
    if (expire != 0 && expire <= util::NowUnixMillis()) {
      return std::unexpected("expired nebulite");
    }
    return item;
  };
  const auto first = input(request.first_position, request.first_id);
  const auto second = input(request.second_position, request.second_id);
  if (!first || !second) {
    refuse(!first ? first.error() : second.error());
    return;
  }
  const bool one_stack = request.first_position == request.second_position;
  if (one_stack) {
    const auto* bundle = std::get_if<game::item::ItemSlotBundle>(*first);
    if (bundle == nullptr || bundle->number < 2) {
      refuse("one nebulite used twice");
      return;
    }
  }
  const std::optional<game::item::FusionFee> fee = game::item::GetFusionFee(
      std::max(game::item::GetNebuliteGrade(request.first_id),
               game::item::GetNebuliteGrade(request.second_id)));
  if (!fee) {
    refuse("no fee for the grade");
    return;
  }
  if (fee->money != request.money || fee->tickets != request.tickets) {
    util::LogDebug("[Item] {} fusion fee {} / {} differs from client {} / {}",
                   user_.character_id(), fee->money, fee->tickets,
                   request.money, request.tickets);
  }
  if (user_.character_data().character_stat().money < fee->money) {
    refuse("not enough mesos");
    return;
  }
  const int32_t rolled = game::item::RollNebuliteFusion(
      request.first_id, request.second_id, *user_.field()->rng());
  if (rolled == 0) {
    refuse("no nebulite of the grade");
    return;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  if (one_stack) {
    builder.RemoveAt(InventoryType::kInstall, request.first_position,
                     request.first_id, 2);
  } else {
    builder.RemoveAt(InventoryType::kInstall, request.first_position,
                     request.first_id, 1);
    builder.RemoveAt(InventoryType::kInstall, request.second_position,
                     request.second_id, 1);
  }
  if (fee->tickets > 0) {
    builder.Remove(nc::kPremiumFusionTicketItemId, fee->tickets);
  }
  builder.Add(rolled, 1, 0);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse("tickets missing or no free Install slot");
    return;
  }
  util::LogDebug("[Item] {} nebulite fusion {} + {} -> {}",
                 user_.character_id(), request.first_id, request.second_id,
                 rolled);
  user_.inventory().ApplyInventoryChange(*change, false);
  if (fee->money > 0 && !user_.inventory().IncMoney(-fee->money, false)) {
    util::LogError("[Item] {} fusion fee {} not charged", user_.character_id(),
                   fee->money);
  }
  user_.socket().SendPacket(net::packets::user::UserNebuliteFusionResult(
      user_.character_id(), true, rolled));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::user::UserShowFusionEffect(user_.character_id()));
  }
}

int32_t UserItemUpgrade::RollNebuliteBox() {
  if (user_.field() == nullptr || user_.field()->rng() == nullptr) {
    return 0;
  }
  return game::item::RollNebuliteBox(*user_.field()->rng());
}

}  // namespace lonems::user
