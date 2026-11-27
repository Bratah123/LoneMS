#ifndef LONEMS_USER_COMPANION_USER_PETS_H_
#define LONEMS_USER_COMPANION_USER_PETS_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/constants/companion/pet_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/pet/pet.h"
#include "game/shop/shop.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

// A tester's edit of one pet's item. Unset values stay
struct PetStatEdit {
  std::optional<uint8_t> level;
  std::optional<int16_t> tameness;
  std::optional<uint8_t> repleteness;
  std::optional<int64_t> date_dead;
  std::optional<uint16_t> skill;
  std::optional<int16_t> giant_rate;
};

class UserPets {
 public:
  explicit UserPets(User& user);
  UserPets(const UserPets&) = delete;
  UserPets& operator=(const UserPets&) = delete;
  UserPets(UserPets&&) = delete;
  UserPets& operator=(UserPets&&) = delete;
  ~UserPets() = default;

  // Client CUser+36052, the pets out in this field. Slots keep their gaps
  [[nodiscard]] const game::pet::PetSlots& slots() const { return pets_; }
  [[nodiscard]] game::pet::Pet* FindPet(uint32_t slot);
  // The pet in the cash tab with that SN, a walk of at most 96 slots
  [[nodiscard]] const game::inventory::InventoryItem* FindPetItem(
      int64_t cash_item_sn) const;
  [[nodiscard]] const game::item::ItemSlotPet* FindOutPetItem(uint32_t slot);
  // CP 236 and CP 177, always answered by LP 42
  void OnActivatePetRequest(int16_t position);
  void OnDestroyPetItemRequest(int64_t cash_item_sn);
  // CP 164 with no index, CP 491 with one, always answered by LP 42
  void OnPetFoodItemUseRequest(std::optional<uint32_t> pet_index,
                               int16_t position, int32_t item_id);
  void OnPetAction(uint32_t pet_index, uint8_t type, uint8_t action,
                   std::string_view chat,
                   std::chrono::steady_clock::time_point now);
  // Every path sends LP 498 mode 1 or the pet ignores commands
  void OnPetInteractionRequest(uint32_t pet_index, uint8_t index, uint8_t mode,
                               std::chrono::steady_clock::time_point now);
  // Always answered by LP 42
  void OnPetStatChangeItemUseRequest(int16_t position, int32_t item_id,
                                     std::chrono::steady_clock::time_point now);
  // CP 174 flag 0, always answered by LP 123
  void OnCashPetPickUpOnOffRequest(bool on);
  // Always answered by LP 124
  void OnCashPetSkillSettingRequest(uint32_t skill, bool on);
  void OnRegisterPetAutoBuffRequest(uint32_t slot, int32_t skill_id,
                                    bool stolen);
  // A pet that is out holds the skill as the buff it recasts
  [[nodiscard]] bool HasAutoBuffSkill(int32_t skill_id) const;
  // CUser::OnEffect 0x14659E0 type 51, in place of the cast the user shows
  void ShowPetBuffEffect(std::chrono::steady_clock::time_point now);
  void OnUpdatePetExceptionListRequest(uint32_t pet_index,
                                       std::span<const int32_t> items);
  void OnPetOpenShop(uint32_t pet_index,
                     const std::shared_ptr<const game::shop::ShopInfo>& shops);
  // CP 172 after its LP 240, so each ends in LP 42 byte 0
  void OnCashPetFoodUse(int16_t position, int32_t item_id);
  void OnCashPetRename(int16_t position, int32_t item_id, int64_t cash_item_sn,
                       std::string_view name);
  void OnCashPetSkillChange(int16_t position, int32_t item_id,
                            int64_t cash_item_sn);
  void OnCashPetDye(int16_t position, int32_t item_id, int64_t cash_item_sn,
                    int32_t hue);
  // The cash position of a Premium Water of Life, else of a Water of Life
  [[nodiscard]] std::optional<int16_t> FindPetLifeItem() const;
  [[nodiscard]] bool RevivePet(int64_t cash_item_sn, int32_t life_item_id);
  [[nodiscard]] bool EvolvePet(int64_t cash_item_sn);
  [[nodiscard]] bool GainPetTameness(uint32_t slot, int32_t amount);
  // !pet commands. Each set value replaces the stored one, skill toggles
  [[nodiscard]] bool SetPetStat(uint32_t slot, const PetStatEdit& edit);
  // Field::AddUser: rebuilds the slots from the items, before the user shows
  void PlacePets();
  // Field::AddUser, after the enter packets: LP 488 to the owner
  void OnPetsEnteredField();
  // Field tick: hunger and life, at most once per kPetUpdateInterval
  void UpdatePets(std::chrono::steady_clock::time_point now);

 private:
  User& user_;
  [[nodiscard]] game::pet::Pet MakePet(int64_t cash_item_sn,
                                       uint8_t slot) const;
  // Applies edit to the pet's item and marks it dirty. Its cash position
  template <typename Edit>
  std::optional<int16_t> EditPetItem(int64_t cash_item_sn, const Edit& edit);
  // Clears the item's state and sends LP 488 off. The caller sends LP 42
  void LeavePet(uint8_t slot, game::pet::PetLeaveReason reason);
  void SendPetEffect(uint8_t slot, game::pet::PetEffect effect);
  // True on a level up. There is no level down
  [[nodiscard]] static bool GivePetTameness(game::item::ItemSlotPet& item,
                                            int32_t amount);
  // Eats one food with the pet's new values in the same LP 42
  [[nodiscard]] bool FeedPet(uint8_t slot, game::inventory::InventoryType tab,
                             int16_t position, int32_t food_item_id,
                             bool excl_request_sent);
  game::pet::PetSlots pets_;
  std::chrono::steady_clock::time_point next_pet_update_at_;
  // The pets PlacePets ended, which OnPetsEnteredField tells the client
  std::array<int16_t, game::constants::kPetSlotCount> pet_resends_{};
  size_t pet_resend_count_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMPANION_USER_PETS_H_
