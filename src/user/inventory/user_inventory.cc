#include "user/inventory/user_inventory.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>

#include "account/account.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/donor/clone_item.h"
#include "game/donor/donor.h"
#include "game/evolving/evolving_system.h"
#include "game/field/field.h"
#include "game/field/voyage/voyage.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/inventory/item_sn_allocator.h"
#include "game/item/body_part.h"
#include "game/item/exp_coupon.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/quest/quest_act.h"
#include "game/stat/stat_bonus.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/inventory_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/active_look.h"
#include "user/combat/user_combat.h"
#include "user/companion/user_android.h"
#include "user/inventory/user_evolving.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/look/user_look.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

using game::character::CharacterStat;

}  // namespace

bool UserInventory::CanIncMoney(const int64_t delta) const {
  const int64_t money = user_.character_data().character_stat().money;
  return delta != 0 && delta >= -money &&
         delta <= game::constants::kMaxMoney - money;
}

bool UserInventory::IncMaplePoint(const int32_t amount,
                                  const bool show_message) {
  const int64_t target = std::clamp<int64_t>(
      int64_t{user_.mutable_account().maple_point()} + amount, 0,
      std::numeric_limits<int32_t>::max());
  const auto applied =
      static_cast<int32_t>(target - user_.mutable_account().maple_point());
  if (applied == 0) {
    return false;
  }
  int64_t request_id = 0;
  if (!user_.account().CanAppendCharge(db::CashCurrency::kMaplePoint, 0,
                                       applied)) {
    const std::optional<int64_t> sn = TakeSerialNumber();
    if (!sn) {
      return false;
    }
    request_id = *sn;
  }
  user_.mutable_account().AddMaplePoint(applied, request_id);
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::SetMaplePoint(
      user_.mutable_account().maple_point()));
  if (show_message && applied > 0) {
    user_.socket().SendPacket(net::packets::wvs_context::ScriptProgressMessage(
        std::format("You have gained {} NX.", applied)));
  }
  return true;
}

void UserInventory::SetCashBalance(const db::CashBalance& balance) {
  user_.mutable_account().set_cash_balance(balance);
  user_.socket().SendPacket(net::packets::wvs_context::SetMaplePoint(
      user_.mutable_account().maple_point()));
}

bool UserInventory::IncMoney(const int64_t delta, const bool show_message) {
  if (!CanIncMoney(delta)) {
    return false;
  }
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  const int64_t money = stat.money + delta;
  stat.money = money;
  user_.MarkDirty();
  if (show_message) {
    user_.socket().SendPacket(
        net::packets::message::IncMoney(util::ClampToInt32(delta)));
  }
  user_.stat().SendStatChanged(cs::kMoney);
  return true;
}

namespace {

using game::inventory::InventoryType;

}  // namespace

size_t UserInventory::available_item_sns() const {
  if (item_sn_allocator_ == nullptr) {
    return 0;
  }
  item_sn_allocator_->Prefetch();
  return item_sn_allocator_->available();
}

std::optional<std::string_view> UserInventory::GiveRewardBox(
    game::reward_box::RewardBoxItem item,
    const std::optional<game::reward_box::DojangRankingGift> ranking_gift) {
  if (reward_box_giver_ == nullptr) {
    return "the user is not on a channel";
  }
  return reward_box_giver_->Give(user_, std::move(item), ranking_gift);
}

std::optional<int64_t> UserInventory::PlaceCashItem(
    const game::inventory::InventoryType tab, const int16_t position,
    game::item::ItemSlot item) {
  game::inventory::Inventory& inventory =
      user_.mutable_character_data().mutable_inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count()) ||
      inventory.Find(position) != nullptr || available_item_sns() == 0) {
    return std::nullopt;
  }
  const int64_t sn = item_sn_allocator_->Take();
  if (auto* equip = std::get_if<game::item::ItemSlotEquip>(&item)) {
    equip->sn = sn;
  } else if (auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item)) {
    bundle->sn = sn;
  }
  inventory.Put({.position = position, .sn = sn, .item = std::move(item)});
  user_.MarkDirty();
  return sn;
}

std::optional<game::inventory::InventoryItem> UserInventory::TakeCashItem(
    const game::inventory::InventoryType tab, const int64_t cash_item_sn) {
  game::inventory::Inventory& inventory =
      user_.mutable_character_data().mutable_inventory(tab);
  std::optional<game::inventory::InventoryItem> taken;
  inventory.ForEachItem([&](const game::inventory::InventoryItem& slot) {
    if (!taken && slot.position > 0 &&
        game::item::Base(slot.item).cash_item_sn == cash_item_sn) {
      taken = slot;
    }
  });
  if (taken) {
    inventory.Remove(taken->position);
    user_.MarkDirty();
  }
  return taken;
}

void UserInventory::SetInventorySlotCount(
    const game::inventory::InventoryType tab, const uint8_t count) {
  user_.mutable_character_data().mutable_inventory(tab).set_slot_count(count);
  if (tab == InventoryType::kConsume &&
      user_.donor().clone_item.migration_pending) {
    user_.donor().clone_item.next_migration = {};
  }
  if (tab == InventoryType::kConsume &&
      user_.donor().pet_vac_migration_pending) {
    user_.donor().next_pet_vac_migration = {};
  }
  user_.MarkDirty();
}

bool UserInventory::IncInventorySlotCount(
    const game::inventory::InventoryType tab, const int32_t delta) {
  const int32_t before = user_.character_data().inventory(tab).slot_count();
  const int32_t after = std::min<int32_t>(
      before + delta, game::constants::kInventoryMaxSlotCount);
  if (delta <= 0 || after <= before) {
    return false;
  }
  SetInventorySlotCount(tab, static_cast<uint8_t>(after));
  user_.socket().SendPacket(net::packets::wvs_context::InventoryGrow(
      tab, static_cast<uint8_t>(after)));
  return true;
}

void UserInventory::SetEquipExtExpire(const int64_t expire) {
  user_.mutable_character_data().mutable_ex().equip_ext_expire = expire;
  user_.MarkDirty();
}

void UserInventory::RestoreCashItem(const game::inventory::InventoryType tab,
                                    game::inventory::InventoryItem item) {
  user_.mutable_character_data().mutable_inventory(tab).Put(std::move(item));
  user_.stat().mutable_exp_coupon().Invalidate();
  user_.MarkDirty();
}

