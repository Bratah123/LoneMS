#ifndef LONEMS_GAME_PET_PET_H_
#define LONEMS_GAME_PET_PET_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "game/constants/companion/pet_constants.h"
#include "game/item/item_slot.h"
#include "wz/pet_info.h"

namespace lonems::net {
class InPacket;
}  // namespace lonems::net

namespace lonems::wz {
class ItemTemplate;
}  // namespace lonems::wz

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::pet {

using PetClock = std::chrono::steady_clock;
using wz::PetSkill;

// Client CPet, the live actor. Every saved value stays on the ItemSlotPet
struct Pet {
  int64_t cash_item_sn = 0;
  uint8_t slot = 0;
  int16_t x = 0;
  int16_t y = 0;
  uint16_t foothold = 0;
  uint8_t move_action = 0;
  int32_t hunger_updates = 0;
  PetClock::time_point next_interaction_at;
  PetClock::time_point last_action_at;
};

// CP 172 type 17 gate: 4 to 12 bytes
inline constexpr size_t kPetNameMinBytes = 4;
inline constexpr size_t kPetNameMaxBytes = 12;
// IsPossiblePickUp 0x6BE290: nAttribute bit 2 is pick-up off
inline constexpr int16_t kPetAttributePickUpOff = 2;

using PetSlots = std::array<std::optional<Pet>, constants::kPetSlotCount>;

// CUserLocal::OnPetActivated 0x14CA030 u8 reason of LP 488 off
enum class PetLeaveReason : uint8_t {
  kNone = 0,
  kLostSight = 1,
  kLifeEnded = 2,
  kNotAllowed = 3,
  kFollowing = 4,
};

// CPet::OnActionCommand 0xBC7BD0 first u8
enum class PetActionCommandMode : uint8_t {
  kInteraction = 1,
  kFood = 2,
};

// CPet::ShowEffect 0xBC44C0
enum class PetEffect : uint8_t {
  kLevelUp = 0,
  kTeleport = 1,
  kWarp = 2,
  kGiveBuff = 3,
  kEvolution = 4,
};

// CPet::SendDropPickUpRequest 0xBC2330
struct PetDropPickUpRequest {
  uint32_t pet_index = 0;
  uint8_t field_key = 0;
  int16_t x = 0;
  int16_t y = 0;
  uint32_t drop_id = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// LoadPetSkillChangeInfo 0x946010: what a 519xxxx item does
struct PetSkillChange {
  uint16_t mask = 0;
  bool add = false;
};

[[nodiscard]] constexpr bool HasSkill(const item::ItemSlotPet& pet,
                                      const PetSkill skill) {
  return (pet.pet_skill & std::to_underlying(skill)) != 0;
}

// is_pet_food_item 0x6D9630
[[nodiscard]] constexpr bool IsPetFoodItem(const int32_t item_id) {
  return item_id / 10000 == 212;
}
// is_pet_skill_change_item 0x5B18D0
[[nodiscard]] constexpr bool IsPetSkillChangeItem(const int32_t item_id) {
  return item_id / 10000 == 519;
}
// get_consume_cash_item_type 0x55AD60 type 31
[[nodiscard]] constexpr bool IsCashPetFoodItem(const int32_t item_id) {
  return item_id / 10000 == 524;
}
// get_consume_cash_item_type 0x55AD60 type 17
[[nodiscard]] constexpr bool IsPetNameItem(const int32_t item_id) {
  return item_id / 10000 == 517 && item_id % 10000 == 0;
}
// get_consume_cash_item_type 0x55AD60 type 122
[[nodiscard]] constexpr bool IsPetDyeItem(const int32_t item_id) {
  return item_id / 1000 == 5781;
}

enum class PetLife : uint8_t {
  kNeverDies,
  kAlive,
  // A mortal pet past its date: the client shows it alive until date_dead is 0
  kExpired,
  kDead,
};

// GW_ItemSlotPet::IsDead 0x6C1FE0 on stored values: date 0 is the 2079 date
[[nodiscard]] PetLife GetPetLife(const item::ItemSlotPet& pet,
                                 int64_t now_millis);
// Dead or expired
[[nodiscard]] bool IsDead(const item::ItemSlotPet& pet, int64_t now_millis);
[[nodiscard]] uint8_t GetLevelForTameness(int32_t tameness);
// FindProperPetToEatFood 0x148EC60 food test: 5249xxx feeds any pet
[[nodiscard]] bool IsAcceptedFood(int32_t pet_item_id, int32_t food_item_id);
// 0x148EC60: the hungriest pet, CP 164 passes no food so any pet eats it
[[nodiscard]] std::optional<uint8_t> FindProperPetToEatFood(
    const character::CharacterData& character, const PetSlots& pets,
    std::optional<int32_t> food_item_id);
[[nodiscard]] PetSkillChange GetPetSkillChange(const wz::ItemTemplate& item);
// CP 172 type 28 gates of SendConsumeCashItemUseRequest 0x16B4700
[[nodiscard]] bool CanChangePetSkill(const item::ItemSlotPet& pet,
                                     const wz::PetTemplate& pet_template,
                                     const PetSkillChange& change,
                                     int64_t now_millis);
// TryPickUpDropByPet 0x6F0A10 item test
[[nodiscard]] bool CanPickUpItem(const item::ItemSlotPet& pet,
                                 const wz::ItemTemplate& item);
// is_pet_auto_buff_skill 0xC69B20
[[nodiscard]] bool IsPetAutoBuffSkill(int32_t skill_id);

}  // namespace lonems::game::pet

#endif  // LONEMS_GAME_PET_PET_H_
