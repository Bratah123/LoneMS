#ifndef LONEMS_NET_PACKETS_PET_PET_PACKET_H_
#define LONEMS_NET_PACKETS_PET_PET_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/item/item_slot.h"
#include "game/pet/pet.h"
#include "net/packet.h"

namespace lonems::net::packets::pet {

// CPet::Init 0xBC6A80
void EncodePetInit(OutPacket& packet, const game::pet::Pet& pet,
                   const game::item::ItemSlotPet& item);

// LP 488 on
[[nodiscard]] OutPacket PetActivated(uint32_t character_id,
                                     const game::pet::Pet& pet,
                                     const game::item::ItemSlotPet& item);
// LP 488 off, to the field
[[nodiscard]] OutPacket PetDeactivated(uint32_t character_id, uint8_t slot,
                                       game::pet::PetLeaveReason reason);
// LP 489: rebuilds a slot after its template changed
[[nodiscard]] OutPacket PetReinitialize(uint32_t character_id,
                                        const game::pet::Pet& pet,
                                        const game::item::ItemSlotPet& item);
// LP 491: the path as the client sent it
[[nodiscard]] OutPacket PetMove(uint32_t character_id, uint8_t slot,
                                std::span<const uint8_t> raw_path);
// LP 492
[[nodiscard]] OutPacket PetAction(uint32_t character_id, uint8_t slot,
                                  uint8_t type, uint8_t action,
                                  std::string_view chat);
// LP 494
[[nodiscard]] OutPacket PetNameChanged(uint32_t character_id, uint8_t slot,
                                       std::string_view name);
// LP 495, to the owner
[[nodiscard]] OutPacket PetLoadExceptionList(
    uint32_t character_id, uint8_t slot, const game::item::ItemSlotPet& item);
// LP 496
[[nodiscard]] OutPacket PetHueChanged(uint32_t character_id, uint8_t slot,
                                      int32_t hue);
// LP 497
[[nodiscard]] OutPacket PetModified(uint32_t character_id, uint8_t slot,
                                    const game::item::ItemSlotPet& item);
// LP 498 mode 1, which clears CPet+252 on every path
[[nodiscard]] OutPacket PetInteractionResult(uint32_t character_id,
                                             uint8_t slot, uint8_t index,
                                             bool success);
// LP 498 mode 2
[[nodiscard]] OutPacket PetFoodResult(uint32_t character_id, uint8_t slot,
                                      bool success, int32_t food_item_id);
// LP 122: the eat sound, or string 4578 with no slot
[[nodiscard]] OutPacket CashPetFoodSuccess(uint8_t slot);
[[nodiscard]] OutPacket CashPetFoodFailed();
// LP 123, which unlocks
[[nodiscard]] OutPacket CashPetPickUpOnOffResult(bool on, bool success);
// LP 124, which only unlocks
[[nodiscard]] OutPacket CashPetSkillSettingResult();
// LP 126
[[nodiscard]] OutPacket CashPetDyeingResult(bool success, int64_t cash_item_sn);
// LP 589
[[nodiscard]] OutPacket UserPetSkillChanged(int64_t cash_item_sn, bool add,
                                            uint16_t skill);
// LP 661, -> CUserLocal+55248 pet template and +55252 time
[[nodiscard]] OutPacket UserGiantPetBuff(uint8_t slot, int32_t time);

}  // namespace lonems::net::packets::pet

#endif  // LONEMS_NET_PACKETS_PET_PET_PACKET_H_
