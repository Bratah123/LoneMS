#include "game/item/lottery_item.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/instance/the_seed_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_growth.h"
#include "game/item/item_mixer.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_use.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::item {

namespace {

using inventory::InventoryType;

// CUISpecialLotteryDlg::StartLotteryItemAnimation 0x1287B50 disables Cancel
constexpr bool kLotteryIrrevocable = false;
constexpr size_t kMaxLotteryShownItems = 64;
// Item.wz Consume/0271.img holds the cubes
constexpr int32_t kLotteryCubeBundle = 271;
constexpr int32_t kLotteryBundleDivisor = 10000;
constexpr int32_t kBrokenBoxPieceItemId = 2432468;

constexpr std::string_view kLotteryNoRoomLine =
    "Make room in your inventory before you open the box.";
constexpr std::string_view kLotteryFailedLine =
    "The box could not be opened. Please try again.";

void SendLotteryChatLine(user::User& user, const std::string_view text) {
  user.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

void RefuseLottery(user::User& user, const LotteryItemUseRequest& request,
                   const std::string_view reason,
                   const std::string_view line = {}) {
  util::LogDebug("[Lottery] {} box {} at {} ({}, {}) refused: {}",
                 user.character_id(), request.item_id, request.position,
                 request.from_dialog, request.start, reason);
  if (!line.empty()) {
    SendLotteryChatLine(user, line);
  }
  user.inventory().ApplyInventoryChange({}, true);
}

[[nodiscard]] std::optional<InventoryType> LotteryTab(const int32_t item_id) {
  const std::optional<InventoryType> tab = GetInventoryType(item_id);
  if (!tab || *tab == InventoryType::kEquip || *tab == InventoryType::kCash) {
    return std::nullopt;
  }
  return tab;
}

[[nodiscard]] bool HoldsLotteryItem(const user::User& user,
                                    const InventoryType tab,
                                    const int16_t position,
                                    const int32_t item_id) {
  const ItemSlot* slot = user.character_data().GetItem(tab, position);
  return slot != nullptr && Base(*slot).item_id == item_id;
}

// The window takes all its art from info/path
[[nodiscard]] bool HasLotteryWindow(const int32_t item_id) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  return item != nullptr && !item->path().empty();
}

[[nodiscard]] std::expected<inventory::InventoryChange,
                            inventory::InventoryError>
PlanLotteryPrize(const user::User& user, const InventoryType tab,
                 const int16_t position, const int32_t box_id,
                 const int32_t prize_id, const int32_t count) {
  inventory::PlanBuilder builder(user.character_data());
  builder.RemoveAt(tab, position, box_id, 1);
  builder.Add(prize_id, count, 0);
  return builder.Finish(user.inventory().available_item_sns());
}

// The client checks no slot, so every row's prize must fit before the window
[[nodiscard]] bool FitsEveryLotteryPrize(
    const user::User& user, const std::span<const LotteryEntry> entries,
    const InventoryType tab, const int16_t position, const int32_t box_id) {
  return std::ranges::all_of(entries, [&](const LotteryEntry& entry) {
    return PlanLotteryPrize(user, tab, position, box_id, entry.item_id,
                            entry.count)
        .has_value();
  });
}

size_t CollectShownLotteryItems(
    const std::span<const LotteryEntry> entries,
    std::array<int32_t, kMaxLotteryShownItems>& shown) {
  size_t count = 0;
  for (const LotteryEntry& entry : entries) {
    for (int32_t id = entry.item_id; id <= entry.last_item_id; ++id) {
      if (count == shown.size()) {
        return count;
      }
      shown.at(count++) = id;
    }
  }
  return count;
}

[[nodiscard]] const LotteryEntry* RollLotteryEntry(
    const std::span<const LotteryEntry> entries, util::Rng& rng) {
  int64_t total = 0;
  for (const LotteryEntry& entry : entries) {
    total += entry.weight;
  }
  if (total <= 0 || total > std::numeric_limits<int32_t>::max()) {
    return nullptr;
  }
  int32_t roll = rng.NextInt(0, static_cast<int32_t>(total) - 1);
  for (const LotteryEntry& entry : entries) {
    if (roll < entry.weight) {
      return &entry;
    }
    roll -= entry.weight;
  }
  return nullptr;
}

[[nodiscard]] int32_t RollLotteryLevel(const LotteryEntry& entry,
                                       util::Rng& rng) {
  const std::span<const int32_t> weights =
      std::span(entry.level_weights).first(entry.level_count);
  int64_t total = 0;
  for (const int32_t weight : weights) {
    total += weight;
  }
  if (total <= 0) {
    return 1;
  }
  int64_t pick = rng.NextInt(0, static_cast<int32_t>(total - 1));
  for (size_t index = 0; index < weights.size(); ++index) {
    pick -= weights[index];
    if (pick < 0) {
      return static_cast<int32_t>(index) + 1;
    }
  }
  return static_cast<int32_t>(weights.size());
}

struct LotteryPrize {
  int32_t item_id = 0;
  int32_t count = 0;
  // A fix-level equip's skill level, 0 for no level roll
  int32_t level = 0;
};

[[nodiscard]] std::optional<LotteryPrize> RollLotteryPrize(
    const std::span<const LotteryEntry> entries, util::Rng& rng) {
  const LotteryEntry* entry = RollLotteryEntry(entries, rng);
  if (entry == nullptr) {
    return std::nullopt;
  }
  return LotteryPrize{
      .item_id = rng.NextInt(entry->item_id, entry->last_item_id),
      .count = entry->count,
      .level = entry->level_count > 0 ? RollLotteryLevel(*entry, rng) : 0};
}

[[nodiscard]] LotteryUiResultTier GetLotteryUiResultTier(
    const int32_t item_id) {
  if (GetInventoryType(item_id) == InventoryType::kEquip) {
    return LotteryUiResultTier::kTop;
  }
  if (item_id / kLotteryBundleDivisor == kLotteryCubeBundle ||
      item_id == kBrokenBoxPieceItemId) {
    return LotteryUiResultTier::kRare;
  }
  return LotteryUiResultTier::kCommon;
}

// One LP 42 takes the box and adds the prize with no type 5 op, then effect 52
void OpenLotteryPrize(user::User& user, const PendingLottery& pending,
                      const LotteryItemUseRequest& request,
                      const InventoryType tab) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    RefuseLottery(user, request, "no field", kLotteryFailedLine);
    return;
  }
  util::Rng& rng = *field->rng();
  const std::optional<LotteryPrize> prize =
      RollLotteryPrize(pending.entries, rng);
  if (!prize) {
    RefuseLottery(user, request, "the table rolled nothing",
                  kLotteryFailedLine);
    return;
  }
  const auto change =
      PlanLotteryPrize(user, tab, request.position, request.item_id,
                       prize->item_id, prize->count);
  if (!change) {
    const bool full =
        change.error() == inventory::InventoryError::kInventoryFull;
    RefuseLottery(user, request,
                  std::format("prize {} does not fit ({})", prize->item_id,
                              std::to_underlying(change.error())),
                  full ? kLotteryNoRoomLine : kLotteryFailedLine);
    return;
  }
  if (prize->level > 0) {
    ItemGrant grant;
    grant.item_id = prize->item_id;
    grant.count = prize->count;
    std::expected<ItemSlot, ItemCreateError> ring =
        CreateItem(grant, util::NowUnixMillis(), rng);
    auto* equip = ring ? std::get_if<ItemSlotEquip>(&*ring) : nullptr;
    if (equip == nullptr) {
      RefuseLottery(user, request,
                    std::format("ring {} cannot be made", prize->item_id),
                    kLotteryFailedLine);
      return;
    }
    equip->item.level = static_cast<uint8_t>(
        std::min(prize->level, std::max(GetMaxLevel(*equip), 1)));
    user.inventory().ApplyInventoryChange(*change, true, &*ring);
  } else {
    user.inventory().ApplyInventoryChange(*change, true);
  }
  user.socket().SendPacket(net::packets::user::UserEffectLocalLotteryUiResult(
      std::to_underlying(GetLotteryUiResultTier(prize->item_id)),
      prize->item_id, prize->count));
  util::LogInfo("[Lottery] {} opened box {}: {} x{} level {}",
                user.character_id(), request.item_id, prize->item_id,
                prize->count, prize->level);
}

}  // namespace