std::optional<int64_t> UserInventory::TakeSerialNumber() {
  if (available_item_sns() == 0) {
    return std::nullopt;
  }
  return item_sn_allocator_->Take();
}

bool UserInventory::SetBitsCase(const int32_t item_id) {
  using game::inventory::kBitsCaseQuest;
  using game::item::BodyPart;
  if (game::item::ItemSubType(item_id) != game::inventory::kBitsCaseSubtype) {
    return false;
  }
  auto& character = user_.mutable_character_data();
  const auto* info = wz::ItemInfo::Get().GetItem(item_id);
  const int64_t now = util::NowUnixMillis();
  const auto* held =
      character.inventory(InventoryType::kInstall)
          .FindIf([&](const game::inventory::InventoryItem& entry) {
            const auto& base = game::item::Base(entry.item);
            return base.item_id == item_id && !base.IsExpired(now);
          });
  if (info == nullptr || held == nullptr) {
    return false;
  }
  const int32_t slots = info->spec_slot_count();
  const int32_t columns = info->spec_slot_per_line();
  const int16_t first = std::to_underlying(BodyPart::kBits);
  const int16_t last = std::to_underlying(BodyPart::kBitsLast);
  if (slots <= 0 || slots > last - first + 1 || columns <= 0 ||
      columns > slots) {
    return false;
  }
  for (int32_t part = first + slots; part <= last; ++part) {
    if (character.inventory(InventoryType::kEquip)
            .Find(static_cast<int16_t>(-part)) != nullptr) {
      return false;
    }
  }
  const std::string index =
      std::to_string(item_id - game::inventory::kBitsCaseItemBase);
  if (character.GetQuestEx(kBitsCaseQuest, "e") == "1" &&
      character.GetQuestEx(kBitsCaseQuest, "c") == index &&
      character.GetQuestEx(kBitsCaseQuest, "s") == std::to_string(slots) &&
      character.GetQuestEx(kBitsCaseQuest, "l") == std::to_string(columns)) {
    return true;
  }
  std::ignore = character.SetQuestEx(kBitsCaseQuest, "c", index);
  std::ignore =
      character.SetQuestEx(kBitsCaseQuest, "s", std::to_string(slots));
  std::ignore =
      character.SetQuestEx(kBitsCaseQuest, "l", std::to_string(columns));
  user_.quests().SetQuestEx(kBitsCaseQuest, "e", "1");
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  if (const uint64_t clamped = user_.stat().ClampHpMpToMax(); clamped != 0) {
    user_.stat().SendStatChanged(clamped);
  }
  return true;
}

