#include "wz/monster_book_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>
#include <vector>

#include "util/log.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

struct MedalBit {
  int32_t min_score = 0;
  uint32_t bit = 0;
};

// sub_B17630 0xB17630 gives each medal folder its bit and fails on any other
constexpr std::array<MedalBit, 5> kMedalBits = {
    {{.min_score = 100, .bit = 1},
     {.min_score = 1000, .bit = 2},
     {.min_score = 4000, .bit = 4},
     {.min_score = 7000, .bit = 8},
     {.min_score = 10000, .bit = 16}}};

// A set before set_cards_ is final, so before its span can exist
struct LoadedSet {
  MonsterBookSet set;
  size_t first_card = 0;
  size_t card_count = 0;
};

struct CardSet {
  int32_t item_id = 0;
  uint16_t set_index = 0;
};

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

std::vector<MonsterBookGeneralStats> LoadGeneralStats(const WzProperty node) {
  std::vector<MonsterBookGeneralStats> stats;
  for (const WzProperty entry : node) {
    if (const std::optional<int32_t> score = ParseId(entry.name())) {
      stats.push_back(
          {.min_score = *score,
           .inc_str = static_cast<int16_t>(entry.GetInt("incSTR", 0)),
           .inc_dex = static_cast<int16_t>(entry.GetInt("incDEX", 0)),
           .inc_int = static_cast<int16_t>(entry.GetInt("incINT", 0)),
           .inc_luk = static_cast<int16_t>(entry.GetInt("incLUK", 0))});
    }
  }
  stats.shrink_to_fit();
  std::ranges::sort(stats, {}, &MonsterBookGeneralStats::min_score);
  return stats;
}

std::vector<MonsterBookMedal> LoadMedals(const WzProperty node) {
  std::vector<MonsterBookMedal> medals;
  for (const WzProperty entry : node) {
    const std::optional<int32_t> score = ParseId(entry.name());
    if (!score) {
      continue;
    }
    const auto* found =
        std::ranges::find(kMedalBits, *score, &MedalBit::min_score);
    if (found == kMedalBits.end()) {
      util::LogWarn("[Wz] MonsterBookInfo: no bit for the medal at score {}.",
                    *score);
      continue;
    }
    medals.push_back(
        {.min_score = *score, .item_id = entry.GetInt(), .bit = found->bit});
  }
  medals.shrink_to_fit();
  std::ranges::sort(medals, {}, &MonsterBookMedal::min_score);
  return medals;
}

}  // namespace

MonsterBookInfo MonsterBookInfo::Load(const WzPackage& etc_wz,
                                      const ItemInfo& items) {
  MonsterBookInfo info;
  const WzProperty book = etc_wz.root()["MonsterBookSet.img"];
  info.general_stats_ = LoadGeneralStats(book["generalStats"]);
  info.medals_ = LoadMedals(book["medal"]);

  std::vector<LoadedSet> loaded;
  for (const WzProperty entry : book["setList"]) {
    const std::optional<int32_t> set_id = ParseId(entry.name());
    if (!set_id) {
      continue;
    }
    LoadedSet set{.set = {.set_id = *set_id,
                          .name = entry["setName"].GetString(),
                          .exp = entry.GetInt("exp", 0),
                          .set_score = entry.GetInt("setScore", 0),
                          .deactivated = entry.GetInt("deactivated", 0) != 0,
                          .potentials = {},
                          .cards = {}},
                  .first_card = info.set_cards_.size()};
    size_t potential_count = 0;
    for (const WzProperty potential : entry["stats"]["potential"]) {
      if (ParseId(potential.name()) &&
          potential_count < set.set.potentials.size()) {
        set.set.potentials[potential_count++] =
            static_cast<uint16_t>(potential.GetInt());
      }
    }
    for (const WzProperty card : entry["cardList"]) {
      info.set_cards_.push_back(card.GetInt());
      ++set.card_count;
    }
    loaded.push_back(set);
  }
  std::ranges::sort(loaded, {},
                    [](const LoadedSet& set) { return set.set.set_id; });
  info.set_cards_.shrink_to_fit();

  std::vector<CardSet> card_sets;
  card_sets.reserve(info.set_cards_.size());
  info.sets_.reserve(loaded.size());
  for (LoadedSet& set : loaded) {
    set.set.cards =
        std::span(info.set_cards_).subspan(set.first_card, set.card_count);
    for (const int32_t item_id : set.set.cards) {
      card_sets.push_back(
          {.item_id = item_id,
           .set_index = static_cast<uint16_t>(info.sets_.size())});
    }
    info.sets_.push_back(set.set);
  }
  std::ranges::stable_sort(card_sets, {}, &CardSet::item_id);
  info.card_sets_.reserve(card_sets.size());
  for (const CardSet& card_set : card_sets) {
    info.card_sets_.push_back(card_set.set_index);
  }

  for (const ItemTemplate& item : items.items()) {
    if (item.monster_book() != 0 && item.mob() != 0) {
      info.cards_.push_back(
          {.item_id = item.item_id(), .mob_id = item.mob(), .sets = {}});
    }
  }
  info.cards_.shrink_to_fit();
  std::ranges::sort(info.cards_, {}, &MonsterCard::item_id);
  for (MonsterCard& card : info.cards_) {
    const auto found = std::ranges::equal_range(card_sets, card.item_id, {},
                                                &CardSet::item_id);
    card.sets =
        std::span(info.card_sets_)
            .subspan(static_cast<size_t>(found.begin() - card_sets.begin()),
                     found.size());
  }
  for (const CardSet& card_set : card_sets) {
    if (info.GetCard(card_set.item_id) == nullptr) {
      util::LogWarn("[Wz] MonsterBookInfo: set card {} is not a card.",
                    card_set.item_id);
    }
  }
  return info;
}

const MonsterBookInfo& MonsterBookInfo::Get() {
  return GameData::Get().monster_book_info();
}

const MonsterCard* MonsterBookInfo::GetCard(const int32_t item_id) const {
  const auto found =
      std::ranges::lower_bound(cards_, item_id, {}, &MonsterCard::item_id);
  return found != cards_.end() && found->item_id == item_id ? &*found : nullptr;
}

const MonsterBookSet* MonsterBookInfo::GetSet(const int32_t set_id) const {
  const auto found =
      std::ranges::lower_bound(sets_, set_id, {}, &MonsterBookSet::set_id);
  return found != sets_.end() && found->set_id == set_id ? &*found : nullptr;
}

const MonsterBookGeneralStats* MonsterBookInfo::GetGeneralStats(
    const int32_t score) const {
  const auto found = std::ranges::upper_bound(
      general_stats_, score, {}, &MonsterBookGeneralStats::min_score);
  return found != general_stats_.begin() ? &*std::prev(found) : nullptr;
}

}  // namespace lonems::wz
