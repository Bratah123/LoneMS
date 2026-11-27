#include "user/inventory/user_item_upgrade.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/timed_record.h"
#include "game/constants/instance/kritias_invasion_constants.h"
#include "game/constants/item/enchant_constants.h"
#include "game/constants/item/soul_weapon_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/equipment_enchant.h"
#include "game/item/ex_grade_option.h"
#include "game/item/inverse_codex.h"
#include "game/item/item.h"
#include "game/item/item_growth.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/soul_weapon.h"
#include "game/item/zero_weapon.h"
#include "game/job/job.h"
#include "net/client_socket.h"
#include "net/packets/ego_equip/ego_equip_packet.h"
#include "net/packets/equipment_enchant/equipment_enchant_packet.h"
#include "net/packets/gold_hammer/gold_hammer_packet.h"
#include "net/packets/user/item_upgrade_packet.h"
#include "net/packets/user/soul_weapon_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/cube_packet.h"
#include "net/packets/wvs_context/inventory_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/look/user_look.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"

namespace lonems::user {

namespace {

using game::character::CharacterStat;

using net::packets::wvs_context::ExclRequestAnswer;

}  // namespace

void UserItemUpgrade::GainEquipExp(const int64_t exp, util::Rng& rng) {
  using game::inventory::InventoryOperationType;
  using game::inventory::InventoryType;
  if (exp <= 0) {
    return;
  }
  game::inventory::Inventory& equips =
      user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  std::array<int16_t, game::stat::kMaxStatBodyPart> positions{};
  size_t count = 0;
  equips.ForEachItem([&](const game::inventory::InventoryItem& slot) {
    const auto* equip = std::get_if<game::item::ItemSlotEquip>(&slot.item);
    if (slot.position < 0 && slot.position >= -game::stat::kMaxStatBodyPart &&
        equip != nullptr && game::item::IsGrowthItem(*equip) &&
        count < positions.size()) {
      positions.at(count++) = slot.position;
    }
  });
  game::inventory::InventoryChange change;
  bool leveled = false;
  for (const int16_t position : std::span(positions).first(count)) {
    const game::inventory::InventoryItem* found = equips.Find(position);
    if (found == nullptr) {
      continue;
    }
    game::inventory::InventoryItem updated = *found;
    auto& equip = std::get<game::item::ItemSlotEquip>(updated.item);
    // An item made before growth was built has level 0, which no level holds
    const bool repaired = equip.item.level == 0;
    if (repaired) {
      game::item::InitGrowth(equip, rng);
    }
    const wz::GrowthLevelInfo* level = game::item::GetLevelInfo(equip);
    const int64_t gain = level != nullptr ? game::item::GetItemExpGain(
                                                level->exp_rate, exp,
                                                static_cast<int32_t>(count))
                                          : 0;
    const game::item::ItemGrowthResult result =
        game::item::AddItemExp(equip, gain, rng);
    if (result == game::item::ItemGrowthResult::kNone && !repaired) {
      continue;
    }
    const bool refresh =
        repaired || result == game::item::ItemGrowthResult::kLevelUp;
    leveled = leveled || result == game::item::ItemGrowthResult::kLevelUp;
    const game::inventory::InventoryOperation operation{
        .type = refresh ? InventoryOperationType::kAdd
                        : InventoryOperationType::kItemExp,
        .tab = InventoryType::kEquip,
        .position = position,
        .value = refresh ? 1 : equip.item.exp,
        .item_id = equip.base.item_id,
        .date_expire = equip.base.date_expire};
    equips.Put(std::move(updated));
    if (!change.Push(operation)) {
      break;
    }
  }
  if (change.empty()) {
    return;
  }
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::InventoryOperation(
      change, user_.character_data(), false));
  if (!leveled) {
    return;
  }
  ShowItemLevelUpEffect();
  // LP 42 ends in ValidateStat 0x16A2CF0, which reads the new item stats
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  if (const uint64_t clamped = user_.stat().ClampHpMpToMax(); clamped != 0) {
    user_.stat().SendStatChanged(clamped);
  }
}

void UserItemUpgrade::ShowItemLevelUpEffect() {
  user_.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kItemLevelUp));
  if (user_.field() != nullptr) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemote(
            user_.character_id(),
            net::packets::user::UserEffectType::kItemLevelUp),
        &user_);
  }
}

namespace {

using game::inventory::InventoryType;

namespace ec = game::constants;

using game::constants::ItemUpgradeResult;

using game::inventory::InventoryOperationType;

using game::item::UpgradeItemUseRequest;

using game::item::UpgradeTarget;

namespace enchant_packet = net::packets::equipment_enchant;

namespace hammer_packet = net::packets::gold_hammer;

constexpr UserActivities kUpgradeBlockers{UserActivity::kShop,
                                          UserActivity::kTrunk};
constexpr int32_t kPamsSongItemId = 5640000;

const game::inventory::InventoryItem* FindPamsSong(
    const game::character::CharacterData& data, const int64_t now) {
  const auto& inventory = data.inventory(InventoryType::kCash);
  return inventory.FindIf([&](const game::inventory::InventoryItem& slot) {
    const auto* song = std::get_if<game::item::ItemSlotBundle>(&slot.item);
    return slot.position > 0 &&
           std::cmp_less_equal(slot.position, inventory.slot_count()) &&
           song != nullptr && song->number > 0 &&
           song->base.item_id == kPamsSongItemId &&
           !song->base.IsExpired(now) &&
           (song->attribute & game::item::kProtectedAttribute) == 0 &&
           inventory.held(slot.position) == 0;
  });
}

}  // namespace

std::optional<std::string_view> UserItemUpgrade::CheckUpgradeRequest(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_upgrade_request_ < ec::kUpgradeRequestInterval) {
    return "too fast";
  }
  last_upgrade_request_ = now;
  return CheckUpgradeState();
}

std::optional<std::string_view> UserItemUpgrade::CheckUpgradeState() const {
  if (user_.character_data().ex().return_effect_used_item_id != 0) {
    return "finish the Return Scroll choice first";
  }
  if (user_.character_data().character_stat().hp <= 0) {
    return "dead";
  }
  if (user_.Busy(kUpgradeBlockers)) {
    return "a shop or trunk is open";
  }
  if (user_.field() == nullptr || user_.field()->rng() == nullptr) {
    return "not in a field";
  }
  if (game::item::IsHubsvrCoreField(user_.field()->field_id())) {
    return "hub field";
  }
  return std::nullopt;
}

std::expected<UpgradeTarget, std::string_view>
UserItemUpgrade::FindUpgradeTarget(const int32_t position) const {
  if (position == 0 || position < std::numeric_limits<int16_t>::min() ||
      position > std::numeric_limits<int16_t>::max()) {
    return std::unexpected("bad equip position");
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kEquip)
          .Find(static_cast<int16_t>(position));
  const auto* equip = slot != nullptr
                          ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
  if (equip == nullptr) {
    return std::unexpected("no equip at the position");
  }
  const wz::ItemTemplate* equip_item =
      wz::ItemInfo::Get().GetItem(equip->base.item_id);
  if (equip_item == nullptr) {
    return std::unexpected("equip has no template");
  }
  return UpgradeTarget{
      .equip = *equip,
      .equip_item = *equip_item,
      .indestructible =
          game::item::IsZeroWeaponPosition(position) &&
          game::item::FindZeroWeaponPair(user_.character_data()).has_value()};
}

game::item::UpgradeRates UserItemUpgrade::GetUpgradeRates() const {
  return {.item_upgrade_bonus_r =
              user_.stat().passive_skill_data().item_upgrade_bonus_r,
          .item_cursed_protect_r =
              user_.stat().passive_skill_data().item_cursed_protect_r,
          .item_tuc_protect_r =
              user_.stat().passive_skill_data().item_tuc_protect_r};
}

int32_t UserItemUpgrade::GetHyperUpgradeFailStreak(
    const int64_t item_sn) const {
  return enchant_session_.fail_streak_sn == item_sn
             ? enchant_session_.fail_streak
             : 0;
}

