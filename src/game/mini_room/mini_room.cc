#include "game/mini_room/mini_room.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

#include "game/character/character_data.h"
#include "game/constants/mini_room_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "user/user.h"
#include "util/numeric.h"

namespace lonems::game::mini_room {

namespace {

constexpr int64_t kTaxDivisor = 10'000;

}  // namespace

[[nodiscard]] std::string_view NameOf(const user::User& user) {
  return user.character_data().character_stat().character_name;
}

std::optional<uint8_t> MiniRoom::SlotOf(const uint32_t character_id) const {
  if (character_id == 0) {
    return std::nullopt;
  }
  for (uint8_t slot = 0; slot < max_users_; ++slot) {
    if (users_[slot] == character_id) {
      return slot;
    }
  }
  return std::nullopt;
}

std::optional<uint8_t> MiniRoom::FreeSlot(const uint8_t first) const {
  for (uint8_t slot = first; slot < max_users_; ++slot) {
    if (users_[slot] == 0) {
      return slot;
    }
  }
  return std::nullopt;
}

MiniGameRoom* MiniRoom::mini_game() {
  if (auto* game = omok_room()) {
    return game;
  }
  return memory_game();
}

const MiniGameRoom* MiniRoom::mini_game() const {
  if (const auto* game = omok_room()) {
    return game;
  }
  return std::get_if<MemoryGameRoom>(&detail_);
}

bool MiniRoom::open() const {
  if (const MiniGameRoom* game = mini_game()) {
    return game->open();
  }
  if (const PersonalShop* shop = personal_shop()) {
    return shop->open;
  }
  if (const EntrustedShop* shop = entrusted_shop()) {
    return shop->state == EntrustedShopState::kOpen;
  }
  return false;
}

bool MiniRoom::game_on() const {
  const MiniGameRoom* game = mini_game();
  return game != nullptr && game->game_on();
}

uint8_t MiniRoom::user_count() const {
  return static_cast<uint8_t>(std::ranges::count_if(
      users(), [](const uint32_t id) { return id != 0; }));
}

int64_t GetPersonalShopTax(const int64_t total) {
  size_t tier = 0;
  while (tier < constants::kShopTaxThresholds.size() &&
         total >= constants::kShopTaxThresholds[tier]) {
    ++tier;
  }
  return total * constants::kShopTaxPerTenThousand[tier] / kTaxDivisor;
}

int64_t AfterTradeFee(const int64_t money) {
  return money - (money * constants::kTradeFeePercent / util::kPercent);
}

bool IsOfferIntact(const character::CharacterData& character,
                   const HeldOffer& offer, const int64_t now) {
  const inventory::InventoryItem* slot =
      character.inventory(offer.tab).Find(offer.position);
  if (slot == nullptr || slot->sn != offer.sn ||
      item::Base(slot->item).item_id != offer.item_id) {
    return false;
  }
  const int64_t expire = item::Base(slot->item).date_expire;
  if (expire != 0 && expire <= now) {
    return false;
  }
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  return offer.count > 0 && offer.count <= number;
}

std::optional<item::ItemSlot> OfferedItem(
    const character::CharacterData& character, const HeldOffer& offer,
    const int32_t count) {
  const inventory::InventoryItem* slot =
      character.inventory(offer.tab).Find(offer.position);
  if (slot == nullptr || slot->sn != offer.sn) {
    return std::nullopt;
  }
  if (const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item)) {
    item::ItemSlotBundle shown = *bundle;
    shown.number = static_cast<uint16_t>(count);
    return shown;
  }
  return slot->item;
}

int64_t GetStoreBankDays(const int64_t closed_at, const int64_t now) {
  if (closed_at <= 0 || now <= closed_at) {
    return 0;
  }
  return (now - closed_at) / constants::kMillisPerDay;
}

int64_t GetStoreBankFee(const int64_t worth, const int64_t closed_at,
                        const int64_t now) {
  const int64_t days =
      GetStoreBankDays(closed_at, now) - constants::kStoreBankFreeDays;
  if (days <= 0 || worth <= 0) {
    return 0;
  }
  const int64_t percent = std::min(days * constants::kStoreBankFeePercentPerDay,
                                   constants::kStoreBankMaxFeePercent);
  return worth / util::kPercent * percent;
}

}  // namespace lonems::game::mini_room