bool OnLotteryItemUseRequest(user::User& user,
                             const LotteryItemUseRequest& request) {
  if (request.from_dialog && request.start) {
    RefuseLottery(user, request, "the OK press only starts the gauge");
    return false;
  }
  const std::optional<PendingLottery> pending =
      user.item_use().take_pending_lottery();
  const std::optional<InventoryType> tab = LotteryTab(request.item_id);
  if (!tab || request.position <= 0 ||
      !HoldsLotteryItem(user, *tab, request.position, request.item_id)) {
    RefuseLottery(user, request, "no such item at the position");
    return false;
  }
  if (user.dead()) {
    RefuseLottery(user, request, "dead");
    return false;
  }
  if (!request.from_dialog) {
    if (request.start) {
      RefuseLottery(user, request, "no client sends this form");
      return false;
    }
    if (IsMixerBook(request.item_id) || request.item_id == kMysteryRecipe) {
      user.item_use().OpenLotteryBook(request.position, request.item_id);
      return false;
    }
    if (!HasLotteryWindow(request.item_id)) {
      RefuseLottery(user, request, "no window in info/path");
      return false;
    }
    return true;
  }
  if (!pending || pending->position != request.position ||
      pending->item_id != request.item_id) {
    RefuseLottery(user, request, "no window was opened for it");
    return false;
  }
  OpenLotteryPrize(user, *pending, request, *tab);
  return false;
}

