#include "game/item/item_use.h"

#include <algorithm>
#include <cstdint>

#include "wz/item_info.h"

namespace lonems::game::item {

namespace {

constexpr int64_t kPercent = 100;

uint8_t CureBit(const StatChangeCure cure) {
  return static_cast<uint8_t>(cure);
}

int32_t Percent(const int32_t max, const int32_t rate) {
  return static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{max} * rate / kPercent, 0, max));
}

}  // namespace

StatChangeEffect GetStatChangeEffect(const wz::ItemTemplate& item) {
  StatChangeEffect effect;
  for (const auto& [field, value] : item.spec_ints().all()) {
    switch (field) {
      case wz::ItemSpecInt::kHp:
        effect.hp = std::max(value, 0);
        break;
      case wz::ItemSpecInt::kMp:
        effect.mp = std::max(value, 0);
        break;
      case wz::ItemSpecInt::kHpR:
        effect.hp_rate = std::max(value, 0);
        break;
      case wz::ItemSpecInt::kMpR:
        effect.mp_rate = std::max(value, 0);
        break;
      case wz::ItemSpecInt::kPoison:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kPoison) : 0;
        break;
      case wz::ItemSpecInt::kDarkness:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kDarkness) : 0;
        break;
      case wz::ItemSpecInt::kWeakness:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kWeakness) : 0;
        break;
      case wz::ItemSpecInt::kCurse:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kCurse) : 0;
        break;
      case wz::ItemSpecInt::kSeal:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kSeal) : 0;
        break;
      case wz::ItemSpecInt::kTime:
        effect.buff = effect.buff || value > 0;
        break;
      case wz::ItemSpecInt::kAccountSharable:
      case wz::ItemSpecInt::kTradeBlock:
      case wz::ItemSpecInt::kNotSale:
      case wz::ItemSpecInt::kTimeLimited:
      case wz::ItemSpecInt::kNoTimeLimit:
      case wz::ItemSpecInt::kConsumeOnPickup:
      case wz::ItemSpecInt::kNotPickupByPet:
      case wz::ItemSpecInt::kOnlyPickup:
        break;
      default:
        effect.unsupported = effect.unsupported || value != 0;
        break;
    }
  }
  return effect;
}

StatChangeHeal ResolveHeal(const StatChangeEffect& effect, const int32_t max_hp,
                           const int32_t max_mp) {
  return {
      .hp = static_cast<int32_t>(std::min<int64_t>(
          int64_t{effect.hp} + Percent(max_hp, effect.hp_rate), max_hp)),
      .mp = static_cast<int32_t>(std::min<int64_t>(
          int64_t{effect.mp} + Percent(max_mp, effect.mp_rate), max_mp)),
  };
}

}  // namespace lonems::game::item