void UserItemUpgrade::ApplyEquipUpgrade(
    const game::inventory::InventoryChange& scroll_use,
    const int16_t equip_position, const game::item::ItemSlotEquip* updated,
    const bool excl, const bool keep_return_effect) {
  if (pams_song_target_ && pams_song_target_->position == equip_position) {
    pams_song_target_.reset();
  }
  game::inventory::InventoryChange change = scroll_use;
  game::inventory::Inventory& equips =
      user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  const game::inventory::InventoryItem* found = equips.Find(equip_position);
  if (found == nullptr) {
    user_.inventory().ApplyInventoryChange(change, excl);
    return;
  }
  if (!keep_return_effect &&
      user_.character_data().ex().return_effect_used_item_id != 0 &&
      found->sn == user_.character_data().ReturnEffectEquipSn()) {
    ClearReturnEffect();
  }
  std::optional<game::inventory::InventoryItem> zero_pair_item;
  if (game::item::IsZeroWeaponPosition(equip_position) &&
      game::item::FindZeroWeaponPair(user_.character_data())) {
    if (updated == nullptr) {
      util::LogWarn("[Item] {} Zero weapon at {} kept instead of destroyed",
                    user_.character_id(), equip_position);
      user_.inventory().ApplyInventoryChange(change, excl);
      return;
    }
    zero_pair_item =
        *equips.Find(game::item::GetZeroWeaponPairPosition(equip_position));
  }
  if (user_.character_data().ex().memorial_cube_equip_position ==
          equip_position &&
      user_.character_data().GetItem(
          InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition) !=
          nullptr) {
    ClearMemorialCube(true);
  }
  const int32_t item_id = game::item::Base(found->item).item_id;
  bool look_changed = false;
  game::inventory::InventoryOperation operation{
      .type = InventoryOperationType::kRemove,
      .tab = InventoryType::kEquip,
      .position = equip_position,
      .value = 0,
      .item_id = item_id};
  if (updated != nullptr) {
    game::inventory::InventoryItem item = *found;
    item.item = *updated;
    equips.Put(std::move(item));
    operation.type = InventoryOperationType::kAdd;
    operation.value = 1;
    operation.date_expire = updated->base.date_expire;
    operation.client_only = true;
  } else {
    look_changed = game::inventory::IsVisibleEquipPosition(equip_position);
  }
  if (!change.Push(operation)) {
    util::LogError("[Item] {} equip {} change did not fit",
                   user_.character_id(), item_id);
  }
  const auto* pair_equip =
      zero_pair_item
          ? std::get_if<game::item::ItemSlotEquip>(&zero_pair_item->item)
          : nullptr;
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* source_item =
      pair_equip != nullptr ? items.GetItem(updated->base.item_id) : nullptr;
  const wz::ItemTemplate* pair_item =
      pair_equip != nullptr ? items.GetItem(pair_equip->base.item_id) : nullptr;
  if (zero_pair_item && source_item != nullptr && pair_item != nullptr) {
    const game::item::ItemSlotEquip mirrored = game::item::MirrorZeroWeapon(
        *updated, *source_item, *pair_equip, *pair_item);
    zero_pair_item->item = mirrored;
    const int16_t pair_position = zero_pair_item->position;
    equips.Put(*std::move(zero_pair_item));
    if (!change.Push({.type = InventoryOperationType::kAdd,
                      .tab = InventoryType::kEquip,
                      .position = pair_position,
                      .value = 1,
                      .item_id = mirrored.base.item_id,
                      .date_expire = mirrored.base.date_expire,
                      .client_only = true})) {
      util::LogError("[Item] {} Zero weapon {} mirror did not fit",
                     user_.character_id(), mirrored.base.item_id);
    }
  }
  user_.MarkDirty();
  user_.inventory().ApplyInventoryChange(change, excl);
  if (look_changed && user_.field() != nullptr) {
    user_.look().BroadcastAvatarModified();
  }
}

std::expected<int32_t, std::string_view> UserItemUpgrade::UpgradeInverseCodex(
    const int32_t level, const int32_t cost) {
  const auto refuse = [&](const std::string_view why)
      -> std::expected<int32_t, std::string_view> {
    util::LogInfo(
        "[Kritias] {} Inverse Codex level {} for {} stones refused: {}",
        user_.character_id(), level, cost, why);
    return std::unexpected(why);
  };
  if (const auto refused =
          CheckUpgradeRequest(std::chrono::steady_clock::now())) {
    util::LogInfo("[Kritias] {} Inverse Codex upgrade check: {}",
                  user_.character_id(), *refused);
    return refuse("I cannot work on the book right now. Try again shortly.");
  }
  const auto target = FindUpgradeTarget(game::item::kInverseCodexPosition);
  if (!target ||
      target->equip.base.item_id != game::constants::kInverseCodexItem) {
    return refuse("Wear the Inverse Codex in your pocket slot first.");
  }
  const int64_t now = util::NowUnixMillis();
  if (target->equip.base.IsExpired(now) ||
      user_.character_data()
              .inventory(InventoryType::kEquip)
              .held(game::item::kInverseCodexPosition) != 0) {
    return refuse("Your Inverse Codex cannot be upgraded right now.");
  }
  util::Rng& rng = *user_.field()->rng();
  game::item::ItemSlotEquip updated = target->equip;
  // An item made before growth was built has level 0, which no level holds
  if (updated.item.level == 0) {
    game::item::InitGrowth(updated, rng);
  }
  const auto quote = game::item::QuoteInverseCodex(updated.item.level);
  if (!quote || quote->level != level) {
    return refuse("Your Inverse Codex has changed. Talk to me again.");
  }
  if (quote->cost == 0) {
    return refuse("Your Inverse Codex is already at its highest level.");
  }
  if (quote->cost != cost) {
    return refuse("The upgrade price has changed. Talk to me again.");
  }
  const auto stones = game::inventory::RemoveItemAcrossStacks(
      user_.character_data(), game::constants::kAntiMagicStoneItem, cost, now);
  if (!stones) {
    return refuse("You do not have enough Anti-magic Stones.");
  }
  if (!game::item::LevelUpGrowthItem(updated, rng)) {
    return refuse("Your Inverse Codex cannot grow any further.");
  }
  ApplyEquipUpgrade(*stones, game::item::kInverseCodexPosition, &updated,
                    false);
  ShowItemLevelUpEffect();
  util::LogInfo("[Kritias] {} Inverse Codex level {} to {} for {} stones",
                user_.character_id(), level, updated.item.level, cost);
  return updated.item.level;
}

void UserItemUpgrade::ShowItemUpgradeEffect(
    const UpgradeItemUseRequest& request, const int32_t equip_id,
    const ItemUpgradeResult result, const bool offer_pams_song) {
  const net::OutPacket packet = net::packets::user::UserShowItemUpgradeEffect(
      user_.character_id(), {.result = result,
                             .enchant_dlg = request.enchant_dlg,
                             .scroll_id = request.scroll_id,
                             .equip_id = equip_id,
                             .offer_pams_song = offer_pams_song});
  if (result == ItemUpgradeResult::kRefused || user_.field() == nullptr) {
    user_.socket().SendPacket(packet);
    return;
  }
  user_.field()->user_pool().Broadcast(packet);
  if (offer_pams_song && !request.enchant_dlg) {
    user_.socket().SendPacket(net::packets::user::PamsSongDialog());
  }
}

bool UserItemUpgrade::PreparePamsSong(const int16_t equip_position) {
  const auto& data = user_.character_data();
  const auto& equips = data.inventory(InventoryType::kEquip);
  const auto* slot = equips.Find(equip_position);
  const auto* equip = slot == nullptr
                          ? nullptr
                          : std::get_if<game::item::ItemSlotEquip>(&slot->item);
  if (equip == nullptr || equips.held(equip_position) != 0 ||
      FindPamsSong(data, util::NowUnixMillis()) == nullptr) {
    return false;
  }
  pams_song_target_ = PamsSongTarget{.serial = slot->sn,
                                     .position = equip_position,
                                     .remaining = equip->item.ruc};
  return true;
}

