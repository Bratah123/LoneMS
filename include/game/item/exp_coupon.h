#ifndef LONEMS_GAME_ITEM_EXP_COUPON_H_
#define LONEMS_GAME_ITEM_EXP_COUPON_H_

#include <array>
#include <cstdint>

#include "game/character/character_data.h"

namespace lonems::game::item {

// Item.wz Cash/0521, the EXP coupons
[[nodiscard]] bool IsExpCouponItem(int32_t item_id);

inline constexpr size_t kDaysPerWeek = 7;

// Item.wz Cash/0521 info, which the client never reads
struct ExpCoupon {
  int32_t item_id = 0;
  // rate or ratef as a percent over the base share: rate 2 is 100
  int32_t bonus_r = 0;
  // Bit h of a day, Sunday first, is the hour h:00 to h:59 local time
  std::array<uint32_t, kDaysPerWeek> hours{};
};

// Startup, after WZ: builds the table FindExpCoupon reads
void InitExpCoupons();
[[nodiscard]] const ExpCoupon* FindExpCoupon(int32_t item_id);

// The best active coupon of a user, refreshed at most once a minute
class ExpCouponCache {
 public:
  void Invalidate() { valid_until_ = 0; }
  // Coupons never stack: only the highest active bonus_r counts
  [[nodiscard]] int32_t BonusRate(const character::CharacterData& character,
                                  int64_t now);

 private:
  int32_t bonus_r_ = 0;
  int64_t valid_until_ = 0;
};

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_EXP_COUPON_H_
