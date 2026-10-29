#ifndef LONEMS_GAME_CHARACTER_CHARACTER_CARD_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_CARD_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>

#include "game/character/character_stat.h"
#include "net/packet.h"

namespace lonems::game::character {

// CUICharacterCard::UpdateCurCard 0xE24BF0: three decks of three cards
inline constexpr size_t kCharacterCardsPerDeck = 3;
// CUICharacterCard::SaveDeck 0xE26810 sends again only after 5000 ms
inline constexpr int64_t kCharacterCardSaveIntervalMillis = 5000;

// The account's deck in one world with each card's loaded level and job
struct CharacterCardDeck {
  std::array<CharacterCard::Card, kCharacterCardCount> cards{};

  [[nodiscard]] bool Contains(uint32_t character_id) const;
};

// CUICharacterCard::SaveDeck 0xE26810: the nine ids, 0 for an empty slot
struct UpdateCharacterCardRequest {
  std::array<uint32_t, kCharacterCardCount> character_ids{};

  void Decode(net::InPacket& packet);
};

// One character of the account's world list, as InitCandidate sees it
struct CharacterCardCandidate {
  uint32_t character_id = 0;
  uint8_t level = 0;
  int32_t job = 0;
};

enum class CharacterCardDeckError : uint8_t {
  kNotInWorldList,
  kNotCandidate,
  kDuplicateCharacter,
  kDuplicateJobLine,
  kGapInDeck,
};

[[nodiscard]] std::string_view CharacterCardDeckErrorName(
    CharacterCardDeckError error);

// CUICharacterCard::InitCandidate 0xE28B90
[[nodiscard]] bool IsCharacterCardCandidate(int32_t level, int32_t job);

// InsertToDeck 0xE28D80 for every card, packed like UpdateCurCard 0xE24BF0
[[nodiscard]] std::expected<CharacterCardDeck, CharacterCardDeckError>
MakeCharacterCardDeck(
    std::span<const uint32_t, kCharacterCardCount> character_ids,
    std::span<const CharacterCardCandidate> world_list);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_CARD_H_
