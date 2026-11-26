#ifndef LONEMS_GAME_PROFESSION_ITEM_POT_H_
#define LONEMS_GAME_PROFESSION_ITEM_POT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "game/character/character_records.h"
#include "game/constants/profession/item_pot_constants.h"
#include "wz/item_pot_life_info.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::game::profession {

// CWvsContext::ItemPotRequestInfo (CWvsContext+29636), derived, never saved
struct ItemPotRequestInfo {
  int32_t max_friendly = 0;
  // The level's sleep minutes: the client adds addSleep and wakeUp itself
  int32_t sleep_term = 0;
  int32_t max_satiety_at_cur_level = 0;
  int32_t max_friendly_per_term_at_cur_level = 0;
  int32_t friendly_term_at_cur_level = 0;
  // dwComsumedPotID: the life id of the functional pot reaching the slot
  int32_t consumed_pot_id = 0;
};

[[nodiscard]] constants::profession::ItemPotKind GetItemPotKind(
    int32_t life_id);
[[nodiscard]] constexpr constants::profession::ItemPotState StateOf(
    const character::ItemPotSlot& slot) {
  return static_cast<constants::profession::ItemPotState>(slot.last_state);
}
// The highest open slot: 3 with Herbalism or Mining, else 2
[[nodiscard]] uint8_t OpenItemPotSlots(
    const character::CharacterData& character);

[[nodiscard]] character::ItemPotSlot* FindItemPotSlot(
    std::vector<character::ItemPotSlot>& slots, uint8_t slot);
[[nodiscard]] const character::ItemPotSlot* FindItemPotSlot(
    std::span<const character::ItemPotSlot> slots, uint8_t slot);
// The life of an occupied slot, nullptr when WZ lacks it
[[nodiscard]] const wz::ItemPotLife* LifeOf(const character::ItemPotSlot& slot);
[[nodiscard]] const character::ItemPotSlot* FindBuffPot(
    std::span<const character::ItemPotSlot> slots);
// GetBuffItemPotList 0x1720960, closed slots included
[[nodiscard]] bool BuffPotReaches(uint8_t buff_slot, int32_t direction,
                                  uint8_t slot);
[[nodiscard]] const character::ItemPotSlot* LinkedBuffPot(
    std::span<const character::ItemPotSlot> slots, uint8_t slot);

[[nodiscard]] ItemPotRequestInfo MakeRequestInfo(
    const character::ItemPotSlot& slot,
    std::span<const character::ItemPotSlot> slots);
// CUIItemPot::OnMouseMove 0x1024C80 state 3: the wake time the client shows
[[nodiscard]] int64_t WakeAt(const character::ItemPotSlot& slot,
                             std::span<const character::ItemPotSlot> slots);
// True when the linked Alarm Clock shortens this pot's sleep
[[nodiscard]] bool AlarmShortensSleep(
    const character::ItemPotSlot& slot,
    std::span<const character::ItemPotSlot> slots);
// GW_ItemPotSlot::IsNotDegrade 0x6AC7D0
[[nodiscard]] constexpr bool IsNotDegrade(const character::ItemPotSlot& slot) {
  return slot.level >= slot.maximum_inc_level &&
         slot.satiety >= slot.maximum_inc_satiety;
}
// A fed, cured or atrophied pot is hungry (bad) at low fullness
[[nodiscard]] constexpr constants::profession::ItemPotState
ItemPotStateForSatiety(const int32_t satiety) {
  return satiety > constants::profession::kItemPotHungrySatiety
             ? constants::profession::ItemPotState::kGood
             : constants::profession::ItemPotState::kBad;
}
[[nodiscard]] int32_t MaxSatietyAt(uint8_t level);
[[nodiscard]] int32_t SleepMinutesAt(uint8_t level);
[[nodiscard]] int32_t FriendlyPerTermAt(uint8_t level);
[[nodiscard]] int32_t FriendlyTermMinutesAt(uint8_t level);

[[nodiscard]] uint32_t ItemPotChangeFlags(const character::ItemPotSlot& before,
                                          const ItemPotRequestInfo& before_info,
                                          const character::ItemPotSlot& after,
                                          const ItemPotRequestInfo& after_info);

// A new life or functional pot in a slot, before any buff link
[[nodiscard]] character::ItemPotSlot MakeItemPotSlot(
    const wz::ItemPotLife& life, uint8_t slot, int64_t now);

// The chat lines the server sends for a state change (StringPool 8797-8802)
enum class ItemPotNoticeType : uint8_t {
  kHungry,
  kEmergencyFood,
  kSick,
  kAwake,
  kWithered,
  kComplete,
};

struct ItemPotNotice {
  ItemPotNoticeType type = ItemPotNoticeType::kHungry;
  uint8_t slot = 0;
  int32_t life_id = 0;
  // The emergency meals left for kEmergencyFood
  int32_t value = 0;
};

struct ItemPotNotices {
  static constexpr size_t kMaxNotices = 16;
  std::array<ItemPotNotice, kMaxNotices> notices{};
  size_t count = 0;

  void Push(const ItemPotNotice& notice) {
    if (count < notices.size()) {
      notices.at(count++) = notice;
    }
  }
  [[nodiscard]] std::span<const ItemPotNotice> view() const {
    return std::span(notices).first(count);
  }
};

// From the saved times alone, so offline time runs the same way
bool AdvanceItemPots(std::vector<character::ItemPotSlot>& slots, int64_t now,
                     util::Rng& rng, ItemPotNotices& notices);

enum class ItemPotFeedResult : uint8_t {
  kFriendly,
  kBuffFriendly,
  kOverfed,
  kAtrophied,
};

struct ItemPotFeed {
  ItemPotFeedResult result = ItemPotFeedResult::kFriendly;
  // A level gained at once by an atrophied pot
  bool regrew = false;
  bool slept = false;
  bool completed = false;
};

// Feeds a good or bad life pot. Removes a spent Pounding Heart
[[nodiscard]] ItemPotFeed ApplyFeed(std::vector<character::ItemPotSlot>& slots,
                                    uint8_t slot, int32_t satiety, int64_t now);

// The fruit or diamond a complete pot gives, 0 for a life with none
[[nodiscard]] int32_t GetHarvestReward(int32_t life_id, int32_t character_level,
                                       int32_t friendly);

}  // namespace lonems::game::profession

#endif  // LONEMS_GAME_PROFESSION_ITEM_POT_H_