void UserInventory::ApplyInventoryChange(
    const game::inventory::InventoryChange& change,
    const bool excl_request_sent, const game::item::ItemSlot* placed,
    std::span<const game::inventory::InventoryItem> restored,
    net::packets::wvs_context::InventoryPickupBatch* const pickup_batch) {
  using game::inventory::InventoryOperationType;
  for (const game::inventory::ItemDelta& core : change.core_changes()) {
    const bool applied =
        core.count > 0 ? user_.evolving().GainCore(core.item_id, core.count)
                       : user_.evolving().RemoveCore(core.item_id, -core.count);
    if (!applied) {
      util::LogError("[Evolving] {} could not apply planned core {} x{}",
                     user_.character_id(), core.item_id, core.count);
      return;
    }
  }
  if (!change.core_changes().empty() && change.operations().empty() &&
      !excl_request_sent) {
    return;
  }
  user_.stat().mutable_exp_coupon().Invalidate();
  game::inventory::InventoryChange closed_bags;
  bool bits_case_changed = false;
  bool piece_changed = false;
  bool clone_changed = false;
  bool use_changed = false;
  for (const game::inventory::InventoryOperation& operation :
       change.operations()) {
    use_changed |= operation.tab == InventoryType::kConsume;
    if (operation.tab == InventoryType::kConsume) {
      const auto& clone = user_.donor().clone_item;
      clone_changed |= operation.item_id == game::donor::kCloneSoda ||
                       (clone.active_position != 0 &&
                        (clone.active_position == operation.position ||
                         (operation.type == InventoryOperationType::kMove &&
                          clone.active_position == operation.value)));
      if (operation.type == InventoryOperationType::kRemove &&
          clone.migration_pending) {
        user_.donor().clone_item.next_migration = {};
      }
    }
    if (operation.tab == InventoryType::kConsume &&
        operation.type == InventoryOperationType::kRemove &&
        user_.donor().pet_vac_migration_pending) {
      user_.donor().next_pet_vac_migration = {};
    }
    piece_changed |= operation.item_id == game::donor::kTesterSupportBox;
    if (operation.item_id == game::donor::kTetrisPiece) {
      user_.donor().pet_vac_migration_pending = true;
      user_.donor().next_pet_vac_migration = {};
    }
    if (operation.client_only) {
      continue;
    }
    game::inventory::Inventory& inventory =
        user_.mutable_character_data().mutable_inventory(operation.tab);
    if (operation.tab == InventoryType::kInstall) {
      const auto* existing = inventory.Find(operation.position);
      bits_case_changed |=
          game::item::ItemSubType(operation.item_id) ==
              game::inventory::kBitsCaseSubtype ||
          (existing != nullptr &&
           game::item::ItemSubType(game::item::Base(existing->item).item_id) ==
               game::inventory::kBitsCaseSubtype);
    }
    switch (operation.type) {
      case InventoryOperationType::kAdd:
      case InventoryOperationType::kBagNewItem: {
        if (!restored.empty() &&
            game::item::Base(restored.front().item).item_id ==
                operation.item_id) {
          game::inventory::InventoryItem item = restored.front();
          item.position = operation.position;
          if (auto* bundle =
                  std::get_if<game::item::ItemSlotBundle>(&item.item)) {
            bundle->number = static_cast<uint16_t>(operation.value);
            bundle->base.bag_index = game::item::kNoBagIndex;
          }
          inventory.Put(std::move(item));
          restored = restored.subspan(1);
          break;
        }
        const wz::ItemTemplate* source =
            wz::ItemInfo::Get().GetItem(operation.item_id);
        if (source == nullptr || available_item_sns() == 0) {
          util::LogError("[Inventory] {} cannot create item {}",
                         user_.character_id(), operation.item_id);
          continue;
        }
        const int64_t sn = item_sn_allocator_->Take();
        const auto* placed_equip =
            placed == nullptr ? nullptr
                              : std::get_if<game::item::ItemSlotEquip>(placed);
        if (placed_equip != nullptr &&
            placed_equip->base.item_id == operation.item_id) {
          game::item::ItemSlotEquip equip = *placed_equip;
          equip.sn = sn;
          inventory.Put({.position = operation.position,
                         .sn = sn,
                         .item = std::move(equip)});
          placed = nullptr;
          break;
        }
        inventory.Put(
            {.position = operation.position,
             .sn = sn,
             .item = game::item::MakeItem(*source, operation.item_id,
                                          static_cast<int32_t>(operation.value),
                                          sn, operation.date_expire)});
        break;
      }
      case InventoryOperationType::kUpdateQuantity:
      case InventoryOperationType::kUpdateBagQuantity: {
        const game::inventory::InventoryItem* slot =
            inventory.Find(operation.position);
        if (slot == nullptr) {
          continue;
        }
        game::inventory::InventoryItem updated = *slot;
        if (auto* bundle =
                std::get_if<game::item::ItemSlotBundle>(&updated.item)) {
          bundle->number = static_cast<uint16_t>(operation.value);
        }
        inventory.Put(std::move(updated));
        break;
      }
      case InventoryOperationType::kRemove:
      case InventoryOperationType::kBagRemove: {
        const game::inventory::InventoryItem* slot =
            inventory.Find(operation.position);
        if (slot != nullptr && game::item::IsOpenBagWithItems(
                                   slot->item, user_.character_data())) {
          util::LogError("[Inventory] {} removed bag {} still holds items",
                         user_.character_id(),
                         game::item::Base(slot->item).item_id);
        } else if (slot != nullptr &&
                   game::inventory::IsBagOpened(game::item::Base(slot->item)) &&
                   !game::inventory::IsBagPosition(operation.position)) {
          static_cast<void>(
              closed_bags.Push({.type = InventoryOperationType::kBagRemoveSlot,
                                .tab = operation.tab,
                                .position = static_cast<int16_t>(
                                    game::item::Base(slot->item).bag_index)}));
        }
        inventory.Remove(operation.position);
        break;
      }
      case InventoryOperationType::kBagRemoveSlot:
        CloseBag(operation.tab, static_cast<uint8_t>(operation.position));
        break;
      case InventoryOperationType::kMove:
      case InventoryOperationType::kUpdateBagPos:
      case InventoryOperationType::kBagToBag: {
        const auto target = static_cast<int16_t>(operation.value);
        std::optional<game::inventory::InventoryItem> from;
        std::optional<game::inventory::InventoryItem> to;
        if (const auto* slot = inventory.Find(operation.position)) {
          from = *slot;
        }
        if (const auto* slot = inventory.Find(target)) {
          to = *slot;
        }
        inventory.Remove(operation.position);
        inventory.Remove(target);
        if (from) {
          from->position = target;
          inventory.Put(std::move(*from));
        }
        if (to) {
          to->position = operation.position;
          inventory.Put(std::move(*to));
        }
        break;
      }
      default:
        util::LogError("[Inventory] {} op {} has no apply yet",
                       user_.character_id(),
                       static_cast<int>(std::to_underlying(operation.type)));
        break;
    }
  }
  for (const game::inventory::InventoryOperation& operation :
       change.operations()) {
    if (operation.type != InventoryOperationType::kAdd &&
        operation.type != InventoryOperationType::kBagNewItem) {
      continue;
    }
    const game::inventory::InventoryItem* added = user_.character_data()
                                                      .inventory(operation.tab)
                                                      .Find(operation.position);
    const int64_t added_expire =
        added != nullptr ? game::item::Base(added->item).date_expire : 0;
    if (added_expire != 0) {
      next_general_item_expiry_check_ =
          std::min(next_general_item_expiry_check_, added_expire);
    }
  }
  if (!change.empty()) {
    if (clone_changed) {
      game::donor::UpdateCloneInventory(user_);
    }
    if (piece_changed || (use_changed && user_.donor().pet_vac_serial != 0)) {
      game::donor::UpdatePetVacInventory(user_, piece_changed);
    }
    user_.MarkDirty();
  }
  const bool equip_changed = std::ranges::any_of(
      change.operations(),
      [](const game::inventory::InventoryOperation& operation) {
        return operation.tab == game::inventory::InventoryType::kEquip &&
               (operation.position < 0 ||
                (operation.type == InventoryOperationType::kMove &&
                 operation.value < 0));
      });
  if (pickup_batch != nullptr) {
    pickup_batch->Append(user_.socket(), change, user_.character_data());
    if (!closed_bags.empty() || equip_changed || bits_case_changed) {
      pickup_batch->Flush(user_.socket());
    }
  } else {
    user_.socket().SendPacket(net::packets::wvs_context::InventoryOperation(
        change, user_.character_data(), excl_request_sent));
  }
  if (!closed_bags.empty()) {
    ApplyInventoryChange(closed_bags, false);
  }
  // After LP 42, so a set skill's LP 49 follows the gear that grants it
  if (equip_changed || bits_case_changed) {
    user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
    if (const uint64_t clamped = user_.stat().ClampHpMpToMax(); clamped != 0) {
      user_.stat().SendStatChanged(clamped);
    }
    bool android_slots = false;
    bool costume_slots = false;
    // Two worn positions per move, for the longest change an equip makes
    constexpr size_t kMaxEquipChangedPositions = 16;
    std::array<int16_t, kMaxEquipChangedPositions> worn{};
    size_t worn_count = 0;
    const auto touch = [&](const int64_t position) {
      using game::item::BodyPart;
      if (position < 0 && position >= std::numeric_limits<int16_t>::min() &&
          worn_count < worn.size() &&
          !std::ranges::contains(std::span(worn).first(worn_count),
                                 static_cast<int16_t>(position))) {
        worn[worn_count++] = static_cast<int16_t>(position);
      }
      const int64_t part = -position;
      android_slots = android_slots ||
                      part == std::to_underlying(BodyPart::kAndroid) ||
                      part == std::to_underlying(BodyPart::kMachineHeart);
      costume_slots = costume_slots ||
                      (part >= std::to_underlying(BodyPart::kAndroidCap) &&
                       part <= std::to_underlying(BodyPart::kAndroidGloves));
    };
    for (const game::inventory::InventoryOperation& operation :
         change.operations()) {
      if (operation.tab != game::inventory::InventoryType::kEquip) {
        continue;
      }
      touch(operation.position);
      if (operation.type == InventoryOperationType::kMove) {
        touch(operation.value);
      }
    }
    user_.android().SyncAndroid(android_slots, costume_slots);
    if (worn_count != 0) {
      game::skill::SkillEventData equip_event;
      equip_event.equip_changed.positions = std::span(worn).first(worn_count);
      game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kEquipChanged,
                                  equip_event);
    }
  }
}

