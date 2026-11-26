#include "game/profession/item_pot.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/profession/item_pot_constants.h"
#include "game/constants/profession/profession_constants.h"
#include "game/profession/profession.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_pot_life_info.h"

namespace lonems::game::profession {

namespace {

namespace pc = constants::profession;
namespace pot_change = constants::profession::item_pot_change;
using character::ItemPotSlot;
using pc::ItemPotState;

constexpr int64_t kItemPotHungerMillis =
    std::chrono::milliseconds(pc::kItemPotHungerInterval).count();
constexpr int64_t kItemPotSickWitherMillis =
    std::chrono::milliseconds(pc::kItemPotSickWither).count();

template <size_t N>
int32_t ItemPotAtLevel(const std::array<int32_t, N>& table,
                       const uint8_t level) {
  return table.at(std::min<size_t>(level, N - 1));
}

void SetItemPotState(ItemPotSlot& slot, const ItemPotState state) {
  slot.last_state = std::to_underlying(state);
}

bool IsLifeItemPot(const ItemPotSlot& slot) {
  const wz::ItemPotLife* life = LifeOf(slot);
  return life != nullptr && life->life();
}

void EraseItemPotSlot(std::vector<ItemPotSlot>& slots, const uint8_t slot) {
  std::erase_if(slots,
                [slot](const ItemPotSlot& pot) { return pot.slot == slot; });
}

int32_t ItemPotRemainingMinutes(const int64_t end, const int64_t now) {
  const int64_t left = end - now;
  return static_cast<int32_t>((left + util::kMillisPerMinute - 1) /
                              util::kMillisPerMinute);
}

bool AdvanceItemPotFriendlyWindow(ItemPotSlot& pot, const int64_t now) {
  if (pot.remain_able_friendly > 0) {
    return false;
  }
  const int64_t end =
      pot.last_eat_at +
      (int64_t{FriendlyTermMinutesAt(pot.level)} * util::kMillisPerMinute);
  if (now >= end) {
    pot.remain_able_friendly = FriendlyPerTermAt(pot.level);
    pot.remain_friendly_time = 0;
    return true;
  }
  pot.remain_friendly_time = ItemPotRemainingMinutes(end, now);
  return false;
}

void WakeItemPot(ItemPotSlot& pot, const wz::ItemPotLife& life,
                 const int64_t at) {
  pot.level = std::min<uint8_t>(pot.level + 1, life.max_level);
  pot.satiety = 0;
  SetItemPotState(pot, ItemPotState::kGood);
  pot.last_dec_satiety_at = at;
  if (pot.level > pot.maximum_inc_level) {
    pot.maximum_inc_level = pot.level;
    pot.maximum_inc_satiety = 0;
  }
  pot.remain_able_friendly = FriendlyPerTermAt(pot.level);
  pot.remain_friendly_time = 0;
}

// False when the pot left the good and bad states
bool ItemPotHungerStep(std::vector<ItemPotSlot>& slots,
                       const uint8_t slot_index, const int64_t at,
                       util::Rng& rng, ItemPotNotices& notices) {
  ItemPotSlot* pot = FindItemPotSlot(slots, slot_index);
  pot->last_dec_satiety_at = at;
  if (pot->satiety > 0) {
    pot->satiety = std::max(pot->satiety - pc::kItemPotHungerSatiety, 0);
    if (pot->level >= pot->maximum_inc_level) {
      pot->maximum_inc_satiety =
          std::min(pot->maximum_inc_satiety, pot->satiety);
    }
    if (StateOf(*pot) == ItemPotState::kGood &&
        pot->satiety <= pc::kItemPotHungrySatiety) {
      SetItemPotState(*pot, ItemPotState::kBad);
      notices.Push({.type = ItemPotNoticeType::kHungry,
                    .slot = slot_index,
                    .life_id = static_cast<int32_t>(pot->life_id),
                    .value = 0});
    }
    return true;
  }
  if (const ItemPotSlot* buff = LinkedBuffPot(slots, slot_index);
      buff != nullptr && LifeOf(*buff)->sub_info.emergency_food > 0 &&
      buff->satiety > 0) {
    const uint8_t buff_index = buff->slot;
    ItemPotSlot* rice_ball = FindItemPotSlot(slots, buff_index);
    --rice_ball->satiety;
    const int32_t left = rice_ball->satiety;
    if (left <= 0) {
      EraseItemPotSlot(slots, buff_index);
    }
    pot = FindItemPotSlot(slots, slot_index);
    pot->satiety =
        std::min(pc::kItemPotEmergencyFoodSatiety, MaxSatietyAt(pot->level));
    if (pot->level >= pot->maximum_inc_level) {
      pot->maximum_inc_satiety =
          std::max(pot->maximum_inc_satiety, pot->satiety);
    }
    SetItemPotState(*pot, ItemPotStateForSatiety(pot->satiety));
    notices.Push({.type = ItemPotNoticeType::kEmergencyFood,
                  .slot = slot_index,
                  .life_id = static_cast<int32_t>(pot->life_id),
                  .value = left});
    return true;
  }
  if (StateOf(*pot) == ItemPotState::kGood) {
    SetItemPotState(*pot, ItemPotState::kBad);
    notices.Push({.type = ItemPotNoticeType::kHungry,
                  .slot = slot_index,
                  .life_id = static_cast<int32_t>(pot->life_id),
                  .value = 0});
    return true;
  }
  if (rng.Roll(pc::kItemPotSickChance, util::kPercent32)) {
    SetItemPotState(*pot, ItemPotState::kSick);
    notices.Push({.type = ItemPotNoticeType::kSick,
                  .slot = slot_index,
                  .life_id = static_cast<int32_t>(pot->life_id),
                  .value = 0});
    return false;
  }
  if (pot->level > pc::kItemPotStartLevel) {
    --pot->level;
    pot->satiety = MaxSatietyAt(pot->level) - 1;
    SetItemPotState(*pot, ItemPotStateForSatiety(pot->satiety));
  }
  return true;
}

void AdvanceItemPotHunger(std::vector<ItemPotSlot>& slots,
                          const uint8_t slot_index, const int64_t now,
                          util::Rng& rng, ItemPotNotices& notices) {
  for (int32_t step = 0; step < pc::kItemPotMaxAdvanceSteps; ++step) {
    const ItemPotSlot* pot = FindItemPotSlot(slots, slot_index);
    const int64_t at = pot->last_dec_satiety_at + kItemPotHungerMillis;
    if (at > now || !ItemPotHungerStep(slots, slot_index, at, rng, notices)) {
      return;
    }
  }
  ItemPotSlot* pot = FindItemPotSlot(slots, slot_index);
  if (pot->last_dec_satiety_at + kItemPotHungerMillis <= now) {
    pot->last_dec_satiety_at =
        now - ((now - pot->last_dec_satiety_at) % kItemPotHungerMillis);
  }
}

bool AdvanceLifeItemPot(std::vector<ItemPotSlot>& slots,
                        const uint8_t slot_index, const int64_t now,
                        util::Rng& rng, ItemPotNotices& notices) {
  ItemPotSlot* pot = FindItemPotSlot(slots, slot_index);
  const wz::ItemPotLife* life = LifeOf(*pot);
  const ItemPotSlot before = *pot;
  if (StateOf(*pot) == ItemPotState::kSleep) {
    const int64_t wake_at = WakeAt(*pot, slots);
    if (now < wake_at) {
      AdvanceItemPotFriendlyWindow(*pot, now);
      return before.remain_able_friendly != pot->remain_able_friendly;
    }
    const bool alarm = AlarmShortensSleep(*pot, slots);
    WakeItemPot(*pot, *life, wake_at);
    notices.Push({.type = ItemPotNoticeType::kAwake,
                  .slot = slot_index,
                  .life_id = static_cast<int32_t>(pot->life_id),
                  .value = 0});
    if (alarm) {
      if (const ItemPotSlot* clock = LinkedBuffPot(slots, slot_index);
          clock != nullptr) {
        EraseItemPotSlot(slots, clock->slot);
      }
    }
  }
  pot = FindItemPotSlot(slots, slot_index);
  const ItemPotState state = StateOf(*pot);
  if (state == ItemPotState::kGood || state == ItemPotState::kBad) {
    AdvanceItemPotHunger(slots, slot_index, now, rng, notices);
  }
  pot = FindItemPotSlot(slots, slot_index);
  if (StateOf(*pot) == ItemPotState::kSick &&
      now >= pot->last_dec_satiety_at + kItemPotSickWitherMillis) {
    SetItemPotState(*pot, ItemPotState::kDie);
    notices.Push({.type = ItemPotNoticeType::kWithered,
                  .slot = slot_index,
                  .life_id = static_cast<int32_t>(pot->life_id),
                  .value = 0});
  }
  const ItemPotState after = StateOf(*pot);
  if (after != ItemPotState::kDie && after != ItemPotState::kComplete) {
    AdvanceItemPotFriendlyWindow(*pot, now);
  }
  return before.level != pot->level || before.last_state != pot->last_state ||
         before.satiety != pot->satiety ||
         before.last_dec_satiety_at != pot->last_dec_satiety_at ||
         before.remain_able_friendly != pot->remain_able_friendly ||
         before.maximum_inc_level != pot->maximum_inc_level;
}

}  // namespace

pc::ItemPotKind GetItemPotKind(const int32_t life_id) {
  const int32_t kind = life_id / pc::kItemPotKindDivisor;
  if (std::cmp_less(kind, std::to_underlying(pc::ItemPotKind::kHerb)) ||
      std::cmp_greater(kind, std::to_underlying(pc::ItemPotKind::kBuff))) {
    return pc::ItemPotKind::kNone;
  }
  return static_cast<pc::ItemPotKind>(kind);
}

uint8_t OpenItemPotSlots(const character::CharacterData& character) {
  return GetMakingSkillRecord(character, pc::kHerbalism).level > 0 ||
                 GetMakingSkillRecord(character, pc::kMining).level > 0
             ? pc::kMaxItemPotSlot
             : pc::kItemPotSlotsWithoutGather;
}

ItemPotSlot* FindItemPotSlot(std::vector<ItemPotSlot>& slots,
                             const uint8_t slot) {
  const auto found = std::ranges::find(slots, slot, &ItemPotSlot::slot);
  return found != slots.end() ? &*found : nullptr;
}

const ItemPotSlot* FindItemPotSlot(const std::span<const ItemPotSlot> slots,
                                   const uint8_t slot) {
  const auto found = std::ranges::find(slots, slot, &ItemPotSlot::slot);
  return found != slots.end() ? &*found : nullptr;
}

const wz::ItemPotLife* LifeOf(const ItemPotSlot& slot) {
  return wz::ItemPotLifeInfo::Get().Find(static_cast<int32_t>(slot.life_id));
}

const ItemPotSlot* FindBuffPot(const std::span<const ItemPotSlot> slots) {
  const auto found = std::ranges::find_if(slots, [](const ItemPotSlot& slot) {
    const wz::ItemPotLife* life = LifeOf(slot);
    return life != nullptr && !life->life();
  });
  return found != slots.end() ? &*found : nullptr;
}

bool BuffPotReaches(const uint8_t buff_slot, const int32_t direction,
                    const uint8_t slot) {
  if (direction < 0 || slot == buff_slot) {
    return false;
  }
  const int32_t side = direction % pc::kBuffPotDirectionSides;
  const int32_t range = (direction / pc::kBuffPotDirectionSides) + 1;
  const int32_t distance = int32_t{slot} - int32_t{buff_slot};
  if (side == pc::kBuffPotLeft) {
    return distance < 0 && -distance <= range;
  }
  if (side == pc::kBuffPotRight) {
    return distance > 0 && distance <= range;
  }
  return distance != 0 && std::abs(distance) <= range;
}

const ItemPotSlot* LinkedBuffPot(const std::span<const ItemPotSlot> slots,
                                 const uint8_t slot) {
  const ItemPotSlot* buff = FindBuffPot(slots);
  if (buff == nullptr) {
    return nullptr;
  }
  return BuffPotReaches(buff->slot, LifeOf(*buff)->sub_info.direction, slot)
             ? buff
             : nullptr;
}

int32_t MaxSatietyAt(const uint8_t level) {
  return ItemPotAtLevel(pc::kItemPotMaxSatiety, level);
}

int32_t SleepMinutesAt(const uint8_t level) {
  return ItemPotAtLevel(pc::kItemPotSleepMinutes, level);
}

int32_t FriendlyPerTermAt(const uint8_t level) {
  return ItemPotAtLevel(pc::kItemPotFriendlyPerTerm, level);
}

int32_t FriendlyTermMinutesAt(const uint8_t level) {
  return ItemPotAtLevel(pc::kItemPotFriendlyTermMinutes, level);
}

ItemPotRequestInfo MakeRequestInfo(const ItemPotSlot& slot,
                                   const std::span<const ItemPotSlot> slots) {
  const wz::ItemPotLife* life = LifeOf(slot);
  if (life == nullptr) {
    return {};
  }
  if (!life->life()) {
    return {.max_friendly = life->sub_info.add_friendly,
            .sleep_term = life->sub_info.add_sleep,
            .max_satiety_at_cur_level = life->sub_info.emergency_food,
            .max_friendly_per_term_at_cur_level = 0,
            .friendly_term_at_cur_level = 0,
            .consumed_pot_id = 0};
  }
  const ItemPotSlot* buff = LinkedBuffPot(slots, slot.slot);
  return {.max_friendly = pc::kItemPotMaxFriendly,
          .sleep_term = SleepMinutesAt(slot.level),
          .max_satiety_at_cur_level = MaxSatietyAt(slot.level),
          .max_friendly_per_term_at_cur_level = FriendlyPerTermAt(slot.level),
          .friendly_term_at_cur_level = FriendlyTermMinutesAt(slot.level),
          .consumed_pot_id =
              buff != nullptr ? static_cast<int32_t>(buff->life_id) : 0};
}

bool AlarmShortensSleep(const ItemPotSlot& slot,
                        const std::span<const ItemPotSlot> slots) {
  const ItemPotSlot* buff = LinkedBuffPot(slots, slot.slot);
  if (buff == nullptr) {
    return false;
  }
  const int32_t wake_up = LifeOf(*buff)->sub_info.wake_up;
  return wake_up > 0 && SleepMinutesAt(slot.level) > wake_up;
}

int64_t WakeAt(const ItemPotSlot& slot,
               const std::span<const ItemPotSlot> slots) {
  int64_t base = slot.last_sleep_start_at;
  int32_t term = SleepMinutesAt(slot.level);
  if (const ItemPotSlot* buff = LinkedBuffPot(slots, slot.slot);
      buff != nullptr) {
    const wz::ItemPotSubInfo& sub = LifeOf(*buff)->sub_info;
    if (AlarmShortensSleep(slot, slots)) {
      term = sub.wake_up;
      base = std::max(slot.last_sleep_start_at, slot.consumed_last_at);
    } else if (sub.add_sleep > 0) {
      term += sub.add_sleep;
    }
  }
  return base + (int64_t{term} * util::kMillisPerMinute);
}

uint32_t ItemPotChangeFlags(const ItemPotSlot& before,
                            const ItemPotRequestInfo& before_info,
                            const ItemPotSlot& after,
                            const ItemPotRequestInfo& after_info) {
  if (before.life_id != after.life_id ||
      before_info.max_friendly != after_info.max_friendly ||
      before_info.sleep_term != after_info.sleep_term ||
      before_info.consumed_pot_id != after_info.consumed_pot_id ||
      (before.consumed_last_at != after.consumed_last_at &&
       after_info.consumed_pot_id == 0)) {
    return pot_change::kAll;
  }
  uint32_t flags = 0;
  const auto set = [&flags](const bool changed, const uint32_t flag) {
    if (changed) {
      flags |= flag;
    }
  };
  set(before.level != after.level ||
          before_info.max_satiety_at_cur_level !=
              after_info.max_satiety_at_cur_level ||
          before_info.max_friendly_per_term_at_cur_level !=
              after_info.max_friendly_per_term_at_cur_level ||
          before_info.friendly_term_at_cur_level !=
              after_info.friendly_term_at_cur_level,
      pot_change::kLevel);
  set(before.last_state != after.last_state, pot_change::kLastState);
  set(before.satiety != after.satiety, pot_change::kSatiety);
  set(before.friendly != after.friendly, pot_change::kFriendly);
  set(before.remain_able_friendly != after.remain_able_friendly,
      pot_change::kRemainAbleFriendly);
  set(before.remain_friendly_time != after.remain_friendly_time,
      pot_change::kRemainFriendlyTime);
  set(before.maximum_inc_level != after.maximum_inc_level,
      pot_change::kMaximumIncLevel);
  set(before.maximum_inc_satiety != after.maximum_inc_satiety,
      pot_change::kMaximumIncSatiety);
  set(before.last_eat_at != after.last_eat_at, pot_change::kLastEatTime);
  set(before.last_sleep_start_at != after.last_sleep_start_at,
      pot_change::kLastSleepStartTime);
  set(before.last_dec_satiety_at != after.last_dec_satiety_at,
      pot_change::kLastDecSatietyTime);
  set(before.consumed_last_at != after.consumed_last_at, pot_change::kBuffSlot);
  return flags;
}

ItemPotSlot MakeItemPotSlot(const wz::ItemPotLife& life, const uint8_t slot,
                            const int64_t now) {
  ItemPotSlot pot;
  pot.slot = slot;
  pot.life_id = static_cast<uint32_t>(life.life_id);
  pot.last_state = std::to_underlying(ItemPotState::kGood);
  if (life.life()) {
    pot.level = pc::kItemPotStartLevel;
    pot.remain_able_friendly = FriendlyPerTermAt(pot.level);
    pot.maximum_inc_level = pot.level;
    pot.last_eat_at = now;
    pot.last_dec_satiety_at = now;
  } else {
    pot.satiety = life.sub_info.emergency_food;
    pot.friendly = life.sub_info.add_friendly;
    pot.consumed_last_at = now;
  }
  return pot;
}

bool AdvanceItemPots(std::vector<ItemPotSlot>& slots, const int64_t now,
                     util::Rng& rng, ItemPotNotices& notices) {
  bool changed = false;
  for (uint8_t index = pc::kFirstItemPotSlot; index <= pc::kMaxItemPotSlot;
       ++index) {
    const ItemPotSlot* pot = FindItemPotSlot(slots, index);
    if (pot == nullptr || !IsLifeItemPot(*pot)) {
      continue;
    }
    const size_t count = slots.size();
    changed |= AdvanceLifeItemPot(slots, index, now, rng, notices);
    changed |= slots.size() != count;
  }
  return changed;
}

ItemPotFeed ApplyFeed(std::vector<ItemPotSlot>& slots, const uint8_t slot_index,
                      const int32_t satiety, const int64_t now) {
  ItemPotFeed feed;
  ItemPotSlot* pot = FindItemPotSlot(slots, slot_index);
  const wz::ItemPotLife* life = LifeOf(*pot);
  const bool atrophied = !IsNotDegrade(*pot);
  pot->satiety = std::min(pot->satiety + satiety, MaxSatietyAt(pot->level));
  pot->last_dec_satiety_at = now;
  SetItemPotState(*pot, ItemPotStateForSatiety(pot->satiety));
  const ItemPotSlot* heart = LinkedBuffPot(slots, slot_index);
  if (atrophied) {
    feed.result = ItemPotFeedResult::kAtrophied;
  } else if (heart != nullptr && LifeOf(*heart)->sub_info.add_friendly > 0 &&
             heart->friendly > 0) {
    feed.result = ItemPotFeedResult::kBuffFriendly;
    pot->friendly = std::min(pot->friendly + pc::kItemPotFeedFriendly,
                             pc::kItemPotMaxFriendly);
    const uint8_t heart_index = heart->slot;
    ItemPotSlot* charges = FindItemPotSlot(slots, heart_index);
    if (--charges->friendly <= 0) {
      EraseItemPotSlot(slots, heart_index);
    }
    pot = FindItemPotSlot(slots, slot_index);
  } else if (pot->remain_able_friendly > 0) {
    pot->friendly = std::min(pot->friendly + pc::kItemPotFeedFriendly,
                             pc::kItemPotMaxFriendly);
    pot->last_eat_at = now;
    if (--pot->remain_able_friendly == 0) {
      pot->remain_friendly_time = FriendlyTermMinutesAt(pot->level);
    }
  } else {
    feed.result = ItemPotFeedResult::kOverfed;
  }
  if (pot->level == pot->maximum_inc_level) {
    pot->maximum_inc_satiety = std::max(pot->maximum_inc_satiety, pot->satiety);
  }
  if (pot->satiety < MaxSatietyAt(pot->level)) {
    return feed;
  }
  if (pot->level < pot->maximum_inc_level) {
    ++pot->level;
    pot->satiety = 0;
    feed.regrew = true;
  } else if (pot->level >= life->max_level) {
    SetItemPotState(*pot, ItemPotState::kComplete);
    feed.completed = true;
  } else {
    SetItemPotState(*pot, ItemPotState::kSleep);
    pot->last_sleep_start_at = now;
    feed.slept = true;
  }
  return feed;
}

int32_t GetHarvestReward(const int32_t life_id, const int32_t character_level,
                         const int32_t friendly) {
  const pc::ItemPotKind kind = GetItemPotKind(life_id);
  if (kind != pc::ItemPotKind::kHerb && kind != pc::ItemPotKind::kMine) {
    return 0;
  }
  const size_t kind_index = kind == pc::ItemPotKind::kHerb ? 0 : 1;
  size_t level_band = 0;
  if (character_level >= pc::kItemPotHighRewardLevel) {
    level_band = 2;
  } else if (character_level >= pc::kItemPotMidRewardLevel) {
    level_band = 1;
  }
  size_t friendly_band = 0;
  if (friendly >= pc::kItemPotHighRewardFriendly) {
    friendly_band = 2;
  } else if (friendly >= pc::kItemPotMidRewardFriendly) {
    friendly_band = 1;
  }
  return pc::kItemPotHarvestRewards.at(kind_index)
      .at(level_band)
      .at(friendly_band);
}

}  // namespace lonems::game::profession
