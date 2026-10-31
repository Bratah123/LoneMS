#ifndef LONEMS_GAME_MONSTER_BOOK_MONSTER_BOOK_H_
#define LONEMS_GAME_MONSTER_BOOK_MONSTER_BOOK_H_

#include <cstdint>
#include <span>

#include "game/character/character_data.h"
#include "game/item/item_slot.h"
#include "game/reward/reward.h"
#include "wz/item_info.h"
#include "wz/monster_book_info.h"

namespace lonems::game::monster_book {

// CMonsterBookAccessor::GetCount 0xB16320, 0 for a card not recorded
[[nodiscard]] int32_t GetCount(const character::CharacterData& character,
                               int32_t item_id);

// MonsterBookSetData::IsSetComplete 0xB16840, deactivated gate included
[[nodiscard]] bool IsSetComplete(const character::CharacterData& character,
                                 const wz::MonsterBookSet& set);

// MonsterBookSetData::CalculateCompletedSetScore 0xB16AB0
[[nodiscard]] int32_t CalculateCompletedSetScore(
    const character::CharacterData& character);

// MonsterBookSetData::CanSelectCompletedSet 0xB17F40
[[nodiscard]] bool CanSelectCompletedSet(
    const character::CharacterData& character, int32_t set_id);

// The medal bits already granted, the record UI_Open 0x16B068D compares
[[nodiscard]] uint32_t GetGrantedMedalBits(
    const character::CharacterData& character);

// The item tables of the card's mob, empty for an unknown card or mob
[[nodiscard]] std::span<const reward::RewardEntry> GetCardRewards(
    const reward::RewardInfo& rewards, int32_t item_id);

// The stats a character's cards and selected set put on the Codex equip
[[nodiscard]] item::ItemSlotEquip BuildCodexEquip(
    const character::CharacterData& character, const wz::ItemTemplate& source,
    int64_t sn);

// True when the two give the client the same stats
[[nodiscard]] bool IsSameCodexEquip(const item::ItemSlotEquip& left,
                                    const item::ItemSlotEquip& right);

}  // namespace lonems::game::monster_book

#endif  // LONEMS_GAME_MONSTER_BOOK_MONSTER_BOOK_H_