std::expected<game::inventory::InventoryChange, game::inventory::InventoryError>
UserInventory::PlanPickUp(const game::item::ItemSlot& item) const {
  const game::item::ItemSlotBase& base = game::item::Base(item);
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item);
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.Add(base.item_id, bundle != nullptr ? bundle->number : 1,
              base.date_expire);
  return builder.Finish(available_item_sns());
}

void UserInventory::ApplyPickUp(
    const game::inventory::InventoryChange& change,
    const game::item::ItemSlot& item, const bool excl_request_sent,
    const std::span<const game::inventory::InventoryItem> restored,
    net::packets::wvs_context::InventoryPickupBatch* const pickup_batch) {
  ApplyInventoryChange(change, excl_request_sent, &item, restored,
                       pickup_batch);
  if (pickup_batch != nullptr) {
    return;
  }
  const int32_t item_id = game::item::Base(item).item_id;
  if (const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&item)) {
    user_.socket().SendPacket(
        net::packets::message::DropPickUpBundle(item_id, bundle->number));
  } else {
    user_.socket().SendPacket(net::packets::message::DropPickUpItem(item_id));
  }
}

bool UserInventory::PickUpMoney(const int32_t amount,
                                const bool excl_request_sent) {
  if (!IncMoney(amount, false)) {
    return false;
  }
  user_.socket().SendPacket(net::packets::message::DropPickUpMoney(amount));
  if (excl_request_sent) {
    ApplyInventoryChange({}, true);
  }
  return true;
}

void UserInventory::PickUpScriptItem(const int32_t item_id,
                                     const bool excl_request_sent) {
  user_.socket().SendPacket(net::packets::message::DropPickUpItem(item_id));
  if (excl_request_sent) {
    ApplyInventoryChange({}, true);
  }
}

void UserInventory::RefusePickUp(
    const std::optional<net::packets::message::DropPickUpMessageType> message) {
  if (message) {
    user_.socket().SendPacket(
        net::packets::message::DropPickUpRefused(*message));
  }
  ApplyInventoryChange({}, true);
}

namespace {

// CWvsContext::SendChangeSlotPositionRequest 0x16A3360: CanSendExclRequest(500)
constexpr auto kChangeSlotPositionInterval = std::chrono::milliseconds(500);

// SendGatherItemRequest 0x1678430 and SendSortItemRequest 0x1678500: 500 ms
constexpr auto kArrangeItemInterval = std::chrono::milliseconds(500);

}  // namespace

const game::inventory::InventoryItem* UserInventory::FindBaggedCashItem(
    const InventoryType tab, const int32_t position) const {
  if (tab < InventoryType::kEquip || tab > InventoryType::kCash) {
    return nullptr;
  }
  const auto& inventory = user_.character_data().inventory(tab);
  if (position < 1 || std::cmp_greater(position, inventory.slot_count())) {
    return nullptr;
  }
  const auto* slot = inventory.Find(static_cast<int16_t>(position));
  if (slot == nullptr || game::item::Base(slot->item).IsCashItem()) {
    return slot;
  }
  const auto* item =
      wz::ItemInfo::Get().GetItem(game::item::Base(slot->item).item_id);
  return item != nullptr && item->cash() != 0 ? slot : nullptr;
}

std::expected<game::inventory::InventoryChange, std::string_view>
UserInventory::PlanCashItemDrop(const int32_t item_id, const int32_t position,
                                const int64_t sn, const int32_t count) const {
  // SendChangeSlotPositionRequest 0x16A3360 checks CField+860 before a drop
  constexpr int32_t kFieldOptDropLimit = 0x400000;
  const auto tab = game::item::GetInventoryType(item_id);
  if (!tab || !user_.in_field() || user_.dead() ||
      user_.field()->instance() != nullptr ||
      (user_.field()->field_template().field_limit() & kFieldOptDropLimit) !=
          0) {
    return std::unexpected("You cannot drop a cash item here right now.");
  }
  const auto* slot = FindBaggedCashItem(*tab, position);
  if (slot == nullptr || sn <= 0 || slot->sn != sn ||
      game::item::Base(slot->item).item_id != item_id) {
    return std::unexpected("That item is no longer in the selected slot.");
  }
  if (game::item::IsProtected(slot->item)) {
    return std::unexpected("That item is sealed.");
  }
  const auto& base = game::item::Base(slot->item);
  const auto& records = user_.character_data().records();
  if (game::item::IsBagItem(item_id) &&
      std::ranges::any_of(records.item_bags, [&](const auto& bag) {
        return bag.bag_item_id == item_id &&
               std::cmp_equal(bag.bag_index, base.bag_index) &&
               bag.inventory_type == std::to_underlying(*tab);
      })) {
    return std::unexpected("An opened inventory bag cannot be transferred.");
  }
  const auto linked = [&](const auto& ring) {
    return base.IsCashItem() && ring.sn == base.cash_item_sn;
  };
  if (game::item::IsSocketBlockedRing(item_id) ||
      std::ranges::any_of(records.couple_records, linked) ||
      std::ranges::any_of(records.friend_records, linked)) {
    return std::unexpected("That relationship ring belongs to your character.");
  }
  const auto* pet = std::get_if<game::item::ItemSlotPet>(&slot->item);
  if (pet != nullptr && pet->active_state != 0) {
    return std::unexpected("Put your pet away before dropping it.");
  }
  if (item_id == user_.remote_state().active_effect_item ||
      item_id == user_.remote_state().portable_chair_id ||
      item_id == game::item::GetActiveNickItem(user_.character_data()) ||
      item_id == GetCustomizeEffect(user_.character_data()).item_id) {
    return std::unexpected("Stop using that item before dropping it.");
  }
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&slot->item);
  if (count != (bundle != nullptr ? bundle->number : 1)) {
    return std::unexpected("The quantity in that slot has changed.");
  }
  const auto change = game::inventory::PlanRemoveAt(
      user_.character_data(), *tab, slot->position, item_id, count,
      util::NowUnixMillis());
  if (!change) {
    return std::unexpected("That item is no longer available to drop.");
  }
  return *change;
}