void UserItemUpgrade::OnPamsSongDialogResult(const bool accept) {
  const auto pending = std::exchange(pams_song_target_, std::nullopt);
  if (!pending || !accept || user_.dead() || user_.field() == nullptr ||
      user_.Busy(kUpgradeBlockers)) {
    return;
  }
  const auto& data = user_.character_data();
  const auto& equips = data.inventory(InventoryType::kEquip);
  const auto* slot = equips.Find(pending->position);
  const auto target = FindUpgradeTarget(pending->position);
  const int64_t now = util::NowUnixMillis();
  if (slot == nullptr || slot->sn != pending->serial || !target ||
      target->equip.IsProtectedItem() || target->equip.IsVestige() ||
      equips.held(pending->position) != 0 ||
      target->equip.base.IsExpired(now) ||
      target->equip.item.ruc != pending->remaining) {
    return;
  }
  auto restored = target->equip;
  if (!game::item::RecoverUpgradeSlot(restored, target->equip_item)) {
    return;
  }
  const auto* song = FindPamsSong(data, now);
  if (song == nullptr) {
    return;
  }
  const auto used = game::inventory::PlanUse(
      data, InventoryType::kCash, song->position, kPamsSongItemId, 1, now);
  if (!used) {
    return;
  }
  ApplyEquipUpgrade(*used, pending->position, &restored, false);
  user_.field()->user_pool().Broadcast(
      net::packets::user::UserShowPamsSongEffect(user_.character_id()));
}

void UserItemUpgrade::RefuseUpgradeItemUse(const UpgradeItemUseRequest& request,
                                           const std::string_view why) {
  util::LogDebug("[Item] {} upgrade item {} on {} refused: {}",
                 user_.character_id(), request.scroll_id,
                 request.equip_position, why);
  const auto target = FindUpgradeTarget(request.equip_position);
  user_.inventory().ApplyInventoryChange({}, true);
  ShowItemUpgradeEffect(request, target ? target->equip.base.item_id : 0,
                        ItemUpgradeResult::kRefused);
}

void UserItemUpgrade::UseUpgradeScroll(
    const UpgradeItemUseRequest& request, const InventoryType tab,
    const std::chrono::steady_clock::time_point now) {
  if (const auto result = TryUseUpgradeScroll(request, tab, now, std::nullopt);
      !result) {
    RefuseUpgradeItemUse(request, result.error());
  }
}

std::string_view UserItemUpgrade::UseVegaScroll(
    const UpgradeItemUseRequest& request, const int32_t spell_id) {
  const auto result =
      TryUseUpgradeScroll(request, InventoryType::kConsume,
                          std::chrono::steady_clock::now(), spell_id);
  if (!result) {
    return result.error();
  }
  if (*result == ItemUpgradeResult::kDestroyed) {
    return "The scroll destroyed your equipment.";
  }
  return *result == ItemUpgradeResult::kSuccess ? "The scroll succeeded."
                                                : "The scroll failed.";
}

std::expected<ItemUpgradeResult, std::string_view>
UserItemUpgrade::TryUseUpgradeScroll(
    const UpgradeItemUseRequest& request, const InventoryType tab,
    const std::chrono::steady_clock::time_point now,
    const std::optional<int32_t> vega_spell) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    return std::unexpected(*refused);
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data().inventory(tab).Find(request.scroll_position);
  const auto* scroll_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (scroll_slot == nullptr ||
      scroll_slot->base.item_id != request.scroll_id) {
    return std::unexpected("scroll not at the position");
  }
  const wz::ItemTemplate* scroll =
      wz::ItemInfo::Get().GetItem(request.scroll_id);
  if (scroll == nullptr ||
      (tab != InventoryType::kCash && scroll->cash() != 0)) {
    return std::unexpected("scroll has no template or is cash");
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), request.equip_position,
          game::item::kZeroLapisPosition)) {
    return std::unexpected(*refused);
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    return std::unexpected(target.error());
  }
  if (target->equip.HasAttribute(game::item::kReturnEffectAttribute) &&
      user_.character_data()
              .inventory(InventoryType::kEquip)
              .held(request.equip_position) != 0) {
    return std::unexpected("equipment is reserved");
  }
  const bool scroll_protected =
      (scroll_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckModifyEquipItem(
          *scroll, scroll_protected, *target)) {
    return std::unexpected(*refused);
  }
  const int64_t use_time = util::NowUnixMillis();
  const auto used = game::inventory::PlanUse(user_.character_data(), tab,
                                             request.scroll_position,
                                             request.scroll_id, 1, use_time);
  if (!used) {
    return std::unexpected("scroll cannot be used");
  }
  game::item::UpgradeRates rates = GetUpgradeRates();
  game::inventory::InventoryChange spell_use;
  if (vega_spell) {
    rates.vega_success = game::item::GetVegaScrollSuccess(*scroll, *vega_spell);
    if (!rates.vega_success) {
      return std::unexpected("That scroll cannot be used here.");
    }
    if (*vega_spell != 0) {
      const auto& cash = user_.character_data().inventory(InventoryType::kCash);
      const auto* spell = cash.FindIf([&](const auto& candidate) {
        const auto* bundle =
            std::get_if<game::item::ItemSlotBundle>(&candidate.item);
        return bundle != nullptr && bundle->base.item_id == *vega_spell &&
               !bundle->base.IsExpired(use_time) &&
               cash.held(candidate.position) == 0 &&
               (bundle->attribute & game::item::kProtectedAttribute) == 0;
      });
      if (spell == nullptr) {
        return std::unexpected(
            "You need a matching Vega's Spell in your Cash inventory.");
      }
      const auto planned =
          game::inventory::PlanUse(user_.character_data(), InventoryType::kCash,
                                   spell->position, *vega_spell, 1, use_time);
      if (!planned) {
        return std::unexpected("The spell cannot be used.");
      }
      spell_use = *planned;
    }
  }
  const int32_t equip_id = target->equip.base.item_id;
  const game::item::UpgradeOutcome outcome = game::item::UseUpgradeItem(
      *scroll, *target, rates, *user_.field()->rng());
  if (outcome.consume_scroll) {
    for (const auto& operation : used->operations()) {
      if (!spell_use.Push(operation)) {
        return std::unexpected("The inventory change is too large.");
      }
    }
  }
  util::LogDebug("[Item] {} scroll {} on {}: result {}", user_.character_id(),
                 request.scroll_id, equip_id,
                 static_cast<int>(std::to_underlying(outcome.result)));
  const bool spent_slot = outcome.equip.item.ruc < target->equip.item.ruc;
  const bool offer_return =
      spent_slot && outcome.result != ItemUpgradeResult::kDestroyed &&
      target->equip.HasAttribute(game::item::kReturnEffectAttribute);
  if (offer_return && !PrepareReturnEffect(target->equip, request.scroll_id)) {
    return std::unexpected("cannot save the Return Scroll choice");
  }
  const bool lost_slot =
      !offer_return && spent_slot && outcome.result == ItemUpgradeResult::kFail;
  ApplyEquipUpgrade(spell_use, request.equip_position,
                    outcome.result == ItemUpgradeResult::kDestroyed
                        ? nullptr
                        : &outcome.equip,
                    !vega_spell.has_value(), offer_return);
  ShowItemUpgradeEffect(request, equip_id, outcome.result,
                        lost_slot && PreparePamsSong(request.equip_position));
  if (offer_return) {
    static_cast<void>(ShowReturnEffect());
  }
  return outcome.result;
}

bool UserItemUpgrade::PrepareReturnEffect(
    const game::item::ItemSlotEquip& equip, const int32_t scroll_id) {
  auto& data = user_.mutable_character_data();
  const auto snapshot_sn = user_.inventory().TakeSerialNumber();
  if (!snapshot_sn || !user_.quests().SetTimedRecord(
                          game::character::kReturnEffectEquipKey,
                          game::character::TimedRecordPeriod::kLifetime,
                          equip.sn, std::chrono::system_clock::now())) {
    return false;
  }
  auto copy = equip;
  copy.sn = *snapshot_sn;
  copy.item.attribute = static_cast<int16_t>(
      copy.item.attribute & ~(game::item::kReturnEffectAttribute |
                              game::item::kUpgradeAssistAttributes));
  data.mutable_inventory(InventoryType::kHeld)
      .Put({.position = game::inventory::kReturnEffectItemPosition,
            .sn = *snapshot_sn,
            .item = std::move(copy)});
  data.mutable_ex().return_effect_used_item_id = scroll_id;
  user_.MarkDirty();
  return true;
}

void UserItemUpgrade::ClearReturnEffect() {
  auto& data = user_.mutable_character_data();
  if (return_effect_position_) {
    data.mutable_inventory(InventoryType::kEquip)
        .Release(*return_effect_position_);
    return_effect_position_.reset();
  }
  data.mutable_inventory(InventoryType::kHeld)
      .Remove(game::inventory::kReturnEffectItemPosition);
  data.mutable_ex().return_effect_used_item_id = 0;
  user_.quests().ClearTimedRecords(game::character::kReturnEffectEquipKey);
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::ReturnEffectModified(data));
}

