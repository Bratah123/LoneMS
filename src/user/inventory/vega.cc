#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/constants/item/enchant_constants.h"
#include "game/field/field.h"
#include "game/item/equipment_enchant.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/world_id.h"
#include "wz/item_info.h"

namespace lonems::user {
namespace {

constexpr int32_t kAdvancedEquipEnhancement = 2049300;
constexpr int32_t kEquipEnhancement = 2049301;
constexpr std::array<int32_t, 10> kHighStarMeso = {
    10'000'000, 12'000'000, 15'000'000, 19'600'000, 23'200'000,
    26'900'000, 31'500'000, 36'200'000, 40'900'000, 46'000'000};
constexpr std::array<int32_t, 10> kHighStarSuccess = {30, 30, 30, 30, 30,
                                                      30, 30, 10, 10, 5};
constexpr std::array<int32_t, 10> kHighStarDestroy = {2, 2, 3, 3,  3,
                                                      3, 7, 7, 20, 25};

uint8_t VegaStarLimit(const game::item::UpgradeTarget& target,
                      const uint8_t world_id) {
  const int32_t level =
      game::item::GetUpgradeReqLevel(target.equip, target.equip_item);
  if (target.equip_item.superior_eqp() != 0 || level < 148) {
    return game::item::GetHyperUpgradeCapacity(target.equip, target.equip_item);
  }
  return world_id == std::to_underlying(world::WorldId::kBera) && level < 158
             ? 20
             : 25;
}

}  // namespace

std::optional<VegaEnhanceQuote> UserItemUpgrade::QuoteVegaEnhance(
    const game::item::UpgradeTarget& target, const int32_t scroll_id,
    const bool fever) const {
  if (scroll_id != kAdvancedEquipEnhancement &&
      scroll_id != kEquipEnhancement) {
    return std::nullopt;
  }
  const auto& equip = target.equip;
  const auto& item = target.equip_item;
  const uint8_t cap = VegaStarLimit(target, user_.character_data().world_id());
  const int32_t type = game::item::GetHyperUpgradeType(0, item);
  if (game::item::CheckHyperUpgrade(type, target, cap)) {
    return std::nullopt;
  }
  const uint8_t stars = equip.option.chuc;
  const bool eligible = equip.sn != 0 &&
                        equip.sn == enchant_session_.vega_fever_sn &&
                        stars == enchant_session_.vega_fever_stars;
  if (fever && !eligible) {
    return std::nullopt;
  }
  const bool superior = item.superior_eqp() != 0;
  const int64_t level = game::item::GetUpgradeReqLevel(equip, item);
  constexpr int64_t kReferenceLevelSquared = 150LL * 150;
  VegaEnhanceQuote quote{
      .stars = stars, .downgrade = stars > 5, .fever_available = eligible};
  if (stars >= game::constants::kMaxHyperUpgrade) {
    const auto step =
        static_cast<size_t>(stars - game::constants::kMaxHyperUpgrade);
    quote.meso =
        kHighStarMeso.at(step) * level * level / kReferenceLevelSquared;
    quote.success = kHighStarSuccess.at(step);
    quote.destroy_on_failure = kHighStarDestroy.at(step);
  } else {
    const auto odds = game::item::GetHyperUpgradeRates(equip, item, 0);
    quote.meso = game::item::GetHyperUpgradeCost(equip, item);
    quote.downgrade = odds.downgrade;
    quote.success = odds.success / 10;
    quote.destroy_on_failure =
        stars < (superior ? 7 : 12)
            ? 0
            : game::item::GetDestroyPermilleOfFailures(odds) / 10;
  }
  if (superior) {
    quote.meso = 11'200'000 * level * level / kReferenceLevelSquared;
    quote.cash =
        util::ClampToInt32(1'080'000 * level * level / kReferenceLevelSquared);
  } else if (stars >= game::constants::kMaxHyperUpgrade) {
    quote.cash = util::ClampToInt32(quote.meso / 30);
  }
  if (scroll_id == kAdvancedEquipEnhancement) {
    quote.success += stars < (superior ? 8 : 15) ? 20 : 10;
  }
  if (fever) {
    quote.success += std::min(quote.success, 20);
    quote.cash =
        util::ClampToInt32(static_cast<int64_t>(quote.cash) + quote.meso / 30);
  }
  quote.success = std::min(quote.success, util::kPercent32);
  return quote;
}

std::string_view UserItemUpgrade::VegaEnhance(
    const game::item::UpgradeItemUseRequest& request, const bool fever,
    const int32_t quoted_stars, const int64_t quoted_meso,
    const int32_t quoted_cash) {
  if (const auto refused =
          CheckUpgradeRequest(std::chrono::steady_clock::now())) {
    return *refused;
  }
  const auto target = FindUpgradeTarget(request.equip_position);
  if (!target || request.equip_position <= 0 ||
      !std::cmp_equal(target->equip.option.chuc, quoted_stars)) {
    return "Your equipment has changed. Select it again.";
  }
  const auto quote = QuoteVegaEnhance(*target, request.scroll_id, fever);
  if (!quote) {
    return "This enhancement cannot be applied.";
  }
  if (quote->meso != quoted_meso || quote->cash != quoted_cash) {
    return "The enhancement fee has changed. Select your equipment again.";
  }
  const auto& bag = user_.character_data().inventory(
      game::inventory::InventoryType::kConsume);
  const auto* slot = bag.Find(request.scroll_position);
  const auto* scroll =
      slot != nullptr ? std::get_if<game::item::ItemSlotBundle>(&slot->item)
                      : nullptr;
  if (scroll == nullptr ||
      (scroll->attribute & game::item::kProtectedAttribute) != 0) {
    return "The enhancement scroll is unavailable.";
  }
  const auto use = game::inventory::PlanUse(
      user_.character_data(), game::inventory::InventoryType::kConsume,
      request.scroll_position, request.scroll_id, 1, util::NowUnixMillis());
  if (!use) {
    return "The enhancement scroll is unavailable.";
  }
  auto updated = target->equip;
  if (user_.inventory().ExchangeItems({}, -quote->meso, false,
                                      {.maple_point = -quote->cash})) {
    return "You need enough mesos and Cash to enhance this equipment.";
  }
  auto& rng = *user_.field()->rng();
  enchant_session_.vega_fever_sn = 0;
  std::string_view message;
  if (rng.RollIfUncertain(quote->success, util::kPercent32)) {
    ++updated.option.chuc;
    updated.item.item_state |= game::item::kHyperUpgradeItemState;
    message = "Your equipment gained a star.";
  } else if (rng.RollIfUncertain(quote->destroy_on_failure, util::kPercent32)) {
    updated.option.chuc = 0;
    updated.item.special_attribute |= game::item::kVestigeSpecialAttribute;
    message =
        "The enhancement destroyed your equipment. Its trace is in your "
        "inventory.";
  } else if (quote->downgrade) {
    --updated.option.chuc;
    enchant_session_.vega_fever_sn = updated.sn;
    enchant_session_.vega_fever_stars = updated.option.chuc;
    message = "The enhancement failed. Your equipment lost a star.";
  } else {
    message = "The enhancement failed. Your equipment kept its stars.";
  }
  ApplyEquipUpgrade(*use, request.equip_position, &updated, false);
  util::LogInfo(
      "[Script] {} Vega enhancement {} stars {} to {} for {} mesos and {} "
      "Cash: {}",
      user_.character_id(), updated.base.item_id, quote->stars,
      updated.option.chuc, quote->meso, quote->cash, message);
  return message;
}

}  // namespace lonems::user