std::optional<game::item::ItemSlot> UserInventory::TakeItemToDrop(
    const game::inventory::ChangeSlotPositionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} CP 155 drop tab {} slot {} refused: {}",
                   user_.character_id(),
                   static_cast<int>(std::to_underlying(request.tab)),
                   request.from, reason);
    ApplyInventoryChange({}, true);
    return std::nullopt;
  };
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval) {
    return refuse("too fast");
  }
  last_change_slot_position_ = now;
  if (user_.field() == nullptr ||
      user_.character_data().character_stat().hp <= 0 || request.from <= 0 ||
      request.count <= 0 || request.tab < InventoryType::kEquip ||
      request.tab >= InventoryType::kCash) {
    return refuse("invalid");
  }
  if (game::inventory::MovesCommerceSlot(request) &&
      game::field::IsInVoyage(user_)) {
    return refuse("a vessel slot at sea");
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data().inventory(request.tab).Find(request.from);
  if (slot == nullptr) {
    return refuse("empty slot");
  }
  const int32_t item_id = game::item::Base(slot->item).item_id;
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->cash() != 0 ||
      game::item::Base(slot->item).IsCashItem() || item->no_drop() != 0 ||
      game::item::IsUnableDropItem(item_id) ||
      game::item::IsSocketBlockedRing(item_id)) {
    return refuse("not droppable");
  }
  if (game::item::IsProtected(slot->item)) {
    return refuse("sealed");
  }
  if (game::item::IsOpenBagWithItems(slot->item, user_.character_data())) {
    return refuse("open bag with items");
  }
  game::item::ItemSlot dropped = slot->item;
  if (auto* bundle = std::get_if<game::item::ItemSlotBundle>(&dropped)) {
    bundle->number = static_cast<uint16_t>(request.count);
    bundle->base.bag_index = game::item::kNoBagIndex;
  }
  const auto change = game::inventory::PlanRemoveAt(
      user_.character_data(), request.tab, request.from, item_id, request.count,
      util::NowUnixMillis());
  if (!change) {
    return refuse("count");
  }
  ApplyInventoryChange(*change, true);
  return dropped;
}

bool UserInventory::TakeMoneyToDrop(
    const int32_t amount, const std::chrono::steady_clock::time_point now) {
  user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval ||
      user_.field() == nullptr ||
      user_.character_data().character_stat().hp <= 0 ||
      amount < game::constants::kMinDropMoney ||
      amount > game::constants::kMaxDropMoney) {
    return false;
  }
  last_change_slot_position_ = now;
  return IncMoney(-int64_t{amount}, false);
}

void UserInventory::ReturnFailedDrop(
    const std::optional<game::item::ItemSlot>& item, const int32_t meso) {
  if (!item) {
    if (!IncMoney(meso, false)) {
      util::LogError("[Drop] {} lost {} mesos it could not get back",
                     user_.character_id(), meso);
    }
    return;
  }
  const auto change = game::inventory::PlanPlace(user_.character_data(), *item);
  if (!change) {
    util::LogError("[Drop] {} lost item {}, no room to give it back",
                   user_.character_id(), game::item::Base(*item).item_id);
    return;
  }
  ApplyInventoryChange(*change, false, &*item);
}

void UserInventory::OnChangeSlotPositionRequest(
    const game::inventory::ChangeSlotPositionRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (now - last_change_slot_position_ < kChangeSlotPositionInterval) {
    ApplyInventoryChange({}, true);
    return;
  }
  last_change_slot_position_ = now;
  if (game::inventory::MovesUnchangeableEquip(user_.character_data(),
                                              request)) {
    util::LogDebug("[Item] {} CP 155 {} -> {} moves an unchangeable equip",
                   user_.character_id(), request.from, request.to);
    ApplyInventoryChange({}, true);
    return;
  }
  if (game::inventory::MovesCommerceSlot(request) &&
      game::field::IsInVoyage(user_)) {
    util::LogDebug("[Item] {} CP 155 {} -> {} moves a vessel slot at sea",
                   user_.character_id(), request.from, request.to);
    ApplyInventoryChange({}, true);
    return;
  }
  std::ignore = MoveSlotPosition(request);
}

game::inventory::EquipStatTotals UserInventory::EquipCheckTotals(
    const game::inventory::LeftOutEquips& left_out, const int64_t now) const {
  if (std::ranges::all_of(left_out, [](const int16_t p) { return p == 0; })) {
    return {.str = user_.stat().basic_stat().str,
            .dex = user_.stat().basic_stat().dex,
            .int_ = user_.stat().basic_stat().int_,
            .luk = user_.stat().basic_stat().luk};
  }
  const game::character::CharacterData& character = user_.character_data();
  const game::stat::ItemOptionContext options =
      user_.stat().MakeItemOptionContext(now);
  const game::stat::EquippedItems equipped =
      game::stat::GetRealEquip(game::stat::RealEquipInput{
          .character = character,
          .temporary = &user_.buffs().temporary_stats(),
          .psd = &user_.stat().passive_skill_data(),
          .additional = &user_.stat().additional_item_effect(),
          .options = options,
          .left_out = left_out});
  game::stat::BasicStat stat;
  stat.SetFrom(character, equipped,
               game::stat::CheckEquippedSetItem(character, equipped),
               user_.stat().forced_stat(), user_.buffs().temporary_stats(),
               user_.stat().passive_skill_data(), user_.stat().secondary_stat(),
               options);
  return {.str = stat.str, .dex = stat.dex, .int_ = stat.int_, .luk = stat.luk};
}

bool UserInventory::WearEquip(const int32_t item_id) {
  int16_t from = 0;
  user_.character_data()
      .inventory(InventoryType::kEquip)
      .ForEachItem([&](const game::inventory::InventoryItem& slot) {
        if (from == 0 && slot.position > 0 &&
            game::item::Base(slot.item).item_id == item_id) {
          from = slot.position;
        }
      });
  const std::optional<game::item::BodyPart> part =
      game::inventory::FindWearBodyPart(user_.character_data(), item_id);
  if (from == 0 || !part) {
    return false;
  }
  return MoveSlotPosition(
      {.tab = InventoryType::kEquip,
       .from = from,
       .to = static_cast<int16_t>(-std::to_underlying(*part)),
       .count = 1});
}