bool UserItemUpgrade::ShowReturnEffect() {
  auto& data = user_.mutable_character_data();
  if (data.ex().return_effect_used_item_id == 0) {
    return false;
  }
  auto& equips = data.mutable_inventory(InventoryType::kEquip);
  const int64_t sn = data.ReturnEffectEquipSn();
  const auto* slot =
      equips.FindIf([sn](const auto& candidate) { return candidate.sn == sn; });
  if (slot == nullptr ||
      data.GetItem(InventoryType::kHeld,
                   game::inventory::kReturnEffectItemPosition) == nullptr ||
      (equips.held(slot->position) != 0 &&
       return_effect_position_ != slot->position)) {
    ClearReturnEffect();
    return false;
  }
  return_effect_position_ = slot->position;
  equips.Hold(slot->position, 1);
  user_.socket().SendPacket(
      net::packets::wvs_context::ReturnEffectModified(data));
  user_.socket().SendPacket(
      net::packets::wvs_context::ReturnEffectConfirm(data));
  return true;
}

void UserItemUpgrade::OnReturnEffectResponse(const bool restore) {
  if (!return_effect_position_) {
    return;
  }
  const auto position = *return_effect_position_;
  const auto& data = user_.character_data();
  const auto* held = data.GetItem(InventoryType::kHeld,
                                  game::inventory::kReturnEffectItemPosition);
  const auto* copy =
      held != nullptr ? std::get_if<game::item::ItemSlotEquip>(held) : nullptr;
  const auto target = FindUpgradeTarget(position);
  if (!restore || copy == nullptr || !target ||
      copy->base.item_id != target->equip.base.item_id ||
      target->equip.sn != data.ReturnEffectEquipSn()) {
    ClearReturnEffect();
    return;
  }
  const auto scroll_stats = [](auto& item) {
    return std::tie(item.str, item.dex, item.int_, item.luk, item.max_hp,
                    item.max_mp, item.pad, item.mad, item.pdd, item.mdd,
                    item.acc, item.eva, item.craft, item.speed, item.jump,
                    item.ruc, item.cuc);
  };
  auto restored = target->equip;
  scroll_stats(restored.item) = scroll_stats(copy->item);
  ClearReturnEffect();
  ApplyEquipUpgrade({}, position, &restored, false);
}

void UserItemUpgrade::OnUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  UseUpgradeScroll(request, InventoryType::kConsume, now);
}

void UserItemUpgrade::OnCashInnocentItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (!game::item::IsInnocentUpgradeItem(request.scroll_id)) {
    RefuseUpgradeItemUse(request, "not an Innocence item");
    return;
  }
  UseUpgradeScroll(request, InventoryType::kCash, now);
}

void UserItemUpgrade::OnUpgradeAssistItemUseRequest(
    const UpgradeItemUseRequest& request, const bool cash,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} assist {} on {} refused: {}",
                   user_.character_id(), request.scroll_id,
                   request.equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  const InventoryType tab =
      cash ? InventoryType::kCash : InventoryType::kConsume;
  if (game::item::GetInventoryType(request.scroll_id) != tab) {
    refuse("assist item from the wrong tab");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), request.equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  if (const auto refused =
          game::item::CheckUpgradeAssist(request.scroll_id, *target)) {
    refuse(*refused);
    return;
  }
  if (user_.character_data()
          .inventory(InventoryType::kEquip)
          .held(request.equip_position) != 0) {
    refuse("equipment is reserved");
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), tab, request.scroll_position, request.scroll_id,
      1, util::NowUnixMillis());
  if (!used) {
    refuse("assist item not at the position");
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  updated.item.attribute = static_cast<int16_t>(
      updated.item.attribute |
      game::item::GetUpgradeAssistAttribute(request.scroll_id));
  ApplyEquipUpgrade(*used, request.equip_position, &updated, true);
}

void UserItemUpgrade::OnHyperUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* scroll_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* scroll =
      wz::ItemInfo::Get().GetItem(request.scroll_id);
  if (scroll_slot == nullptr ||
      scroll_slot->base.item_id != request.scroll_id || scroll == nullptr) {
    RefuseUpgradeItemUse(request, "star scroll not at the position");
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
  if (const auto refused = game::item::CheckHyperModifyEquipItem(
          *scroll, scroll_protected, *target)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, request.scroll_position,
      request.scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    RefuseUpgradeItemUse(request, "star scroll cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const game::item::UpgradeOutcome outcome =
      game::item::UseHyperUpgradeItem(*scroll, *target, *user_.field()->rng());
  util::LogDebug("[Item] {} star scroll {} on {}: result {}",
                 user_.character_id(), request.scroll_id, equip_id,
                 static_cast<int>(std::to_underlying(outcome.result)));
  ApplyEquipUpgrade(*used, request.equip_position,
                    outcome.result == ItemUpgradeResult::kDestroyed
                        ? nullptr
                        : &outcome.equip,
                    true);
  ShowItemUpgradeEffect(request, equip_id, outcome.result);
}

void UserItemUpgrade::OnExItemUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* flame_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  const wz::ItemTemplate* flame =
      wz::ItemInfo::Get().GetItem(request.scroll_id);
  if (flame_slot == nullptr || flame_slot->base.item_id != request.scroll_id ||
      flame == nullptr) {
    RefuseUpgradeItemUse(request, "flame not at the position");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), request.equip_position,
          game::item::kZeroLazuliPosition)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    RefuseUpgradeItemUse(request, target.error());
    return;
  }
  const bool flame_protected =
      (flame_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckUpgradeToExItemEquipItem(
          *flame, flame_protected, *target,
          user_.character_data().character_stat().job)) {
    RefuseUpgradeItemUse(request, *refused);
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const int64_t old_lines = target->equip.item.ex_grade_option;
  if (!game::item::DecodeExGradeOption(old_lines)) {
    util::LogWarn("[Item] {} equip {} flame lines {} do not decode, replaced",
                  user_.character_id(), equip_id, old_lines);
  }
  const auto outcome =
      game::item::UseExItemUpgradeItem(*flame, *target, *user_.field()->rng());
  if (!outcome) {
    RefuseUpgradeItemUse(request, outcome.error());
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, request.scroll_position,
      request.scroll_id, 1, util::NowUnixMillis());
  if (!used) {
    RefuseUpgradeItemUse(request, "flame cannot be used");
    return;
  }
  util::LogDebug("[Item] {} flame {} on {}: lines {}", user_.character_id(),
                 request.scroll_id, equip_id,
                 outcome->equip.item.ex_grade_option);
  ApplyEquipUpgrade(*used, request.equip_position, &outcome->equip, true);
  ShowItemUpgradeEffect(request, equip_id, outcome->result);
}

