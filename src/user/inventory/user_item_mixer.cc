#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/field/field.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_mixer.h"
#include "game/item/item_use.h"
#include "game/item/lottery_item.h"
#include "game/shop/shop.h"
#include "net/packets/user/item_upgrade_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_use.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"

namespace lonems::user {
namespace {

using game::inventory::InventoryType;
using game::item::MixerResult;
using game::item::MixerSlot;
using game::item::MixerType;
constexpr UserActivities kMixerBlockers{UserActivity::kShop,
                                        UserActivity::kTrunk};
constexpr std::array kSpectralBooks{game::item::kWeaponSpectralScrollBook,
                                    game::item::kArmorSpectralScrollBook,
                                    game::item::kAccessorySpectralScrollBook};
constexpr std::array kMasteryBooks{game::item::kMysteryMasteryBook};
// The Jewel Recipe Synergizer's String.wz desc names these three scrolls
constexpr std::array kJewelCraftScrolls{2049144, 2049145, 2049146};
// A Jewel's id / 100 % 10 is its String.wz rank, 0 S, 1 A, 2 B and 3 C
constexpr int32_t kLowestMixedJewelRank = 1;
constexpr std::array kSpectralWeaponScrolls{
    2043001, 2043101, 2043201, 2043301, 2043701, 2043801, 2044001, 2044101,
    2044201, 2044301, 2044401, 2044501, 2044601, 2044701, 2044801, 2044901};
constexpr std::array kSpectralArmorScrolls{2040001, 2040401, 2040501, 2040601,
                                           2040701, 2040801, 2040901, 2041001};
constexpr std::array kSpectralAccessoryScrolls{2040101, 2040201, 2040301,
                                               2041301, 2041101, 2041304};

const game::inventory::InventoryItem* MixerItemAt(const User& user,
                                                  const MixerSlot slot,
                                                  const int64_t now) {
  if (slot.tab != InventoryType::kConsume && slot.tab != InventoryType::kEtc &&
      slot.tab != InventoryType::kCash) {
    return nullptr;
  }
  const auto& inventory = user.character_data().inventory(slot.tab);
  if (slot.position <= 0 ||
      std::cmp_greater(slot.position, inventory.slot_count()) ||
      inventory.held(slot.position) != 0) {
    return nullptr;
  }
  const auto* row = inventory.Find(slot.position);
  const auto* bundle =
      row == nullptr ? nullptr
                     : std::get_if<game::item::ItemSlotBundle>(&row->item);
  if (bundle == nullptr || bundle->number == 0 || bundle->base.IsExpired(now) ||
      (bundle->attribute & game::item::kProtectedAttribute) != 0) {
    return nullptr;
  }
  return row;
}

// CItemInfo::GetMixerType 0x9611C0
std::optional<MixerType> GetMixerType(const int32_t machine_id) {
  const auto* machine = wz::ItemInfo::Get().GetItem(machine_id);
  if (machine == nullptr || !game::item::IsSynergyMachineItem(machine_id)) {
    return std::nullopt;
  }
  if (!machine->info_ints().Has(wz::ItemInfoInt::kType)) {
    return MixerType::kMasteryBook;
  }
  switch (const auto type = static_cast<MixerType>(machine->type_())) {
    case MixerType::kMasteryBook:
    case MixerType::kJewelRecipe:
    case MixerType::kScroll:
    case MixerType::kJewel:
      return type;
  }
  return std::nullopt;
}

// CUIItemMixer::CanPutItemIntoSlot 0x101FB50
bool IsMixerIngredient(const MixerType type, const int32_t item_id,
                       const game::shop::ShopInfo& shops) {
  switch (type) {
    case MixerType::kMasteryBook: {
      const auto* item = wz::ItemInfo::Get().GetItem(item_id);
      return game::item::IsMasteryBookItem(item_id) && item != nullptr &&
             !item->property()["reward"].valid();
    }
    case MixerType::kJewelRecipe:
      return game::item::IsJewelRecipeMixerItem(item_id) &&
             !shops.SellsItem(item_id);
    case MixerType::kScroll:
      return game::item::IsScrollMixerItem(item_id);
    case MixerType::kJewel:
      return game::item::IsJewelMixerItem(item_id);
  }
  return false;
}

std::span<const int32_t> MixerJewelPrizes() {
  static const std::vector<int32_t> prizes = [] {
    std::vector<int32_t> ids;
    for (const wz::ItemTemplate& item : wz::ItemInfo::Get().items()) {
      const int32_t id = item.item_id();
      if (game::item::IsJewelMixerItem(id) &&
          id / 100 % 10 <= kLowestMixedJewelRank) {
        ids.push_back(id);
      }
    }
    return ids;
  }();
  return prizes;
}

std::span<const int32_t> MixerPrizes(const MixerType type) {
  switch (type) {
    case MixerType::kMasteryBook:
      return kMasteryBooks;
    case MixerType::kJewelRecipe:
      return kJewelCraftScrolls;
    case MixerType::kScroll:
      return kSpectralBooks;
    case MixerType::kJewel:
      return MixerJewelPrizes();
  }
  return {};
}

int32_t PickMixerPrize(const std::span<const int32_t> prizes, util::Rng& rng) {
  return prizes[static_cast<size_t>(
      rng.NextInt(0, static_cast<int32_t>(prizes.size()) - 1))];
}

int32_t RollLotteryBook(const int32_t item_id, util::Rng& rng) {
  switch (item_id) {
    case game::item::kMysteryRecipe:
    case game::item::kMysteryMasteryBook: {
      const auto* reward = game::item::RollItemReward(
          wz::ItemInfo::Get().GetItemRewards(item_id), rng);
      return reward == nullptr ? 0 : reward->item_id;
    }
    case game::item::kWeaponSpectralScrollBook:
      return PickMixerPrize(kSpectralWeaponScrolls, rng);
    case game::item::kArmorSpectralScrollBook:
      return PickMixerPrize(kSpectralArmorScrolls, rng);
    case game::item::kAccessorySpectralScrollBook:
      return PickMixerPrize(kSpectralAccessoryScrolls, rng);
    default:
      return 0;
  }
}

}  // namespace

void UserItemUse::OnMixerRequest(const game::item::MixerRequest& request,
                                 const game::shop::ShopInfo& shops) {
  const auto previous = std::exchange(mixer_selection_, std::nullopt);
  const auto reply = [&](const MixerResult result, const int32_t item_id) {
    user_.socket().SendPacket(net::packets::user::UserMixerResult(
        user_.character_id(), result, item_id));
  };
  const bool checking = request.action == game::item::MixerAction::kCheck;
  if ((!checking && request.action != game::item::MixerAction::kMix) ||
      user_.dead() || user_.Busy(kMixerBlockers) || user_.field() == nullptr ||
      user_.field()->rng() == nullptr ||
      !std::in_range<int16_t>(request.machine_position)) {
    reply(MixerResult::kCannotMix, 0);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  MixerSelection selection{};
  selection.slots = {
      MixerSlot{.tab = InventoryType::kConsume,
                .position = static_cast<int16_t>(request.machine_position)},
      request.ingredients.front(), request.ingredients.back()};
  std::array<int32_t, 3> ids{};
  std::optional<MixerType> type;
  for (size_t i = 0; i < selection.slots.size(); ++i) {
    const auto* row = MixerItemAt(user_, selection.slots.at(i), now);
    if (row == nullptr) {
      reply(MixerResult::kCannotMix, 0);
      return;
    }
    selection.serials.at(i) = row->sn;
    const int32_t id = game::item::Base(row->item).item_id;
    ids.at(i) = id;
    if (i == 0) {
      type = GetMixerType(id);
    }
    if (!type || (i != 0 && !IsMixerIngredient(*type, id, shops))) {
      reply(MixerResult::kInvalidItem, id);
      return;
    }
  }
  if (!checking && previous != selection) {
    reply(MixerResult::kCannotMix, ids.front());
    return;
  }
  const auto plan = [&](const int32_t output) {
    game::inventory::PlanBuilder builder(user_.character_data());
    for (size_t i = 0; i < selection.slots.size(); ++i) {
      const auto& slot = selection.slots.at(i);
      builder.RemoveAt(slot.tab, slot.position, ids.at(i), 1);
    }
    builder.Add(output, 1, 0);
    return builder.Finish(user_.inventory().available_item_sns());
  };
  const std::span<const int32_t> prizes =
      type ? MixerPrizes(*type) : std::span<const int32_t>{};
  if (prizes.empty()) {
    reply(MixerResult::kCannotMix, ids.front());
    return;
  }
  for (const int32_t prize : prizes) {
    if (const auto change = plan(prize); !change) {
      reply(change.error() == game::inventory::InventoryError::kInventoryFull
                ? MixerResult::kInventoryFull
                : MixerResult::kCannotMix,
            prize);
      return;
    }
  }
  if (checking) {
    mixer_selection_ = selection;
    reply(MixerResult::kReady, ids.front());
    return;
  }
  const int32_t prize = PickMixerPrize(prizes, *user_.field()->rng());
  const auto change = plan(prize);
  if (!change) {
    reply(MixerResult::kCannotMix, prize);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  user_.field()->user_pool().Broadcast(net::packets::user::UserMixerResult(
      user_.character_id(), MixerResult::kComplete, prize));
}

void UserItemUse::OpenLotteryBook(const int16_t position,
                                  const int32_t item_id) {
  const auto refuse = [&](const std::string_view text) {
    user_.inventory().ApplyInventoryChange({}, true);
    user_.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem, text));
  };
  const auto* book =
      MixerItemAt(user_, {.tab = InventoryType::kConsume, .position = position},
                  util::NowUnixMillis());
  if (book == nullptr || game::item::Base(book->item).item_id != item_id ||
      user_.field() == nullptr || user_.field()->rng() == nullptr ||
      user_.dead() || user_.Busy(kMixerBlockers)) {
    refuse("You cannot open this book right now.");
    return;
  }
  const auto& data = user_.character_data();
  if (game::item::SlotNumber(book->item) > 1 &&
      game::inventory::GetEmptySlotCount(
          data.inventory(InventoryType::kConsume)) == 0) {
    refuse("Please make room in your Use inventory first.");
    return;
  }
  const int32_t prize = RollLotteryBook(item_id, *user_.field()->rng());
  game::inventory::PlanBuilder builder(data);
  builder.RemoveAt(InventoryType::kConsume, position, item_id, 1);
  builder.Add(prize, 1, 0);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse("The book could not be opened. Please try again.");
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalLotteryUse(item_id, {}));
}

}  // namespace lonems::user
