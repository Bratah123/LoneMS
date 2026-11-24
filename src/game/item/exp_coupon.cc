#include "game/item/exp_coupon.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::item {

namespace {

constexpr int32_t kExpCouponSubType = 521;
constexpr int32_t kDropCouponSubType = 536;
constexpr int32_t kExpCouponHoursPerDay = 24;
constexpr uint32_t kExpCouponAllHours = (1U << kExpCouponHoursPerDay) - 1;
// The longest a cached rate stands, for inventory paths that do not invalidate
constexpr int64_t kExpCouponRecheckMillis = util::kMillisPerMinute;

// Item.wz Cash/0521 time entries are DAY:hh-hh, Sunday first here
constexpr std::array<std::string_view, kDaysPerWeek> kExpCouponDayNames = {
    "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
constexpr size_t kExpCouponDayNameLength = 3;

std::optional<int32_t> ParseExpCouponHour(const std::string_view text) {
  const std::optional<int32_t> value = util::ParseInt32(text);
  if (!value || *value < 0 || *value > kExpCouponHoursPerDay) {
    return std::nullopt;
  }
  return value;
}

// HOL has no calendar here, so a holiday window never opens
void AddExpCouponWindow(ExpCoupon& coupon, const std::string_view window) {
  const size_t colon = window.find(':');
  const size_t dash = window.find('-');
  if (colon != kExpCouponDayNameLength || dash == std::string_view::npos ||
      dash < colon) {
    return;
  }
  const auto* const day =
      std::ranges::find(kExpCouponDayNames, window.substr(0, colon));
  const std::optional<int32_t> from =
      ParseExpCouponHour(window.substr(colon + 1, dash - colon - 1));
  const std::optional<int32_t> to = ParseExpCouponHour(window.substr(dash + 1));
  if (day == kExpCouponDayNames.end() || !from || !to || *from >= *to) {
    return;
  }
  const uint32_t mask = ((1U << *to) - 1) & ~((1U << *from) - 1);
  coupon.hours[static_cast<size_t>(day - kExpCouponDayNames.begin())] |= mask;
}

std::optional<ExpCoupon> LoadExpCoupon(const wz::ItemTemplate& item) {
  const wz::WzProperty info = item.info();
  const double multiplier = info["rate"].GetDouble(info["ratef"].GetDouble(0));
  if (multiplier <= 1.0) {
    return std::nullopt;
  }
  ExpCoupon coupon{.item_id = item.item_id(),
                   .bonus_r = static_cast<int32_t>(
                       std::lround((multiplier - 1.0) * util::kPercentDouble))};
  const wz::WzProperty time = info["time"];
  if (!time) {
    coupon.hours.fill(kExpCouponAllHours);
    return coupon;
  }
  for (const wz::WzProperty window : time) {
    AddExpCouponWindow(coupon, window.GetString());
  }
  return coupon;
}

std::vector<ExpCoupon> LoadExpCoupons() {
  std::vector<ExpCoupon> coupons;
  for (const wz::ItemTemplate& item : wz::ItemInfo::Get().items()) {
    if (IsExpCouponItem(item.item_id()) ||
        item.item_id() / kItemSubTypeDivisor == kDropCouponSubType) {
      if (std::optional<ExpCoupon> coupon = LoadExpCoupon(item)) {
        coupons.push_back(*coupon);
      }
    }
  }
  std::ranges::sort(coupons, {}, &ExpCoupon::item_id);
  coupons.shrink_to_fit();
  return coupons;
}

const std::vector<ExpCoupon>& ExpCoupons() {
  static const std::vector<ExpCoupon> coupons = LoadExpCoupons();
  return coupons;
}

}  // namespace

bool IsExpCouponItem(const int32_t item_id) {
  return item_id / kItemSubTypeDivisor == kExpCouponSubType;
}

void InitExpCoupons() {
  util::LogInfo("[Item] {} EXP and drop coupons loaded", ExpCoupons().size());
}

const ExpCoupon* FindExpCoupon(const int32_t item_id) {
  if (!IsExpCouponItem(item_id)) {
    return nullptr;
  }
  const std::vector<ExpCoupon>& coupons = ExpCoupons();
  return util::FindSorted(coupons, item_id, &ExpCoupon::item_id);
}

int32_t ExpCouponCache::BonusRate(const character::CharacterData& character,
                                  const int64_t now) {
  Refresh(character, now);
  return bonus_r_;
}

int32_t ExpCouponCache::DropBonusRate(const character::CharacterData& character,
                                      const int64_t now) {
  Refresh(character, now);
  return drop_bonus_r_;
}

void ExpCouponCache::Refresh(const character::CharacterData& character,
                             const int64_t now) {
  if (now < valid_until_) {
    return;
  }
  const util::LocalWeekHour local = util::ToLocalWeekHour(now);
  int64_t valid_until =
      std::min(local.next_hour, now + kExpCouponRecheckMillis);
  bonus_r_ = 0;
  drop_bonus_r_ = 0;
  character.inventory(inventory::InventoryType::kCash)
      .ForEachItem([&](const inventory::InventoryItem& slot) {
        const ItemSlotBase& base = Base(slot.item);
        const bool exp = IsExpCouponItem(base.item_id);
        if ((!exp &&
             base.item_id / kItemSubTypeDivisor != kDropCouponSubType) ||
            base.IsExpired(now)) {
          return;
        }
        const ExpCoupon* coupon =
            util::FindSorted(ExpCoupons(), base.item_id, &ExpCoupon::item_id);
        if (coupon == nullptr) {
          return;
        }
        if (base.date_expire != 0) {
          valid_until = std::min(valid_until, base.date_expire);
        }
        const uint32_t hours =
            coupon->hours[static_cast<size_t>(local.weekday)];
        if ((hours >> local.hour & 1U) != 0) {
          int32_t& best = exp ? bonus_r_ : drop_bonus_r_;
          best = std::max(best, coupon->bonus_r);
        }
      });
  valid_until_ = valid_until;
}

}  // namespace lonems::game::item
