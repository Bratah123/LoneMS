#include "wz/pet_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr int32_t kItemCategoryDivisor = 10'000;
// is_pet_food_item 0x6D9630 and get_consume_cash_item_type case 524
constexpr int32_t kPetFoodCategory = 212;
constexpr int32_t kCashPetFoodCategory = 524;
constexpr std::string_view kPetFolder = "Pet";
// Pet image nodes that are data, every other node is an action
constexpr std::array<std::string_view, 4> kPetNonActionNodes = {
    "info", "interact", "food", "slang"};

std::optional<int32_t> ParseIndex(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

template <typename T, typename Key>
const T* FindSorted(const std::vector<T>& values, const int32_t id, Key key) {
  const auto found = std::ranges::lower_bound(values, id, {}, key);
  return found != values.end() && std::invoke(key, *found) == id ? &*found
                                                                 : nullptr;
}

uint16_t CountActions(const ItemTemplate& item) {
  uint16_t count = 0;
  for (const WzProperty node : item.property()) {
    if (!std::ranges::contains(kPetNonActionNodes, node.name())) {
      ++count;
    }
  }
  return count;
}

std::vector<PetInteraction> ReadInteractions(const ItemTemplate& item) {
  std::vector<PetInteraction> entries;
  for (const WzProperty entry : item.property()["interact"]) {
    const std::optional<int32_t> index = ParseIndex(entry.name());
    if (!index || *index < 0) {
      continue;
    }
    if (std::cmp_greater_equal(*index, entries.size())) {
      entries.resize(static_cast<size_t>(*index) + 1);
    }
    entries[static_cast<size_t>(*index)] = {.l0 = entry.GetInt("l0", 0),
                                            .l1 = entry.GetInt("l1", 0),
                                            .prob = entry.GetInt("prob", 0),
                                            .inc = entry.GetInt("inc", 0)};
  }
  return entries;
}

std::array<PetEvolution, 5> ReadEvolutions(const ItemTemplate& item) {
  return {PetEvolution{.pet_item_id = item.evol1(), .prob = item.evol_prob1()},
          PetEvolution{.pet_item_id = item.evol2(), .prob = item.evol_prob2()},
          PetEvolution{.pet_item_id = item.evol3(), .prob = item.evol_prob3()},
          PetEvolution{.pet_item_id = item.evol4(), .prob = item.evol_prob4()},
          PetEvolution{.pet_item_id = item.evol5(), .prob = item.evol_prob5()}};
}

}  // namespace

uint16_t GetPetSkillBits(const ItemTemplate& item) {
  uint32_t bits = 0;
  const auto set = [&bits](const int32_t value, const PetSkill skill) {
    bits |= value != 0 ? static_cast<uint32_t>(skill) : 0;
  };
  set(item.pickup_item(), PetSkill::kPickUpItem);
  set(item.long_range(), PetSkill::kLongRange);
  set(item.drop_sweep() | item.sweep_for_drop(), PetSkill::kSweepForDrop);
  set(item.ignore_pickup(), PetSkill::kIgnorePickUp);
  set(item.pickup_all(), PetSkill::kPickUpAll);
  set(item.consume_hp(), PetSkill::kConsumeHp);
  set(item.consume_mp(), PetSkill::kConsumeMp);
  set(item.auto_buff(), PetSkill::kAutoBuff);
  set(item.smart_pet(), PetSkill::kSmartPet);
  set(item.giant_pet(), PetSkill::kGiantPet);
  set(item.shop(), PetSkill::kShop);
  set(item.recall(), PetSkill::kRecall);
  set(item.auto_speaking(), PetSkill::kAutoSpeaking);
  set(item.consume_cure(), PetSkill::kConsumeCure);
  return static_cast<uint16_t>(bits);
}

PetInfo PetInfo::Load(const ItemInfo& items) {
  PetInfo info;
  for (const ItemTemplate& item : items.items()) {
    const int32_t category = item.item_id() / kItemCategoryDivisor;
    if (item.category() == kPetFolder) {
      const std::vector<PetInteraction> interactions = ReadInteractions(item);
      PetTemplate pet{
          .item_id = item.item_id(),
          .hungry = item.hungry(),
          .life = item.life(),
          .limited_life = item.limited_life(),
          .multi_pet = item.multi_pet() != 0,
          .no_scroll = item.no_scroll() != 0,
          .no_revive = item.no_revive() != 0,
          .skills = GetPetSkillBits(item),
          .action_count = CountActions(item),
          .evol_req_item_id = item.evol_req_item_id(),
          .evol_req_pet_level = item.evol_req_pet_lvl(),
          .interaction_offset =
              static_cast<uint32_t>(info.interactions_.size()),
          .interaction_count = static_cast<uint32_t>(interactions.size()),
          .evolution_offset = static_cast<uint32_t>(info.evolutions_.size()),
          .evolution_count = 0};
      info.interactions_.insert(info.interactions_.end(), interactions.begin(),
                                interactions.end());
      if (item.evol() != 0) {
        for (const PetEvolution& evolution : ReadEvolutions(item)) {
          if (evolution.pet_item_id != 0 && evolution.prob > 0) {
            info.evolutions_.push_back(evolution);
            ++pet.evolution_count;
          }
        }
      }
      info.pets_.push_back(pet);
    } else if (category == kPetFoodCategory ||
               category == kCashPetFoodCategory) {
      PetFood food{.item_id = item.item_id(),
                   .inc_repleteness = item.spec_inc_repleteness(),
                   .inc_tameness = item.spec_inc_tameness(),
                   .pet_offset = static_cast<uint32_t>(info.food_pets_.size()),
                   .pet_count = 0};
      for (const WzProperty entry : item.spec()) {
        if (ParseIndex(entry.name())) {
          info.food_pets_.push_back(entry.GetInt(0));
          ++food.pet_count;
        }
      }
      info.foods_.push_back(food);
    }
  }
  if (info.pets_.empty()) {
    throw std::runtime_error("Item.wz has no pets");
  }
  std::ranges::sort(info.pets_, {}, &PetTemplate::item_id);
  std::ranges::sort(info.foods_, {}, &PetFood::item_id);
  info.pets_.shrink_to_fit();
  info.foods_.shrink_to_fit();
  info.interactions_.shrink_to_fit();
  info.evolutions_.shrink_to_fit();
  info.food_pets_.shrink_to_fit();
  return info;
}

const PetInfo& PetInfo::Get() { return GameData::Get().pet_info(); }

const PetTemplate* PetInfo::GetPet(const int32_t item_id) const {
  return FindSorted(pets_, item_id, &PetTemplate::item_id);
}

const PetFood* PetInfo::GetFood(const int32_t item_id) const {
  return FindSorted(foods_, item_id, &PetFood::item_id);
}

}  // namespace lonems::wz