bool UserInventory::MoveSlotPosition(
    const game::inventory::ChangeSlotPositionRequest& request) {
  const int64_t now = util::NowUnixMillis();
  const auto change = game::inventory::PlanMove(
      user_.character_data(),
      EquipCheckTotals(
          game::inventory::FindReplacedEquips(user_.character_data(), request),
          now),
      request, now);
  if (!change) {
    util::LogDebug(
        "[Item] {} CP 155 tab {} {} -> {} refused ({})", user_.character_id(),
        static_cast<int>(std::to_underlying(request.tab)), request.from,
        request.to, static_cast<int>(std::to_underlying(change.error())));
    ApplyInventoryChange({}, true);
    return false;
  }
  ApplyInventoryChange(*change, true);
  ApplyFirstEquip(*change);
  const bool look_changed = std::ranges::any_of(
      change->operations(),
      [](const game::inventory::InventoryOperation& operation) {
        return operation.tab == InventoryType::kEquip &&
               (game::inventory::IsVisibleEquipPosition(operation.position) ||
                (operation.type ==
                     game::inventory::InventoryOperationType::kMove &&
                 game::inventory::IsVisibleEquipPosition(
                     static_cast<int16_t>(operation.value))));
      });
  if (look_changed && user_.field() != nullptr) {
    user_.look().BroadcastAvatarModified();
  }
  return true;
}

void UserInventory::ApplyFirstEquip(
    const game::inventory::InventoryChange& moved) {
  game::inventory::InventoryChange bound;
  game::character::NonCombatStatExp trait_exp{};
  game::inventory::Inventory& equips =
      user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  for (const game::inventory::InventoryOperation& operation :
       moved.operations()) {
    if (operation.tab != InventoryType::kEquip ||
        operation.type != game::inventory::InventoryOperationType::kMove) {
      continue;
    }
    for (const int64_t end : {int64_t{operation.position}, operation.value}) {
      if (end >= 0) {
        continue;
      }
      const auto position = static_cast<int16_t>(end);
      const game::inventory::InventoryItem* slot = equips.Find(position);
      const auto* equip =
          slot != nullptr ? std::get_if<game::item::ItemSlotEquip>(&slot->item)
                          : nullptr;
      const wz::ItemTemplate* source =
          equip != nullptr ? wz::ItemInfo::Get().GetItem(equip->base.item_id)
                           : nullptr;
      if (source == nullptr) {
        continue;
      }
      game::inventory::InventoryItem updated = *slot;
      auto& updated_equip = std::get<game::item::ItemSlotEquip>(updated.item);
      const bool binded = game::item::BindWhenEquipped(updated_equip, *source);
      const game::character::NonCombatStatExp gained =
          game::item::TakeNonCombatStatExpUp(updated_equip, *source);
      const bool gave_exp = std::ranges::any_of(
          gained, [](const int32_t value) { return value != 0; });
      if (!binded && !gave_exp) {
        continue;
      }
      const game::inventory::InventoryOperation shown{
          .type = game::inventory::InventoryOperationType::kAdd,
          .tab = InventoryType::kEquip,
          .position = position,
          .value = 1,
          .item_id = updated_equip.base.item_id,
          .date_expire = updated_equip.base.date_expire,
          .client_only = true};
      if (!bound.Push(shown)) {
        break;
      }
      for (size_t i = 0; i < trait_exp.size(); ++i) {
        trait_exp[i] += gained[i];
      }
      util::LogDebug("[Item] {} equip {} first equip:{}{}",
                     user_.character_id(), updated_equip.base.item_id,
                     binded ? " bound" : "", gave_exp ? " trait exp" : "");
      equips.Put(std::move(updated));
    }
  }
  if (!bound.empty()) {
    user_.MarkDirty();
    ApplyInventoryChange(bound, false);
  }
  std::ignore = user_.stat().IncNonCombatStatExp(trait_exp, true);
}

void UserInventory::OnArrangeItemRequest(
    const InventoryType tab, const game::inventory::ArrangeOrder order,
    const std::chrono::steady_clock::time_point now) {
  const auto send_result = [&] {
    user_.socket().SendPacket(
        order == game::inventory::ArrangeOrder::kGather
            ? net::packets::wvs_context::GatherItemResult(tab)
            : net::packets::wvs_context::SortItemResult(tab));
  };
  if (now - last_arrange_item_ < kArrangeItemInterval) {
    ApplyInventoryChange({}, true);
    send_result();
    return;
  }
  last_arrange_item_ = now;
  const auto change =
      game::inventory::PlanArrangeItem(user_.character_data(), tab, order);
  if (!change) {
    util::LogDebug("[Item] {} arrange tab {} order {} refused ({})",
                   user_.character_id(),
                   static_cast<int>(std::to_underlying(tab)),
                   static_cast<int>(std::to_underlying(order)),
                   static_cast<int>(std::to_underlying(change.error())));
    ApplyInventoryChange({}, true);
    send_result();
    return;
  }
  if (!change->merge.empty()) {
    ApplyInventoryChange(change->merge, false);
  }
  ApplyInventoryChange(change->move, true);
  send_result();
}

std::optional<game::inventory::InventoryError> UserInventory::CanExchangeItems(
    const std::span<const ItemDelta> items) const {
  game::inventory::PlanBuilder builder(user_.character_data());
  for (const ItemDelta& item : items) {
    builder.Adjust(item);
  }
  const auto change = builder.Finish(available_item_sns());
  return change ? std::nullopt : std::optional(change.error());
}

std::optional<game::inventory::InventoryError> UserInventory::ExchangeItems(
    const std::span<const ItemDelta> items, const int64_t money,
    const bool show_effect, const ExchangePoints points) {
  game::inventory::PlanBuilder builder(user_.character_data());
  return FinishExchange(builder, items, {}, money, show_effect, points);
}

