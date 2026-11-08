#include "game/pet/pet.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/character/character_data.h"
#include "game/inventory/inventory.h"
#include "net/packet.h"
#include "wz/item_info.h"
#include "wz/pet_info.h"

namespace lonems::game::pet {

namespace {

// CPet::SendDropPickUpRequest 0xBC2330 adds a check trailer on these drop ids
constexpr uint32_t kPickUpTrailerDropDivisor = 13;
// The pickup u16 x, u16 y and two u32 checks of the trailer
constexpr size_t kPickUpTrailerBytes = 12;
// FindProperPetToEatFood 0x148EC60: id / 1000 == 5249 feeds any pet
constexpr int32_t kAnyPetFoodGroup = 5249;
// CP 172 type 28 gate: 0x14 needs bit 1, bit 2 needs bit 4
constexpr uint16_t kNeedsPickUpSkills = 0x14;
constexpr uint16_t kPickUpSkill = 0x1;
constexpr uint16_t kNeedsSweepSkill = 0x2;
constexpr uint16_t kSweepSkill = 0x4;

// is_pet_auto_buff_skill 0xC69B20, emulated over every known skill id
constexpr std::array<int32_t, 216> kPetAutoBuffSkills = {
    1001003,  1101004,   1101006,   1101013,   1121000,   1201004,   1211011,
    1221000,  1221015,   1301004,   1301006,   1301007,   1311015,   1321000,
    2001002,  2101001,   2101008,   2111008,   2121000,   2121004,   2201001,
    2201010,  2211008,   2221000,   2221004,   2301003,   2301004,   2301008,
    2311003,  2321000,   2321004,   2321005,   3101002,   3101004,   3121000,
    3121002,  3121007,   3201002,   3201004,   3221000,   3221002,   3221006,
    4001005,  4101003,   4111002,   4111009,   4121000,   4121014,   4201002,
    4201009,  4201011,   4211008,   4221000,   4301003,   4311005,   4311009,
    4331002,  4341000,   4341007,   5081023,   5101006,   5101011,   5111010,
    5121000,  5121009,   5121015,   5201003,   5201008,   5211009,   5221000,
    5221018,  5221054,   5301002,   5301003,   5320008,   5321005,   5321010,
    5701013,  5711024,   5721000,   5721054,   5721066,   11001021,  11001022,
    11101023, 11101024,  11111024,  11121000,  11121006,  11121054,  12001001,
    12001002, 12101000,  12101004,  12101005,  12101023,  12101024,  12111023,
    12121000, 13001022,  13101023,  13101024,  13111023,  13120008,  13121000,
    13121004, 13121005,  14001007,  14001022,  14101002,  14101022,  14111000,
    14111007, 14111025,  14121000,  15001022,  15101022,  15111023,  15111024,
    15121000, 15121005,  21001003,  21101006,  21111001,  21111012,  21121000,
    22111001, 22131001,  22131002,  22141002,  22151003,  22161004,  22171000,
    22171004, 22181000,  22181003,  22181004,  23101002,  23101003,  23111004,
    23111005, 23121004,  23121005,  24101005,  24111003,  24111005,  24121004,
    24121008, 25121108,  27001004,  27101004,  27111005,  27111006,  27121005,
    27121006, 27121009,  31001001,  31111004,  31121002,  31121004,  31201002,
    31201003, 31211003,  31211004,  31221004,  31221008,  32101005,  32121007,
    32121056, 33101003,  33101005,  33101012,  33111007,  33121004,  33121007,
    33121013, 35101006,  35111016,  35121007,  36101003,  36101004,  36121004,
    36121008, 41101003,  41101005,  41121003,  41121005,  42101003,  42101004,
    42111006, 42121006,  42121008,  51101003,  51101004,  51111003,  51111004,
    51121004, 51121005,  61101004,  61111003,  61111004,  61121009,  61121014,
    65001002, 65101002,  65111003,  65111004,  65121004,  65121009,  80011032,
    80011068, 100001268, 110001511, 112111007, 112111008, 112111009,
};

}  // namespace

bool PetDropPickUpRequest::Decode(net::InPacket& packet) {
  pet_index = packet.Decode4();
  field_key = packet.Decode1();
  static_cast<void>(packet.Decode4());
  x = static_cast<int16_t>(packet.Decode2());
  y = static_cast<int16_t>(packet.Decode2());
  drop_id = packet.Decode4();
  static_cast<void>(packet.Decode4());
  const size_t trailer =
      drop_id % kPickUpTrailerDropDivisor == 0 ? kPickUpTrailerBytes : 0;
  return !packet.failed() && packet.remaining() == trailer;
}

PetLife GetPetLife(const item::ItemSlotPet& pet, const int64_t now_millis) {
  const wz::PetTemplate* pet_template =
      wz::PetInfo::Get().GetPet(pet.base.item_id);
  if (pet_template == nullptr) {
    return PetLife::kDead;
  }
  if (pet_template->limited_life > 0) {
    return pet.remain_life > 0 ? PetLife::kAlive : PetLife::kDead;
  }
  if (pet_template->life == 0) {
    return PetLife::kNeverDies;
  }
  if (pet.date_dead == 0) {
    return PetLife::kDead;
  }
  return pet.date_dead <= now_millis ? PetLife::kExpired : PetLife::kAlive;
}

bool IsDead(const item::ItemSlotPet& pet, const int64_t now_millis) {
  const PetLife life = GetPetLife(pet, now_millis);
  return life == PetLife::kExpired || life == PetLife::kDead;
}

uint8_t GetLevelForTameness(const int32_t tameness) {
  const auto steps =
      std::ranges::upper_bound(constants::kPetClosenessTable, tameness) -
      constants::kPetClosenessTable.begin();
  return static_cast<uint8_t>(steps + 1);
}

bool IsAcceptedFood(const int32_t pet_item_id, const int32_t food_item_id) {
  if (food_item_id / 1000 == kAnyPetFoodGroup) {
    return true;
  }
  const wz::PetInfo& info = wz::PetInfo::Get();
  const wz::PetFood* food = info.GetFood(food_item_id);
  return food != nullptr &&
         std::ranges::contains(info.food_pets(*food), pet_item_id);
}

std::optional<uint8_t> FindProperPetToEatFood(
    const character::CharacterData& character, const PetSlots& pets,
    const std::optional<int32_t> food_item_id) {
  std::optional<uint8_t> best;
  int32_t best_repleteness = 0;
  for (size_t slot = 0; slot < pets.size(); ++slot) {
    if (!pets[slot]) {
      continue;
    }
    const item::ItemSlotPet* pet =
        inventory::FindActivePet(character, static_cast<int32_t>(slot));
    if (pet == nullptr ||
        (food_item_id && !IsAcceptedFood(pet->base.item_id, *food_item_id))) {
      continue;
    }
    if (!best || std::cmp_less(pet->repleteness, best_repleteness)) {
      best = static_cast<uint8_t>(slot);
      best_repleteness = pet->repleteness;
    }
  }
  return best;
}

PetSkillChange GetPetSkillChange(const wz::ItemTemplate& item) {
  return {.mask = wz::GetPetSkillBits(item), .add = item.add() != 0};
}

bool CanChangePetSkill(const item::ItemSlotPet& pet,
                       const wz::PetTemplate& pet_template,
                       const PetSkillChange& change, const int64_t now_millis) {
  const uint16_t held = pet.pet_skill & change.mask;
  if (change.mask == 0 || (change.add ? held != 0 : held != change.mask) ||
      pet_template.no_scroll) {
    return false;
  }
  const auto after = static_cast<uint16_t>(
      change.add ? pet.pet_skill | change.mask : pet.pet_skill & ~change.mask);
  return ((after & kNeedsPickUpSkills) == 0 || (after & kPickUpSkill) != 0) &&
         ((after & kNeedsSweepSkill) == 0 || (after & kSweepSkill) != 0) &&
         !IsDead(pet, now_millis);
}

bool CanPickUpItem(const item::ItemSlotPet& pet, const wz::ItemTemplate& item) {
  return (HasSkill(pet, PetSkill::kPickUpItem) ||
          HasSkill(pet, PetSkill::kPickUpAll)) &&
         item.pick_up_block() == 0 && item.not_pick_up_by_pet() == 0 &&
         item.spec_not_pickup_by_pet() == 0;
}

bool IsPetAutoBuffSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kPetAutoBuffSkills, skill_id);
}

}  // namespace lonems::game::pet