bool OpenLotteryWindow(user::User& user, const int16_t position,
                       const int32_t item_id,
                       std::vector<LotteryEntry> entries) {
  const std::optional<InventoryType> tab = LotteryTab(item_id);
  if (!tab || !HasLotteryWindow(item_id) ||
      !HoldsLotteryItem(user, *tab, position, item_id) || entries.empty()) {
    SendLotteryChatLine(user, kLotteryFailedLine);
    return false;
  }
  if (!FitsEveryLotteryPrize(user, entries, *tab, position, item_id)) {
    SendLotteryChatLine(user, kLotteryNoRoomLine);
    return false;
  }
  std::array<int32_t, kMaxLotteryShownItems> shown{};
  const size_t count = CollectShownLotteryItems(entries, shown);
  user.socket().SendPacket(net::packets::user::UserDoLotteryUI(
      position, item_id, kLotteryIrrevocable, std::span(shown).first(count)));
  user.item_use().set_pending_lottery(PendingLottery{
      .position = position, .item_id = item_id, .entries = std::move(entries)});
  user.inventory().ApplyInventoryChange({}, true);
  return true;
}

void FinishLotteryWindow(user::User& user,
                         const LotteryItemUseRequest& request) {
  const std::optional<PendingLottery>& pending =
      user.item_use().pending_lottery();
  if (pending && pending->position == request.position &&
      pending->item_id == request.item_id) {
    return;
  }
  RefuseLottery(user, request, "its script opened no window");
}

void RefuseLotteryItemUse(user::User& user) {
  util::LogDebug("[Lottery] {} CP 263 truncated", user.character_id());
  user.item_use().set_pending_lottery(std::nullopt);
  user.inventory().ApplyInventoryChange({}, true);
}

int32_t RingBoxItemOfRank(const int32_t rank) {
  const auto& boxes = constants::kTheSeedRingBoxes;
  if (rank < 1 || std::cmp_greater(rank, boxes.size())) {
    return 0;
  }
  return boxes.at(boxes.size() - static_cast<size_t>(rank));
}

std::optional<std::string> GiveRingBox(user::User& user,
                                       const int32_t item_id) {
  if (item_id <= 0 || wz::ItemInfo::Get().GetItem(item_id) == nullptr) {
    return std::format("Item {} does not exist.", item_id);
  }
  const user::ItemDelta box{.item_id = item_id, .count = 1, .date_expire = 0};
  if (user.inventory().ExchangeItems(std::span(&box, 1), 0, true)) {
    return std::string("Make room in your Use inventory first.");
  }
  return std::nullopt;
}

int32_t TowerBoostLevel(const user::User& user) {
  return skill::GetEquipmentSkillLevel(
      user.character_data(),
      std::to_underlying(skill::SkillId::kCommonTowerBoostRing));
}

int64_t ApplyTowerBoost(const user::User& user, const int64_t points) {
  const int32_t level = TowerBoostLevel(user);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(
      std::to_underlying(skill::SkillId::kCommonTowerBoostRing));
  if (level <= 0 || skill == nullptr) {
    return points;
  }
  return points + (points * skill->GetLevelData(level).x() / util::kPercent);
}

}  // namespace lonems::game::item