void UserItemUpgrade::OnGoldHammerRequest(
    const int16_t hammer_position, const int32_t hammer_id,
    const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::HammerRefusal;
  const auto refuse = [&](const std::string_view why,
                          const HammerRefusal reason) {
    util::LogDebug("[Item] {} hammer {} on {} refused: {}",
                   user_.character_id(), hammer_id, equip_position, why);
    user_.socket().SendPacket(hammer_packet::GoldHammerError(reason));
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const wz::ItemTemplate* hammer = wz::ItemInfo::Get().GetItem(hammer_id);
  if (!game::item::IsHammerUpgradeItem(hammer_id) || hammer == nullptr) {
    refuse("not a hammer", HammerRefusal::kNotUpgradable);
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    refuse(target.error(), HammerRefusal::kNotUpgradable);
    return;
  }
  const bool zero_window =
      game::item::IsZeroWeaponItem(target->equip.base.item_id);
  if (const auto refused =
          game::item::CheckHammerUpgrade(*target, zero_window)) {
    refuse("hammer check", *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, hammer_position,
      hammer_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("hammer not at the position", HammerRefusal::kNotUpgradable);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  const bool success =
      game::item::UseHammer(hammer, updated, *user_.field()->rng());
  ApplyEquipUpgrade(*used, equip_position, &updated, false);
  if (zero_window) {
    enchant_session_.gold_hammer_roll.reset();
  } else {
    enchant_session_.gold_hammer_roll =
        EquipmentEnchantSession::PendingRoll{.success = success};
  }
  user_.socket().SendPacket(hammer_packet::GoldHammerRolled(success));
}

void UserItemUpgrade::OnGoldHammerComplete() {
  if (!enchant_session_.gold_hammer_roll) {
    util::LogDebug("[Item] {} CP 848 with no hammer roll",
                   user_.character_id());
    return;
  }
  user_.socket().SendPacket(hammer_packet::GoldHammerDone(
      enchant_session_.gold_hammer_roll->success));
  enchant_session_.gold_hammer_roll.reset();
}

void UserItemUpgrade::OnViciousHammerUseRequest(
    const int16_t hammer_position, const int32_t hammer_id,
    const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::HammerRefusal;
  const auto refuse = [&](const std::string_view why,
                          const HammerRefusal reason) {
    util::LogDebug("[Item] {} Vicious' Hammer {} on {} refused: {}",
                   user_.character_id(), hammer_id, equip_position, why);
    user_.socket().SendPacket(hammer_packet::ViciousHammerError(reason));
  };
  const game::item::ItemSlot* worn =
      user_.character_data().GetItem(InventoryType::kEquip, equip_position);
  const bool zero_window =
      equip_position == game::item::kZeroLapisPosition && worn != nullptr &&
      game::item::IsZeroWeaponItem(game::item::Base(*worn).item_id);
  const auto fail = [&](const std::string_view why,
                        const HammerRefusal reason) {
    refuse(why, reason);
    if (zero_window) {
      // CUIEgoEquip has no LP 1233 handler, so the -10 path unlocks by LP 42
      user_.inventory().ApplyInventoryChange({}, true);
      user_.socket().SendPacket(
          net::packets::ego_equip::EgoEquipItemUpgradeEffect(false, false));
    }
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    fail(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const wz::ItemTemplate* hammer = wz::ItemInfo::Get().GetItem(hammer_id);
  if (!game::item::IsViciousHammerItem(hammer_id) || hammer == nullptr) {
    fail("not a Vicious' Hammer", HammerRefusal::kNotUpgradable);
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), equip_position,
          game::item::kZeroLapisPosition)) {
    fail(*refused, HammerRefusal::kNotUpgradable);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    fail(target.error(), HammerRefusal::kNotUpgradable);
    return;
  }
  if (const auto refused =
          game::item::CheckHammerUpgrade(*target, zero_window)) {
    fail("hammer check",
         zero_window ? HammerRefusal::kNotUpgradable : *refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kCash, hammer_position, hammer_id,
      1, util::NowUnixMillis());
  if (!used) {
    fail("hammer not at the position", HammerRefusal::kNotUpgradable);
    return;
  }
  game::item::ItemSlotEquip updated = target->equip;
  const bool success =
      game::item::UseHammer(hammer, updated, *user_.field()->rng());
  ApplyEquipUpgrade(*used, equip_position, &updated, zero_window);
  if (zero_window) {
    enchant_session_.vicious_hammer_roll.reset();
    user_.socket().SendPacket(
        net::packets::ego_equip::EgoEquipItemUpgradeEffect(success, false));
    return;
  }
  enchant_session_.vicious_hammer_roll =
      EquipmentEnchantSession::PendingRoll{.success = success};
  user_.socket().SendPacket(hammer_packet::ViciousHammerRolled(success));
}

void UserItemUpgrade::OnViciousHammerComplete() {
  if (!enchant_session_.vicious_hammer_roll) {
    util::LogDebug("[Item] {} CP 849 with no hammer roll",
                   user_.character_id());
    return;
  }
  user_.socket().SendPacket(hammer_packet::ViciousHammerDone(
      enchant_session_.vicious_hammer_roll->success));
  enchant_session_.vicious_hammer_roll.reset();
}

void UserItemUpgrade::OnItemSkillSocketUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} soul enchanter {} on {} refused: {}",
                   user_.character_id(), request.scroll_id,
                   request.equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* use_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (use_slot == nullptr ||
      !game::item::IsItemSkillSocketUpgradeItem(use_slot->base.item_id)) {
    refuse("no soul enchanter at the position");
    return;
  }
  const int32_t enchanter_id = use_slot->base.item_id;
  const wz::ItemTemplate* enchanter = wz::ItemInfo::Get().GetItem(enchanter_id);
  if (enchanter == nullptr) {
    refuse("enchanter has no template");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), request.equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool enchanter_protected =
      (use_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckItemSkillSocketModifyEquipItem(
          *enchanter, enchanter_protected, *target)) {
    refuse(*refused);
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, request.scroll_position,
      enchanter_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("enchanter cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const bool success =
      game::item::RollItemSkillUpgrade(*enchanter, *user_.field()->rng());
  util::LogDebug("[Item] {} soul enchanter {} on {}: {}", user_.character_id(),
                 enchanter_id, equip_id, success ? "socketed" : "failed");
  if (success) {
    game::item::ItemSlotEquip updated = target->equip;
    game::item::SetSoulSocket(updated,
                              game::item::GetItemSkillSocketId(enchanter_id));
    ApplyEquipUpgrade(*used, request.equip_position, &updated, true);
  } else {
    user_.inventory().ApplyInventoryChange(*used, true);
  }
  const net::OutPacket packet =
      net::packets::user::UserShowItemSkillSocketUpgradeEffect(
          user_.character_id(), success);
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(packet);
  } else {
    user_.socket().SendPacket(packet);
  }
}

void UserItemUpgrade::OnItemSkillOptionUpgradeItemUseRequest(
    const UpgradeItemUseRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} soul {} on {} refused: {}", user_.character_id(),
                   request.scroll_id, request.equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckNebuliteRequest(now)) {
    refuse(*refused);
    return;
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(InventoryType::kConsume)
          .Find(request.scroll_position);
  const auto* use_slot =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (use_slot == nullptr ||
      !game::item::IsItemSkillOptionUpgradeItem(use_slot->base.item_id)) {
    refuse("no soul at the position");
    return;
  }
  const int32_t soul_id = use_slot->base.item_id;
  const wz::ItemTemplate* soul = wz::ItemInfo::Get().GetItem(soul_id);
  const wz::ItemSkillOption* option =
      wz::ItemOptionInfo::Get().GetItemSkillOption(
          game::item::GetItemSkillOptionId(soul_id));
  if (soul == nullptr || option == nullptr) {
    refuse("soul has no template or SkillOption entry");
    return;
  }
  if (const auto refused = game::item::CheckZeroWeaponUpgrade(
          user_.character_data(), request.equip_position,
          game::item::kZeroLapisPosition)) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target) {
    refuse(target.error());
    return;
  }
  const bool soul_protected =
      (use_slot->attribute & game::item::kProtectedAttribute) != 0;
  if (const auto refused = game::item::CheckItemSkillOptionModifyEquipItem(
          *soul, soul_protected, *target)) {
    refuse(*refused);
    return;
  }
  const uint16_t soul_option =
      game::item::RollSoulOption(*option, *user_.field()->rng());
  if (soul_option == 0) {
    refuse("soul has no tempOption");
    return;
  }
  const auto used = game::inventory::PlanUse(
      user_.character_data(), InventoryType::kConsume, request.scroll_position,
      soul_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("soul cannot be used");
    return;
  }
  const int32_t equip_id = target->equip.base.item_id;
  const bool success =
      game::item::RollItemSkillUpgrade(*soul, *user_.field()->rng());
  util::LogDebug("[Item] {} soul {} on {}: {} (option {})",
                 user_.character_id(), soul_id, equip_id,
                 success ? "applied" : "failed", soul_option);
  if (success) {
    game::item::ItemSlotEquip updated = target->equip;
    game::item::SetSoul(updated, option->option_id, soul_option);
    ApplyEquipUpgrade(*used, request.equip_position, &updated, true);
  } else {
    user_.inventory().ApplyInventoryChange(*used, true);
  }
  const net::OutPacket packet =
      net::packets::user::UserShowItemSkillOptionUpgradeEffect(
          user_.character_id(), success,
          game::constants::kSoulUpgradeDestroysWeapon);
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(packet);
  } else {
    user_.socket().SendPacket(packet);
  }
}