std::optional<game::inventory::InventoryError> UserInventory::ExchangeItems(
    const ItemSlotTake& take, const std::span<const ItemDelta> items,
    const bool show_effect) {
  using game::inventory::InventoryError;
  if (take.tab < game::inventory::InventoryType::kEquip ||
      take.tab > game::inventory::InventoryType::kCash) {
    return InventoryError::kInvalidPosition;
  }
  const auto& bag = user_.character_data().inventory(take.tab);
  if (take.position <= 0 || std::cmp_greater(take.position, bag.slot_count())) {
    return InventoryError::kInvalidPosition;
  }
  const auto* slot = bag.Find(take.position);
  if (slot == nullptr || bag.held(take.position) != 0) {
    return InventoryError::kInvalidPosition;
  }
  if (slot->sn != take.sn || game::item::IsProtected(slot->item)) {
    return InventoryError::kItemMismatch;
  }
  const auto& base = game::item::Base(slot->item);
  if (base.IsExpired(util::NowUnixMillis())) {
    return InventoryError::kExpired;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  game::quest::QuestActItemDelta taken{};
  if (!take.keep) {
    const int32_t count = game::item::SlotNumber(slot->item);
    builder.RemoveAt(take.tab, take.position, base.item_id, count);
    taken = {.item_id = base.item_id, .count = -count};
  }
  return FinishExchange(builder, items, taken, 0, show_effect, {});
}

std::optional<game::inventory::InventoryError> UserInventory::FinishExchange(
    game::inventory::PlanBuilder& builder,
    const std::span<const ItemDelta> items,
    const game::quest::QuestActItemDelta taken, const int64_t money,
    const bool show_effect, const ExchangePoints points) {
  const CharacterStat& stat = user_.character_data().character_stat();
  if ((money < 0 && money < -stat.money) ||
      (money > 0 && stat.money > game::constants::kMaxMoney - money)) {
    return game::inventory::InventoryError::kInvalidCount;
  }
  std::array<game::quest::QuestActItemDelta, game::inventory::kMaxPlanRequests>
      shown{};
  size_t shown_count = 0;
  if (taken.count != 0) {
    shown[shown_count++] = taken;
  }
  for (const ItemDelta& item : items) {
    builder.Adjust(item);
    if (item.count != 0 && shown_count < shown.size()) {
      shown[shown_count++] = {.item_id = item.item_id, .count = item.count};
    }
  }
  const std::array charges = {
      db::CashCharge{.currency = db::CashCurrency::kMaplePoint,
                     .amount = points.maple_point,
                     .source = {}},
      db::CashCharge{.currency = db::CashCurrency::kVotePoint,
                     .amount = points.vote_point,
                     .source = {}},
      db::CashCharge{.currency = db::CashCurrency::kDonationPoint,
                     .amount = points.donation_point,
                     .source = {},
                     .world_id = user_.character_data().world_id()},
      db::CashCharge{.currency = db::CashCurrency::kNxCredit,
                     .amount = points.nx_credit,
                     .source = {}}};
  const auto required = static_cast<size_t>(
      std::ranges::count_if(charges, [&](const db::CashCharge& charge) {
        return charge.amount != 0 &&
               !user_.account().CanAppendCharge(charge.currency,
                                                charge.world_id, charge.amount);
      }));
  const size_t available = available_item_sns();
  if (available < required) {
    return game::inventory::InventoryError::kServerBusy;
  }
  const auto change = builder.Finish(available - required);
  if (!change) {
    return change.error();
  }
  if (!ApplyPointCharges(charges)) {
    return game::inventory::InventoryError::kInvalidCount;
  }
  if (!change->empty()) {
    ApplyInventoryChange(*change, false);
  }
  if (money != 0 && !IncMoney(money, show_effect)) {
    util::LogError("[Inventory] {} money change {} failed after items",
                   user_.character_id(), money);
  }
  if (show_effect && shown_count > 0) {
    SendItemEffect(std::span(shown).first(shown_count));
  }
  return std::nullopt;
}

bool UserInventory::ApplyPointCharges(
    const std::span<const db::CashCharge> charges) {
  account::Account& account = user_.mutable_account();
  size_t required = 0;
  for (const db::CashCharge& charge : charges) {
    if (charge.amount == 0) {
      continue;
    }
    const int64_t next =
        int64_t{db::BalanceOf(account.cash_balance(), charge.currency,
                              charge.world_id)} +
        charge.amount;
    if (next < 0 || next > std::numeric_limits<int32_t>::max()) {
      return false;
    }
    if (!account.CanAppendCharge(charge.currency, charge.world_id,
                                 charge.amount)) {
      ++required;
    }
  }
  if (required != 0 && available_item_sns() < required) {
    return false;
  }
  for (const db::CashCharge& charge : charges) {
    if (charge.amount != 0) {
      const int64_t id = account.CanAppendCharge(charge.currency,
                                                 charge.world_id, charge.amount)
                             ? 0
                             : item_sn_allocator_->Take();
      account.AddPoints(charge.currency, charge.world_id, charge.amount, id);
      user_.MarkDirty();
      if (charge.currency == db::CashCurrency::kMaplePoint) {
        user_.socket().SendPacket(
            net::packets::wvs_context::SetMaplePoint(account.maple_point()));
      }
    }
  }
  return true;
}

bool UserInventory::TransferDonationPoints(const uint8_t destination,
                                           const int32_t amount) {
  const uint8_t current = user_.character_data().world_id();
  if (amount <= 0 || destination == current ||
      !user_.account().has_character_in_world(destination)) {
    return false;
  }
  const std::array charges = {
      db::CashCharge{.currency = db::CashCurrency::kDonationPoint,
                     .amount = -amount,
                     .source = {},
                     .world_id = current},
      db::CashCharge{.currency = db::CashCurrency::kDonationPoint,
                     .amount = amount,
                     .source = {},
                     .world_id = destination}};
  return ApplyPointCharges(charges);
}

void UserInventory::SendItemEffect(
    const std::span<const game::quest::QuestActItemDelta> items) {
  std::array<net::packets::user::QuestEffectItem,
             game::inventory::kMaxPlanRequests * 2>
      lines{};
  const size_t count = std::min(items.size(), lines.size());
  for (size_t i = 0; i < count; ++i) {
    lines[i] = {.item_id = items[i].item_id, .count = items[i].count};
  }
  if (count > 0) {
    user_.socket().SendPacket(net::packets::user::UserEffectLocalQuest(
        std::span(lines).first(count)));
  }
}

namespace {

using game::inventory::InventoryOperationType;

constexpr int64_t kGeneralItemExpiryRecheckMillis = util::kMillisPerMinute;
constexpr std::array kGeneralItemExpiryTabs = {
    InventoryType::kEquip, InventoryType::kConsume, InventoryType::kInstall,
    InventoryType::kEtc};

bool IsGeneralItemExpiryPosition(const InventoryType tab,
                                 const game::inventory::Inventory& inventory,
                                 const int16_t position) {
  if (position < 0) {
    return tab == InventoryType::kEquip;
  }
  if (position >= 1 && std::cmp_less_equal(position, inventory.slot_count())) {
    return true;
  }
  return game::inventory::IsBagPosition(position) &&
         game::inventory::BagIndexOf(position) <
             game::inventory::GetMaxBagIndex(tab) &&
         game::inventory::BagSlotOf(position) < game::inventory::kBagSlotCount;
}

}  // namespace

bool UserInventory::ReplaceEquip(const int16_t equip_position,
                                 const game::item::ItemSlotEquip& updated) {
  const auto target = user_.item_upgrade().FindUpgradeTarget(equip_position);
  if (!target || target->equip.sn != updated.sn ||
      target->equip.base.item_id != updated.base.item_id) {
    return false;
  }
  user_.item_upgrade().ApplyEquipUpgrade({}, equip_position, &updated, false);
  return true;
}

bool UserInventory::WearNewEquip(const int32_t item_id) {
  using game::inventory::InventoryOperationType;
  const int16_t part = std::to_underlying(game::character::GetBodyPartFromItem(
      item_id, static_cast<game::character::Gender>(
                   user_.character_data().character_stat().gender)));
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const wz::ItemTemplate* source = items.GetItem(item_id);
  const wz::EquipItem* equip =
      source != nullptr ? items.GetEquipItem(*source) : nullptr;
  if (part <= 0 || equip == nullptr || equip->cash ||
      available_item_sns() == 0) {
    return false;
  }
  const auto position = static_cast<int16_t>(-part);
  game::inventory::InventoryChange change;
  if (const game::inventory::InventoryItem* worn =
          user_.character_data()
              .inventory(InventoryType::kEquip)
              .Find(position)) {
    if (!change.Push({.type = InventoryOperationType::kRemove,
                      .tab = InventoryType::kEquip,
                      .position = position,
                      .item_id = game::item::Base(worn->item).item_id})) {
      return false;
    }
    if (user_.character_data().ex().memorial_cube_equip_position == position &&
        user_.character_data().GetItem(
            InventoryType::kHeld, game::inventory::kMemorialCubeItemPosition) !=
            nullptr) {
      user_.item_upgrade().ClearMemorialCube(true);
    }
  }
  if (!change.Push({.type = InventoryOperationType::kAdd,
                    .tab = InventoryType::kEquip,
                    .position = position,
                    .value = 1,
                    .item_id = item_id})) {
    return false;
  }
  ApplyInventoryChange(change, false);
  if (game::inventory::IsVisibleEquipPosition(position) &&
      user_.field() != nullptr) {
    user_.look().BroadcastAvatarModified();
  }
  util::LogInfo("[Item] {} wears new equip {} at {}", user_.character_id(),
                item_id, position);
  return true;
}

void UserInventory::ExpireGeneralItems(const int64_t now_unix_millis) {
  if (now_unix_millis < next_general_item_expiry_check_) {
    return;
  }
  int64_t next_check = now_unix_millis + kGeneralItemExpiryRecheckMillis;
  game::inventory::InventoryChange expired;
  std::array<int32_t, game::inventory::kMaxInventoryOperations> expired_ids{};
  size_t expired_id_count = 0;
  bool memorial_cube_equip_expired = false;
  const game::character::CharacterData& character = user_.character_data();
  for (const InventoryType tab : kGeneralItemExpiryTabs) {
    const game::inventory::Inventory& inventory = character.inventory(tab);
    inventory.ForEachItem([&](const game::inventory::InventoryItem& slot) {
      const game::item::ItemSlotBase& base = game::item::Base(slot.item);
      if (base.date_expire == 0 ||
          !IsGeneralItemExpiryPosition(tab, inventory, slot.position)) {
        return;
      }
      if (!game::item::IsExpiredGeneralItem(slot.item, now_unix_millis)) {
        if (base.date_expire > now_unix_millis) {
          next_check = std::min(next_check, base.date_expire);
        }
        return;
      }
      if (inventory.held(slot.position) != 0 ||
          game::item::IsOpenBagWithItems(slot.item, character)) {
        return;
      }
      if (!expired.Push({.type = game::inventory::IsBagPosition(slot.position)
                                     ? InventoryOperationType::kBagRemove
                                     : InventoryOperationType::kRemove,
                         .tab = tab,
                         .position = slot.position,
                         .item_id = base.item_id})) {
        next_check = now_unix_millis;
        return;
      }
      memorial_cube_equip_expired |=
          tab == InventoryType::kEquip &&
          character.ex().memorial_cube_equip_position == slot.position;
      if (!std::ranges::contains(std::span(expired_ids).first(expired_id_count),
                                 base.item_id)) {
        expired_ids[expired_id_count++] = base.item_id;
      }
    });
  }
  next_general_item_expiry_check_ = next_check;
  if (expired.empty()) {
    return;
  }
  if (memorial_cube_equip_expired &&
      character.GetItem(InventoryType::kHeld,
                        game::inventory::kMemorialCubeItemPosition) !=
          nullptr) {
    user_.item_upgrade().ClearMemorialCube(true);
  }
  ApplyInventoryChange(expired, false);
  user_.socket().SendPacket(net::packets::message::GeneralItemExpire(
      std::span(expired_ids).first(expired_id_count)));
  const bool look_changed = std::ranges::any_of(
      expired.operations(),
      [](const game::inventory::InventoryOperation& operation) {
        return operation.tab == InventoryType::kEquip &&
               game::inventory::IsVisibleEquipPosition(operation.position);
      });
  if (look_changed && user_.field() != nullptr) {
    user_.look().BroadcastAvatarModified();
  }
  util::LogInfo("[Item] {} lost {} expired item slots", user_.character_id(),
                expired.operations().size());
}

UserInventory::UserInventory(User& user) : user_(user) {}

}  // namespace lonems::user
