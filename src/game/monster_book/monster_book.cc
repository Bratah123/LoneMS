#include "game/monster_book/monster_book.h"

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/mob/monster_book_constants.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/reward/reward.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/monster_book_info.h"

namespace lonems::game::monster_book {

namespace {

using character::CharacterData;

// BasicStat::SetFrom 0xD22540 reads option lines only with IsReleased 0x6BCCD0
constexpr uint8_t kCodexPotentialGrade = item::kReleasedGrade;

using HeldCards = std::bitset<constants::kMonsterCardIdRange>;

HeldCards GetHeldCards(const CharacterData& character) {
  HeldCards held;
  for (const character::MonsterBookCard& card :
       character.records().monster_book_cards) {
    if (card.count >= 1 && card.card_id < held.size()) {
      held.set(card.card_id);
    }
  }
  return held;
}

// MonsterBookSetData::PassesDeactivatedGate 0xB16490 on CharacterData+3007
bool PassesDeactivatedGate(const CharacterData& character,
                           const wz::MonsterBookSet& set) {
  return !set.deactivated ||
         std::ranges::contains(character.records().monster_book_activated_sets,
                               static_cast<uint16_t>(set.set_id),
                               &character::MonsterBookSetActivation::set_id);
}

bool IsSetComplete(const CharacterData& character, const HeldCards& held,
                   const wz::MonsterBookSet& set) {
  return PassesDeactivatedGate(character, set) &&
         std::ranges::all_of(set.cards, [&](const int32_t item_id) {
           const int32_t card_id = item_id - constants::kMonsterCardIdBase;
           return card_id >= 0 && std::cmp_less(card_id, held.size()) &&
                  held.test(static_cast<size_t>(card_id));
         });
}

}  // namespace

int32_t GetCount(const CharacterData& character, const int32_t item_id) {
  const auto& cards = character.records().monster_book_cards;
  const auto found =
      std::ranges::find(cards, item_id - constants::kMonsterCardIdBase,
                        [](const character::MonsterBookCard& card) -> int32_t {
                          return card.card_id;
                        });
  return found != cards.end() ? found->count : 0;
}

bool IsSetComplete(const CharacterData& character,
                   const wz::MonsterBookSet& set) {
  return IsSetComplete(character, GetHeldCards(character), set);
}

int32_t CalculateCompletedSetScore(const CharacterData& character) {
  const HeldCards held = GetHeldCards(character);
  int32_t score = 0;
  for (const wz::MonsterBookSet& set : wz::MonsterBookInfo::Get().sets()) {
    if (IsSetComplete(character, held, set)) {
      score += set.set_score;
    }
  }
  return score;
}

bool CanSelectCompletedSet(const CharacterData& character,
                           const int32_t set_id) {
  const wz::MonsterBookSet* set = wz::MonsterBookInfo::Get().GetSet(set_id);
  return set != nullptr && IsSetComplete(character, *set);
}

uint32_t GetGrantedMedalBits(const CharacterData& character) {
  return static_cast<uint32_t>(util::ParseLeadingInt32(
      character.GetQuest(constants::kMonsterBookMedalQuestId)));
}

std::span<const reward::RewardEntry> GetCardRewards(
    const reward::RewardInfo& rewards, const int32_t item_id) {
  const wz::MonsterCard* card = wz::MonsterBookInfo::Get().GetCard(item_id);
  const reward::MobReward* mob =
      card != nullptr ? rewards.GetMob(card->mob_id) : nullptr;
  return mob != nullptr ? rewards.entries(*mob)
                        : std::span<const reward::RewardEntry>{};
}

item::ItemSlotEquip BuildCodexEquip(const CharacterData& character,
                                    const wz::ItemTemplate& source,
                                    const int64_t sn) {
  const wz::MonsterBookInfo& book = wz::MonsterBookInfo::Get();
  item::ItemSlot made =
      item::MakeItem(source, constants::kCodexItemId, 1, sn, 0);
  item::ItemSlotEquip equip = std::get<item::ItemSlotEquip>(std::move(made));
  if (const wz::MonsterBookGeneralStats* stats =
          book.GetGeneralStats(CalculateCompletedSetScore(character))) {
    equip.item.str = stats->inc_str;
    equip.item.dex = stats->inc_dex;
    equip.item.int_ = stats->inc_int;
    equip.item.luk = stats->inc_luk;
  }
  const int32_t selected = character.ex().monster_book_selected_set_id;
  if (CanSelectCompletedSet(character, selected)) {
    const wz::MonsterBookSet* set = book.GetSet(selected);
    std::ranges::copy(set->potentials, equip.option.options.begin());
    equip.option.grade = kCodexPotentialGrade;
  }
  return equip;
}

bool IsSameCodexEquip(const item::ItemSlotEquip& left,
                      const item::ItemSlotEquip& right) {
  return left.base.item_id == right.base.item_id &&
         left.item.str == right.item.str && left.item.dex == right.item.dex &&
         left.item.int_ == right.item.int_ && left.item.luk == right.item.luk &&
         left.option.grade == right.option.grade &&
         left.option.options == right.option.options;
}

}  // namespace lonems::game::monster_book