void UserItemUpgrade::OnWeaponTempItemOptionRequest(
    const bool on, const std::chrono::steady_clock::time_point now) {
  if (now - last_weapon_temp_item_option_request_ <
      game::constants::kWeaponTempItemOptionRequestInterval) {
    util::LogDebug("[Soul] {} CP 210 too fast", user_.character_id());
  } else {
    last_weapon_temp_item_option_request_ = now;
    SyncSoulWeapon();
    const bool full = user_.buffs().mutable_temporary_stats().IsSet(
        game::stat::CharacterTemporaryStat::kFullSoulMP);
    if (full != on) {
      util::LogDebug("[Soul] {} CP 210 asked {}, the gauge {} / {} keeps {}",
                     user_.character_id(), on,
                     user_.character_data().ex().soul_mp, GetSoulMpCon(), full);
    }
  }
  user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user_.character_data(), 0, ExclRequestAnswer()));
}

void UserItemUpgrade::RefuseEquipmentEnchant(const std::string_view request,
                                             const std::string_view why) {
  util::LogDebug("[Item] {} enchant {} refused: {}", user_.character_id(),
                 request, why);
  user_.socket().SendPacket(enchant_packet::UnknownFailResult(
      user_.character_data().character_stat().hp <= 0));
}

void UserItemUpgrade::OnScrollUpgradeDisplayRequest(
    const int32_t equip_position) {
  std::array<game::item::ScrollUnit, ec::kMaxSpellTraceUnits> units{};
  size_t count = 0;
  const auto target = FindUpgradeTarget(equip_position);
  if (target && !game::item::CheckScrollUpgradeEquip(*target)) {
    count = game::item::GetScrollUpgradeInfos(target->equip, target->equip_item,
                                              units);
  }
  user_.socket().SendPacket(enchant_packet::ScrollUpgradeDisplay(
      ec::kScrollUpgradeFever, std::span(units).first(count)));
}

void UserItemUpgrade::OnScrollUpgradeRefreshRequest() {
  user_.socket().SendPacket(
      enchant_packet::ScrollUpgradeFever(ec::kScrollUpgradeFever));
}

