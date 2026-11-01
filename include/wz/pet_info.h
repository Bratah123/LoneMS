#ifndef LONEMS_WZ_PET_INFO_H_
#define LONEMS_WZ_PET_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class ItemInfo;
class ItemTemplate;

// usPetSkill bits, CPetTemplate::GetSkillCode 0x13347F0
enum class PetSkill : uint16_t {
  kPickUpItem = 0x1,
  kLongRange = 0x2,
  kSweepForDrop = 0x4,
  kIgnorePickUp = 0x8,
  kPickUpAll = 0x10,
  kConsumeHp = 0x20,
  kConsumeMp = 0x40,
  kAutoBuff = 0x80,
  kSmartPet = 0x100,
  kGiantPet = 0x200,
  kShop = 0x400,
  kRecall = 0x800,
  kAutoSpeaking = 0x1000,
  kConsumeCure = 0x2000,
};

// One Item.wz/Pet interact entry, CPetTemplate +104
struct PetInteraction {
  int32_t l0 = 0;
  int32_t l1 = 0;
  int32_t prob = 0;
  int32_t inc = 0;
};

// One evol<n> / evolProb<n> pair
struct PetEvolution {
  int32_t pet_item_id = 0;
  int32_t prob = 0;
};

// Item.wz/Pet/<id>.img, CPetTemplate::RegisterPet 0xBCB730
struct PetTemplate {
  int32_t item_id = 0;
  int32_t hungry = 0;
  // Days, 0 is immortal (CItemInfo::IsImmortalPet 0x962030)
  int32_t life = 0;
  // Seconds, CItemInfo::IsLimitedLifePet 0x961F00
  int32_t limited_life = 0;
  bool multi_pet = false;
  bool no_scroll = false;
  bool no_revive = false;
  // The skills a new pet starts with, as usPetSkill bits
  uint16_t skills = 0;
  // Image action nodes, CPet::DoAction 0xBC73A0 reads past them unchecked
  uint16_t action_count = 0;
  int32_t evol_req_item_id = 0;
  int32_t evol_req_pet_level = 0;
  uint32_t interaction_offset = 0;
  uint32_t interaction_count = 0;
  uint32_t evolution_offset = 0;
  uint32_t evolution_count = 0;
};

// Consume/0212 and Cash/0524, CItemInfo::RegisterPetFoodItem 0x960770
struct PetFood {
  int32_t item_id = 0;
  int32_t inc_repleteness = 0;
  int32_t inc_tameness = 0;
  uint32_t pet_offset = 0;
  uint32_t pet_count = 0;
};

// CPetTemplate::GetSkillCode 0x13347F0 over the item's pet skill keys
[[nodiscard]] uint16_t GetPetSkillBits(const ItemTemplate& item);

class PetInfo {
 public:
  [[nodiscard]] static PetInfo Load(const ItemInfo& items);
  [[nodiscard]] static const PetInfo& Get();

  [[nodiscard]] const PetTemplate* GetPet(int32_t item_id) const;
  [[nodiscard]] const PetFood* GetFood(int32_t item_id) const;
  [[nodiscard]] std::span<const PetInteraction> interactions(
      const PetTemplate& pet) const {
    return std::span(interactions_)
        .subspan(pet.interaction_offset, pet.interaction_count);
  }
  [[nodiscard]] std::span<const PetEvolution> evolutions(
      const PetTemplate& pet) const {
    return std::span(evolutions_)
        .subspan(pet.evolution_offset, pet.evolution_count);
  }
  [[nodiscard]] std::span<const int32_t> food_pets(const PetFood& food) const {
    return std::span(food_pets_).subspan(food.pet_offset, food.pet_count);
  }
  [[nodiscard]] size_t pet_count() const { return pets_.size(); }
  [[nodiscard]] size_t food_count() const { return foods_.size(); }

 private:
  // Both sorted by item id
  std::vector<PetTemplate> pets_;
  std::vector<PetFood> foods_;
  std::vector<PetInteraction> interactions_;
  std::vector<PetEvolution> evolutions_;
  std::vector<int32_t> food_pets_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_PET_INFO_H_
