#ifndef LONEMS_WZ_MONSTER_BOOK_INFO_H_
#define LONEMS_WZ_MONSTER_BOOK_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

class ItemInfo;

// The most stats/potential ids a set of MonsterBookSet.img holds
inline constexpr size_t kMonsterBookSetPotentialCount = 2;

// generalStats/<min score>, CMonsterBookMan::LoadSetGeneralStats 0xB16E90
struct MonsterBookGeneralStats {
  int32_t min_score = 0;
  int16_t inc_str = 0;
  int16_t inc_dex = 0;
  int16_t inc_int = 0;
  int16_t inc_luk = 0;
};

// medal/<min score>, CMonsterBookMan::LoadSetMedal 0xB17630
struct MonsterBookMedal {
  int32_t min_score = 0;
  int32_t item_id = 0;
  // This medal's bit in the character's medal quest record
  uint32_t bit = 0;
};

// setList/<id>, CMonsterBookMan::LoadSet 0xB1A1D0. Spans, name in GameData
struct MonsterBookSet {
  int32_t set_id = 0;
  std::string_view name;
  int32_t exp = 0;
  int32_t set_score = 0;
  bool deactivated = false;
  // stats/potential, ItemOption.img ids, 0 past the last one
  std::array<uint16_t, kMonsterBookSetPotentialCount> potentials{};
  std::span<const int32_t> cards;
};

// A Consume/0238.img entry, GetCard 0xB15B20 returns the client's copy
struct MonsterCard {
  int32_t item_id = 0;
  int32_t mob_id = 0;
  // Indexes into MonsterBookInfo::sets(), the sets that list this card
  std::span<const uint16_t> sets;
};

// CMonsterBookMan: the card, set, tier and medal tables, built once at startup
class MonsterBookInfo {
 public:
  [[nodiscard]] static MonsterBookInfo Load(const WzPackage& etc_wz,
                                            const ItemInfo& items);
  [[nodiscard]] static const MonsterBookInfo& Get();

  // nullptr for an id that is not a card
  [[nodiscard]] const MonsterCard* GetCard(int32_t item_id) const;
  // FindSetById. nullptr for an unknown set
  [[nodiscard]] const MonsterBookSet* GetSet(int32_t set_id) const;
  // The last tier at or below the score, nullptr with no tiers
  [[nodiscard]] const MonsterBookGeneralStats* GetGeneralStats(
      int32_t score) const;

  [[nodiscard]] std::span<const MonsterCard> cards() const { return cards_; }
  [[nodiscard]] std::span<const MonsterBookSet> sets() const { return sets_; }
  // Lowest score first
  [[nodiscard]] std::span<const MonsterBookMedal> medals() const {
    return medals_;
  }
  [[nodiscard]] std::span<const MonsterBookGeneralStats> general_stats() const {
    return general_stats_;
  }

 private:
  std::vector<MonsterBookGeneralStats> general_stats_;
  std::vector<MonsterBookMedal> medals_;
  std::vector<MonsterBookSet> sets_;
  std::vector<int32_t> set_cards_;
  std::vector<MonsterCard> cards_;
  std::vector<uint16_t> card_sets_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_MONSTER_BOOK_INFO_H_