void UserItemUpgrade::OnScrollUpgradeRequest(
    const int16_t equip_position, const uint32_t index,
    const std::chrono::steady_clock::time_point now) {
  constexpr std::string_view kRequest = "spell trace";
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    RefuseEquipmentEnchant(kRequest, target.error());
    return;
  }
  if (const auto refused = game::item::CheckScrollUpgradeEquip(*target)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  if (target->equip.HasAttribute(game::item::kReturnEffectAttribute) &&
      user_.character_data()
              .inventory(InventoryType::kEquip)
              .held(equip_position) != 0) {
    RefuseEquipmentEnchant(kRequest, "equipment is reserved");
    return;
  }
  std::array<game::item::ScrollUnit, ec::kMaxSpellTraceUnits> units{};
  const size_t count = game::item::GetScrollUpgradeInfos(
      target->equip, target->equip_item, units);
  if (index >= count) {
    RefuseEquipmentEnchant(kRequest, "no such tier");
    return;
  }
  const game::item::ScrollUnit& unit = units.at(index);
  const bool normal = unit.kind == game::item::SpellTraceKind::kNormal;
  if (normal && target->equip.item.ruc == 0) {
    RefuseEquipmentEnchant(kRequest, "no upgrades left");
    return;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.Remove(ec::kSpellTraceItemId, unit.cost);
  const auto spent = builder.Finish(user_.inventory().available_item_sns());
  if (!spent) {
    RefuseEquipmentEnchant(kRequest, "not enough Spell Traces");
    return;
  }
  const game::item::ItemSlot before = target->equip;
  game::item::ItemSlotEquip updated = target->equip;
  const game::item::UpgradeRates rates = GetUpgradeRates();
  util::Rng& rng = *user_.field()->rng();
  int32_t chance = unit.chance;
  if (normal) {
    if (updated.HasAttribute(game::item::kLuckyDayAttribute)) {
      chance += ec::kLuckyDayBonusPercent;
    }
    chance += rates.item_upgrade_bonus_r;
  }
  const bool success = rng.Roll(std::min(chance, ec::kMaxSuccessPercent),
                                ec::kMaxSuccessPercent);
  if (success) {
    switch (unit.kind) {
      case game::item::SpellTraceKind::kNormal:
        game::item::ApplyUpgradeStats(game::item::GetUpgradeStats(unit.option),
                                      updated.item);
        break;
      case game::item::SpellTraceKind::kInnocence:
        game::item::ResetUpgrade(updated, target->equip_item);
        break;
      case game::item::SpellTraceKind::kCleanSlate:
        static_cast<void>(
            game::item::RecoverUpgradeSlot(updated, target->equip_item));
        break;
    }
  } else if (normal &&
             !updated.HasAttribute(game::item::kRucBarrierAttribute) &&
             !rng.Roll(rates.item_tuc_protect_r, ec::kMaxSuccessPercent)) {
    --updated.item.ruc;
  }
  if (normal) {
    updated.item.attribute = static_cast<int16_t>(
        updated.item.attribute & ~(game::item::kUpgradeAssistAttributes |
                                   game::item::kReturnEffectAttribute));
  }
  const bool offer_return =
      normal && updated.item.ruc < target->equip.item.ruc &&
      target->equip.HasAttribute(game::item::kReturnEffectAttribute);
  if (offer_return &&
      !PrepareReturnEffect(target->equip, ec::kSpellTraceItemId)) {
    RefuseEquipmentEnchant(kRequest, "cannot save the Return Scroll choice");
    return;
  }
  const int32_t equip_id = updated.base.item_id;
  util::LogDebug("[Item] {} spell trace tier {} on {}: {}",
                 user_.character_id(), index, equip_id,
                 success ? "success" : "fail");
  const bool lost_slot =
      !offer_return && !success && updated.item.ruc < target->equip.item.ruc;
  ApplyEquipUpgrade(*spent, equip_position, &updated, false, offer_return);
  const game::item::ItemSlot after = updated;
  user_.socket().SendPacket(enchant_packet::ScrollUpgradeResult(
      ec::kScrollUpgradeFever,
      success ? ec::ScrollUpgradeResult::kSuccess
              : ec::ScrollUpgradeResult::kFail,
      before, after));
  ShowItemUpgradeEffect(
      {.scroll_id = ec::kSpellTraceItemId, .equip_position = equip_position},
      equip_id,
      success ? ItemUpgradeResult::kSuccess : ItemUpgradeResult::kFail,
      lost_slot && PreparePamsSong(equip_position));
  if (offer_return) {
    static_cast<void>(ShowReturnEffect());
  }
}

void UserItemUpgrade::OnHyperUpgradeDisplayRequest(
    const int32_t equip_position) {
  constexpr std::string_view kRequest = "star force display";
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    RefuseEquipmentEnchant(kRequest, target.error());
    return;
  }
  const int32_t type = game::item::GetHyperUpgradeType(0, target->equip_item);
  if (const auto refused = game::item::CheckHyperUpgrade(type, *target)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const game::item::HyperUpgradeRates rates = game::item::GetHyperUpgradeRates(
      target->equip, target->equip_item,
      GetHyperUpgradeFailStreak(target->equip.sn));
  user_.socket().SendPacket(enchant_packet::HyperUpgradeDisplay(
      {.downgrade = rates.downgrade,
       .meso =
           game::item::GetHyperUpgradeCost(target->equip, target->equip_item),
       .success_permille = rates.success,
       .destroy_permille_of_failures =
           game::item::GetDestroyPermilleOfFailures(rates),
       .mini_game_disabled = ec::kHyperUpgradeMiniGameDisabled,
       .option = game::item::GetHyperUpgradeStepStats(
           target->equip, target->equip_item, target->equip.option.chuc)}));
}

void UserItemUpgrade::OnMiniGameDisplayRequest() {
  if (user_.field() == nullptr || user_.field()->rng() == nullptr) {
    return;
  }
  const auto seed = static_cast<uint32_t>(user_.field()->rng()->Next());
  enchant_session_.mini_game_seed = seed;
  user_.socket().SendPacket(
      enchant_packet::MiniGameDisplay(ec::kMiniGameType, seed));
}

void UserItemUpgrade::OnHyperUpgradeRequest(
    const int16_t equip_position, const std::optional<uint32_t> proof,
    const std::chrono::steady_clock::time_point now) {
  constexpr std::string_view kRequest = "star force";
  const std::optional<uint32_t> seed = enchant_session_.mini_game_seed;
  enchant_session_.mini_game_seed.reset();
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const auto target = FindUpgradeTarget(equip_position);
  if (!target) {
    RefuseEquipmentEnchant(kRequest, target.error());
    return;
  }
  const int32_t type = game::item::GetHyperUpgradeType(0, target->equip_item);
  if (const auto refused = game::item::CheckHyperUpgrade(type, *target)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const int64_t cost =
      game::item::GetHyperUpgradeCost(target->equip, target->equip_item);
  if (user_.character_data().character_stat().money < cost) {
    RefuseEquipmentEnchant(kRequest, "not enough mesos");
    return;
  }
  const int64_t sn = target->equip.sn;
  const game::item::HyperUpgradeRates rates = game::item::GetHyperUpgradeRates(
      target->equip, target->equip_item, GetHyperUpgradeFailStreak(sn));
  int32_t success = rates.success;
  if (proof && seed && game::item::GetMiniGameProof(*seed) == *proof) {
    success =
        std::min(ec::kPermille,
                 static_cast<int32_t>(success * ec::kMiniGameSuccessRate));
  } else if (proof) {
    util::LogInfo("[Item] {} star force proof {} does not match its seed",
                  user_.character_id(), *proof);
  }
  const game::item::ItemSlot before = target->equip;
  game::item::ItemSlotEquip updated = target->equip;
  if (!user_.inventory().IncMoney(-cost, false)) {
    RefuseEquipmentEnchant(kRequest, "mesos not taken");
    return;
  }
  const int32_t roll = user_.field()->rng()->NextInt(0, ec::kPermille - 1);
  ec::HyperUpgradeResult result = ec::HyperUpgradeResult::kFailKeep;
  if (roll < success) {
    result = ec::HyperUpgradeResult::kSuccess;
    ++updated.option.chuc;
    updated.item.item_state |= game::item::kHyperUpgradeItemState;
  } else if (roll < success + rates.destroy) {
    result = ec::HyperUpgradeResult::kDestroyed;
    updated.item.special_attribute = static_cast<int16_t>(
        updated.item.special_attribute | game::item::kVestigeSpecialAttribute);
  } else if (rates.downgrade && updated.option.chuc > 0) {
    result = ec::HyperUpgradeResult::kFailDrop;
    --updated.option.chuc;
  }
  const bool failed = result == ec::HyperUpgradeResult::kFailKeep ||
                      result == ec::HyperUpgradeResult::kFailDrop;
  enchant_session_.fail_streak = failed ? GetHyperUpgradeFailStreak(sn) + 1 : 0;
  enchant_session_.fail_streak_sn = sn;
  enchant_session_.vega_fever_sn =
      result == ec::HyperUpgradeResult::kFailDrop ? sn : 0;
  enchant_session_.vega_fever_stars = updated.option.chuc;
  util::LogDebug("[Item] {} star force on {} at {} stars: result {}",
                 user_.character_id(), updated.base.item_id,
                 target->equip.option.chuc,
                 static_cast<int>(std::to_underlying(result)));
  const bool destroyed = result == ec::HyperUpgradeResult::kDestroyed;
  ApplyEquipUpgrade({}, equip_position, &updated, false);
  const game::item::ItemSlot after = updated;
  user_.socket().SendPacket(
      enchant_packet::HyperUpgradeResult(result, destroyed, before, after));
}

void UserItemUpgrade::OnTransmissionRequest(
    const int16_t item_position, const int16_t trace_position,
    const std::chrono::steady_clock::time_point now) {
  constexpr std::string_view kRequest = "transmission";
  if (const auto refused = CheckUpgradeRequest(now)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  if (item_position <= 0 || item_position == trace_position) {
    RefuseEquipmentEnchant(kRequest, "the used item must be in the bag");
    return;
  }
  const auto item = FindUpgradeTarget(item_position);
  const auto trace = FindUpgradeTarget(trace_position);
  if (!item || !trace) {
    RefuseEquipmentEnchant(kRequest, !item ? item.error() : trace.error());
    return;
  }
  if (const auto refused = game::item::CheckEnchantablePair(*item, *trace)) {
    RefuseEquipmentEnchant(kRequest, *refused);
    return;
  }
  const game::item::ItemSlot used = item->equip;
  game::item::ItemSlotEquip restored = trace->equip;
  restored.item.special_attribute = static_cast<int16_t>(
      restored.item.special_attribute & ~game::item::kVestigeSpecialAttribute);
  game::inventory::InventoryChange change;
  if (!change.Push({.type = InventoryOperationType::kRemove,
                    .tab = InventoryType::kEquip,
                    .position = item_position,
                    .item_id = item->equip.base.item_id})) {
    RefuseEquipmentEnchant(kRequest, "change did not fit");
    return;
  }
  util::LogDebug("[Item] {} transmission {} into trace {}",
                 user_.character_id(), item->equip.base.item_id,
                 restored.base.item_id);
  ApplyEquipUpgrade(change, trace_position, &restored, false);
  const game::item::ItemSlot after = restored;
  user_.socket().SendPacket(enchant_packet::TransmissionResult(used, after));
}

namespace {

namespace ego_packet = net::packets::ego_equip;

// CUIEgoEquip::OnButtonClicked 0xE988C0 arms a 1000 ms gauge before CP 536
constexpr auto kEgoEquipGaugeMinInterval = std::chrono::milliseconds(900);

// Shown by OnCheckUpgradeItemResult 0xE97DC0 through Notice_AutoLineChange
constexpr std::string_view kEgoEquipItemRefusedText =
    "This item cannot be used on Zero's weapons.";

// OnItemUpgradeEffect 0xE97EC0 fades the screen for Change Potential
constexpr bool kPotentialResetFade = true;

[[nodiscard]] std::optional<game::item::ItemSlotEquip> MakeZeroWeapon(
    const int32_t item_id, const int64_t sn) {
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (source == nullptr) {
    return std::nullopt;
  }
  game::item::ItemSlot made = game::item::MakeItem(*source, item_id, 1, sn, 0);
  auto* equip = std::get_if<game::item::ItemSlotEquip>(&made);
  if (equip == nullptr) {
    return std::nullopt;
  }
  return *equip;
}

}  // namespace

void UserItemUpgrade::OnEgoEquipGaugeComplete(
    const std::chrono::steady_clock::time_point now) {
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(user_.character_data())) {
    util::LogDebug("[Item] {} CP 536 refused: {}", user_.character_id(),
                   *refused);
    return;
  }
  if (now - zero_weapon_session_.last_gauge_complete <
      kEgoEquipGaugeMinInterval) {
    util::LogDebug("[Item] {} CP 536 refused: faster than the gauge",
                   user_.character_id());
    return;
  }
  zero_weapon_session_.last_gauge_complete = now;
  user_.socket().SendPacket(ego_packet::EgoEquipGaugeCompleteReturn());
}

void UserItemUpgrade::OnEgoEquipCostRequest(const uint32_t index,
                                            const bool confirm) {
  const std::optional<game::item::EgoEquipCost> cost =
      game::item::GetEgoEquipCost(index);
  if (!cost) {
    util::LogDebug("[Item] {} CP 538 index {} has no cost",
                   user_.character_id(), index);
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(user_.character_data())) {
    util::LogDebug("[Item] {} CP 538 refused: {}", user_.character_id(),
                   *refused);
    return;
  }
  const CharacterStat& stat = user_.character_data().character_stat();
  const bool disable = cost->mesos > stat.money || cost->wp > stat.wp;
  user_.socket().SendPacket(ego_packet::EgoEquipCreateUpgradeItemCostInfo(
      {.index = static_cast<game::item::EgoEquipCostIndex>(index),
       .cost = *cost,
       .confirm = confirm && !disable,
       .disable = disable}));
}

void UserItemUpgrade::OnEgoEquipCreateUpgradeItem(
    const uint32_t index, const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} Change Potential (index {}) refused: {}",
                   user_.character_id(), index, why);
    user_.socket().SendPacket(
        ego_packet::EgoEquipItemUpgradeEffect(false, false));
  };
  if (const auto refused = CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  if (index != std::to_underlying(game::item::EgoEquipCostIndex::kPotential)) {
    refuse("only index 1 asks for CP 537");
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(user_.character_data())) {
    refuse(*refused);
    return;
  }
  const auto target = FindUpgradeTarget(game::item::kZeroLapisPosition);
  if (!target) {
    refuse(target.error());
    return;
  }
  if (const auto refused = game::item::CheckEgoEquipPotentialReset(*target)) {
    refuse(*refused);
    return;
  }
  const game::item::EgoEquipCost cost = game::item::kPotentialResetCost;
  const CharacterStat& stat = user_.character_data().character_stat();
  if (stat.money < cost.mesos || stat.wp < cost.wp) {
    refuse("not enough mesos or WP");
    return;
  }
  const game::item::ItemSlotEquip rolled =
      game::item::RollEgoEquipPotentialReset(*target, *user_.field()->rng());
  if (!user_.inventory().IncMoney(-cost.mesos, false) ||
      !user_.stat().IncWp(-cost.wp)) {
    util::LogError("[Item] {} Change Potential cost not fully taken",
                   user_.character_id());
  }
  util::LogDebug("[Item] {} Change Potential on {}: lines {} {} {}",
                 user_.character_id(), rolled.base.item_id,
                 rolled.option.options[0], rolled.option.options[1],
                 rolled.option.options[2]);
  ApplyEquipUpgrade({}, game::item::kZeroLapisPosition, &rolled, false);
  user_.socket().SendPacket(
      ego_packet::EgoEquipItemUpgradeEffect(true, kPotentialResetFade));
}

