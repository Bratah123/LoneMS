#ifndef LONEMS_GAME_ITEM_ITEM_USE_H_
#define LONEMS_GAME_ITEM_ITEM_USE_H_

#include <cstdint>

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::item {

// Item.wz spec keys that cure a disease, as bits of StatChangeEffect::cures
enum class StatChangeCure : uint8_t {
  kPoison = 1U << 0U,
  kDarkness = 1U << 1U,
  kWeakness = 1U << 2U,
  kCurse = 1U << 3U,
  kSeal = 1U << 4U,
};

// What a CP 160 item does, read from its Item.wz spec
struct StatChangeEffect {
  int32_t hp = 0;
  int32_t mp = 0;
  // Percent of max HP / MP
  int32_t hp_rate = 0;
  int32_t mp_rate = 0;
  uint8_t cures = 0;
  // spec time > 0: a temporary stat the server cannot apply yet
  bool buff = false;
  // A spec key no part of this effect handles yet (exp, morph, ...)
  bool unsupported = false;

  [[nodiscard]] bool heals() const {
    return hp > 0 || mp > 0 || hp_rate > 0 || mp_rate > 0;
  }
  [[nodiscard]] bool Applicable() const { return heals() || cures != 0; }
  [[nodiscard]] bool Partial() const { return buff || unsupported; }
};

struct StatChangeHeal {
  int32_t hp = 0;
  int32_t mp = 0;
};

[[nodiscard]] StatChangeEffect GetStatChangeEffect(
    const wz::ItemTemplate& item);

// The HP and MP the effect restores for a character with these maxima
[[nodiscard]] StatChangeHeal ResolveHeal(const StatChangeEffect& effect,
                                         int32_t max_hp, int32_t max_mp);

}  // namespace lonems::game::item

#endif  // LONEMS_GAME_ITEM_ITEM_USE_H_
