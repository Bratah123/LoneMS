#include "game/character/character_card.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>

#include "game/character/character_stat.h"
#include "game/job/job.h"
#include "game/stat/stat_bonus.h"
#include "net/packet.h"

namespace lonems::game::character {

namespace {

// CUICharacterCard::InitCandidate 0xE28B90: the lowest job level detail
constexpr int32_t kMinCandidateJobLevel = 2;
// The same function asks Evan and dual blade characters for one step more
constexpr int32_t kMinLateCandidateJobLevel = 3;
// CUICharacterCard::InsertToDeck 0xE28D80 refuses a second card of a job / 10
constexpr int32_t kCardJobLineDivisor = 10;

}  // namespace

bool CharacterCardDeck::Contains(const uint32_t character_id) const {
  return character_id != 0 &&
         std::ranges::contains(cards, character_id,
                               &CharacterCard::Card::character_id);
}

void UpdateCharacterCardRequest::Decode(net::InPacket& packet) {
  for (uint32_t& character_id : character_ids) {
    character_id = packet.Decode4();
  }
}

std::string_view CharacterCardDeckErrorName(
    const CharacterCardDeckError error) {
  switch (error) {
    case CharacterCardDeckError::kNotInWorldList:
      return "not a character of this account in this world";
    case CharacterCardDeckError::kNotCandidate:
      return "below the card rank or job level";
    case CharacterCardDeckError::kDuplicateCharacter:
      return "the same character twice";
    case CharacterCardDeckError::kDuplicateJobLine:
      return "two cards of the same class";
    case CharacterCardDeckError::kGapInDeck:
      return "a card after an empty slot of its deck";
  }
  return "unknown";
}

bool IsCharacterCardCandidate(const int32_t level, const int32_t job) {
  if (stat::GetCharacterCardRank(level, job) <= 0) {
    return false;
  }
  const int32_t job_level = job::GetJobLevelDetail(job);
  const int32_t needed = job::IsEvanJob(job) || job::IsDualJob(job)
                             ? kMinLateCandidateJobLevel
                             : kMinCandidateJobLevel;
  return job_level >= needed;
}

std::expected<CharacterCardDeck, CharacterCardDeckError> MakeCharacterCardDeck(
    const std::span<const uint32_t, kCharacterCardCount> character_ids,
    const std::span<const CharacterCardCandidate> world_list) {
  CharacterCardDeck deck;
  for (size_t slot = 0; slot < kCharacterCardCount; ++slot) {
    const uint32_t character_id = character_ids[slot];
    if (character_id == 0) {
      continue;
    }
    const size_t first = slot - (slot % kCharacterCardsPerDeck);
    if (std::ranges::contains(character_ids.subspan(first, slot - first), 0U)) {
      return std::unexpected(CharacterCardDeckError::kGapInDeck);
    }
    const auto candidate = std::ranges::find(
        world_list, character_id, &CharacterCardCandidate::character_id);
    if (candidate == world_list.end()) {
      return std::unexpected(CharacterCardDeckError::kNotInWorldList);
    }
    if (!IsCharacterCardCandidate(candidate->level, candidate->job)) {
      return std::unexpected(CharacterCardDeckError::kNotCandidate);
    }
    for (const CharacterCard::Card& card : deck.cards) {
      if (card.character_id == character_id) {
        return std::unexpected(CharacterCardDeckError::kDuplicateCharacter);
      }
      if (card.character_id != 0 && card.job / kCardJobLineDivisor ==
                                        candidate->job / kCardJobLineDivisor) {
        return std::unexpected(CharacterCardDeckError::kDuplicateJobLine);
      }
    }
    deck.cards[slot] = {.character_id = character_id,
                        .level = candidate->level,
                        .job = candidate->job};
  }
  return deck;
}

}  // namespace lonems::game::character