void UserItemUpgrade::OnEgoEquipCheckUpgradeItem(const InventoryType tab,
                                                 const int16_t position,
                                                 const uint32_t visible_index) {
  const auto answer = [&](const std::string_view why) {
    if (!why.empty()) {
      util::LogDebug("[Item] {} CP 540 item at {}/{} refused: {}",
                     user_.character_id(),
                     static_cast<int>(std::to_underlying(tab)), position, why);
    }
    user_.socket().SendPacket(ego_packet::EgoEquipCheckUpgradeItemResult(
        why.empty(),
        why.empty() ? std::string_view{} : kEgoEquipItemRefusedText,
        visible_index));
  };
  if (tab != InventoryType::kConsume && tab != InventoryType::kCash) {
    answer("not a consume or cash tab");
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(user_.character_data())) {
    answer(*refused);
    return;
  }
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(tab, position);
  const wz::ItemTemplate* item =
      slot != nullptr
          ? wz::ItemInfo::Get().GetItem(game::item::Base(*slot).item_id)
          : nullptr;
  if (item == nullptr) {
    answer("no item at the position");
    return;
  }
  const auto target = FindUpgradeTarget(game::item::kZeroLapisPosition);
  if (!target) {
    answer(target.error());
    return;
  }
  if (const auto refused =
          game::item::CheckEgoEquipUpgradeItem(*item, *target)) {
    answer(*refused);
    return;
  }
  zero_weapon_session_.checked_item =
      game::item::ZeroWeaponSession::CheckedItem{
          .tab = tab, .position = position, .item_id = item->item_id()};
  answer({});
}

int32_t UserItemUpgrade::GetZeroWeaponTier() const {
  const auto pair = game::item::FindZeroWeaponPair(user_.character_data());
  return pair ? game::item::GetZeroWeaponTier(pair->lazuli.base.item_id) : -1;
}

bool UserItemUpgrade::UpgradeZeroWeapon(const bool keep_upgrades) {
  const auto pair = game::item::FindZeroWeaponPair(user_.character_data());
  if (!pair) {
    return false;
  }
  const game::item::ItemSlotEquip old_lazuli = pair->lazuli;
  const game::item::ItemSlotEquip old_lapis = pair->lapis;
  const int32_t tier = game::item::GetZeroWeaponTier(old_lazuli.base.item_id);
  const std::optional<int32_t> level = game::item::GetNextZeroWeaponLevel(tier);
  if (tier != game::item::GetZeroWeaponTier(old_lapis.base.item_id) || !level ||
      std::cmp_less(user_.character_data().character_stat().level, *level)) {
    return false;
  }
  const game::item::ZeroWeaponIds ids = game::item::GetZeroWeaponIds(tier + 1);
  std::optional<game::item::ItemSlotEquip> lazuli =
      MakeZeroWeapon(ids.lazuli, old_lazuli.sn);
  std::optional<game::item::ItemSlotEquip> lapis =
      MakeZeroWeapon(ids.lapis, old_lapis.sn);
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* old_lazuli_item =
      items.GetItem(old_lazuli.base.item_id);
  const wz::ItemTemplate* old_lapis_item =
      items.GetItem(old_lapis.base.item_id);
  const wz::ItemTemplate* lazuli_item = items.GetItem(ids.lazuli);
  const wz::ItemTemplate* lapis_item = items.GetItem(ids.lapis);
  if (!lazuli || !lapis || old_lazuli_item == nullptr ||
      old_lapis_item == nullptr || lazuli_item == nullptr ||
      lapis_item == nullptr) {
    return false;
  }
  if (keep_upgrades) {
    lazuli = game::item::MirrorZeroWeapon(old_lazuli, *old_lazuli_item, *lazuli,
                                          *lazuli_item);
    lapis = game::item::MirrorZeroWeapon(old_lapis, *old_lapis_item, *lapis,
                                         *lapis_item);
  }
  if (!ReplaceZeroWeapons(*lazuli, *lapis)) {
    return false;
  }
  util::LogInfo("[Item] {} Zero weapons tier {} -> {} ({})",
                user_.character_id(), tier, tier + 1,
                keep_upgrades ? "upgrades kept" : "fresh");
  return true;
}

bool UserItemUpgrade::SetZeroWeaponTier(const int32_t tier) {
  if (tier < 0 || tier >= game::item::kZeroWeaponTierCount ||
      !game::job::IsZeroJob(user_.character_data().character_stat().job)) {
    return false;
  }
  const game::inventory::Inventory& equips =
      user_.character_data().inventory(InventoryType::kEquip);
  const auto worn_sn = [&](const int16_t position) -> std::optional<int64_t> {
    const game::inventory::InventoryItem* worn = equips.Find(position);
    if (worn == nullptr) {
      return user_.inventory().TakeSerialNumber();
    }
    if (!game::item::IsZeroWeaponItem(game::item::Base(worn->item).item_id)) {
      return std::nullopt;
    }
    return worn->sn;
  };
  const std::optional<int64_t> lazuli_sn =
      worn_sn(game::item::kZeroLazuliPosition);
  const std::optional<int64_t> lapis_sn =
      worn_sn(game::item::kZeroLapisPosition);
  if (!lazuli_sn || !lapis_sn) {
    return false;
  }
  const game::item::ZeroWeaponIds ids = game::item::GetZeroWeaponIds(tier);
  const std::optional<game::item::ItemSlotEquip> lazuli =
      MakeZeroWeapon(ids.lazuli, *lazuli_sn);
  const std::optional<game::item::ItemSlotEquip> lapis =
      MakeZeroWeapon(ids.lapis, *lapis_sn);
  return lazuli && lapis && ReplaceZeroWeapons(*lazuli, *lapis);
}

bool UserItemUpgrade::ReplaceZeroWeapons(
    const game::item::ItemSlotEquip& lazuli,
    const game::item::ItemSlotEquip& lapis) {
  game::inventory::Inventory& equips =
      user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  game::inventory::InventoryChange change;
  for (const auto& [position, equip] :
       {std::pair{game::item::kZeroLazuliPosition, &lazuli},
        std::pair{game::item::kZeroLapisPosition, &lapis}}) {
    if (!change.Push({.type = InventoryOperationType::kAdd,
                      .tab = InventoryType::kEquip,
                      .position = position,
                      .value = 1,
                      .item_id = equip->base.item_id,
                      .date_expire = equip->base.date_expire,
                      .client_only = true})) {
      return false;
    }
  }
  for (const auto& [position, equip] :
       {std::pair{game::item::kZeroLazuliPosition, &lazuli},
        std::pair{game::item::kZeroLapisPosition, &lapis}}) {
    if (user_.character_data().ex().memorial_cube_equip_position == position &&
        user_.character_data().GetItem(
            InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition) !=
            nullptr) {
      ClearMemorialCube(true);
    }
    equips.Put({.position = position, .sn = equip->sn, .item = *equip});
  }
  user_.MarkDirty();
  user_.inventory().ApplyInventoryChange(change, false);
  user_.look().BroadcastAvatarModified();
  return true;
}

UserItemUpgrade::UserItemUpgrade(User& user) : user_(user) {}

}  // namespace lonems::user
