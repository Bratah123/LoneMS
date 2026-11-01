#include "net/packets/pet/pet_packet.h"

#include <cstdint>
#include <span>
#include <string_view>

#include "game/item/item_slot.h"
#include "game/pet/pet.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::pet {

namespace {

using game::pet::PetActionCommandMode;

// CUserLocal::OnPetActivated 0x14CA030 second u8
constexpr uint8_t kPetOn = 1;
constexpr uint8_t kPetOff = 0;
// OnPetActivated 0x14CA030 third u8: 0 opens the Cloy tutorial dialogs
constexpr uint8_t kPetNoTutorial = 1;
// CPet::Init 0xBC6A80 -> +244, nonzero only for a transformed action pet
constexpr uint8_t kNoPetTransform = 0;
// CPet::Init 0xBC6A80 -> +248, read by no pet flow traced
constexpr uint8_t kUnknownPetReinforced = 0;
// CUser::OnPetReinitialize 0x141F770 u8: 0 destroys the slot's pet first
constexpr uint8_t kReplacePet = 0;
// CPet::OnActionCommand 0xBC7BD0: 1 or 2 with success plays no action
constexpr uint8_t kPetNoCommandExtra = 0;

// CWvsContext::OnCashPetFoodResult 0x16D5370: 0 eats, 1 shows string 4578
constexpr uint8_t kCashPetFoodEaten = 0;
constexpr uint8_t kCashPetFoodRefused = 1;

}  // namespace

void EncodePetInit(OutPacket& packet, const game::pet::Pet& pet,
                   const game::item::ItemSlotPet& item) {
  packet.Encode4(static_cast<uint32_t>(item.base.item_id));
  packet.EncodeStr(item.pet_name);
  packet.Encode8(static_cast<uint64_t>(item.base.cash_item_sn));
  packet.Encode2(static_cast<uint16_t>(pet.x));
  packet.Encode2(static_cast<uint16_t>(pet.y));
  packet.Encode1(pet.move_action);
  packet.Encode2(pet.foothold);
  packet.Encode4(static_cast<uint32_t>(item.pet_hue));
  packet.Encode2(static_cast<uint16_t>(item.giant_rate));
  packet.Encode1(kNoPetTransform);
  packet.Encode1(kUnknownPetReinforced);
}

OutPacket PetActivated(const uint32_t character_id, const game::pet::Pet& pet,
                       const game::item::ItemSlotPet& item) {
  OutPacket packet(opcode::Server::kPetActivated);
  packet.Encode4(character_id);
  packet.Encode4(pet.slot);
  packet.Encode1(kPetOn);
  packet.Encode1(kPetNoTutorial);
  EncodePetInit(packet, pet, item);
  return packet;
}

OutPacket PetDeactivated(const uint32_t character_id, const uint8_t slot,
                         const game::pet::PetLeaveReason reason) {
  OutPacket packet(opcode::Server::kPetActivated);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode1(kPetOff);
  packet.Encode1(static_cast<uint8_t>(reason));
  return packet;
}

OutPacket PetReinitialize(const uint32_t character_id,
                          const game::pet::Pet& pet,
                          const game::item::ItemSlotPet& item) {
  OutPacket packet(opcode::Server::kPetReinitialize);
  packet.Encode4(character_id);
  packet.Encode1(kReplacePet);
  packet.Encode4(pet.slot);
  EncodePetInit(packet, pet, item);
  return packet;
}

OutPacket PetMove(const uint32_t character_id, const uint8_t slot,
                  const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kPetMove);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.EncodeBuffer(raw_path);
  return packet;
}

OutPacket PetAction(const uint32_t character_id, const uint8_t slot,
                    const uint8_t type, const uint8_t action,
                    const std::string_view chat) {
  OutPacket packet(opcode::Server::kPetAction);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode1(type);
  packet.Encode1(action);
  packet.EncodeStr(chat);
  return packet;
}

OutPacket PetNameChanged(const uint32_t character_id, const uint8_t slot,
                         const std::string_view name) {
  OutPacket packet(opcode::Server::kPetNameChanged);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.EncodeStr(name);
  return packet;
}

OutPacket PetLoadExceptionList(const uint32_t character_id, const uint8_t slot,
                               const game::item::ItemSlotPet& item) {
  OutPacket packet(opcode::Server::kPetLoadExceptionList);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode8(static_cast<uint64_t>(item.base.cash_item_sn));
  packet.Encode1(item.exception_count);
  for (const int32_t item_id : item.exception_list()) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  return packet;
}

OutPacket PetHueChanged(const uint32_t character_id, const uint8_t slot,
                        const int32_t hue) {
  OutPacket packet(opcode::Server::kPetHueChanged);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode4(static_cast<uint32_t>(hue));
  return packet;
}

OutPacket PetModified(const uint32_t character_id, const uint8_t slot,
                      const game::item::ItemSlotPet& item) {
  OutPacket packet(opcode::Server::kPetModified);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode2(static_cast<uint16_t>(item.giant_rate));
  packet.Encode1(kNoPetTransform);
  packet.Encode1(kUnknownPetReinforced);
  return packet;
}

OutPacket PetInteractionResult(const uint32_t character_id, const uint8_t slot,
                               const uint8_t index, const bool success) {
  OutPacket packet(opcode::Server::kPetActionCommand);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode1(static_cast<uint8_t>(PetActionCommandMode::kInteraction));
  packet.Encode1(index);
  packet.Encode1(success ? 1 : 0);
  packet.Encode1(kPetNoCommandExtra);
  return packet;
}

OutPacket PetFoodResult(const uint32_t character_id, const uint8_t slot,
                        const bool success, const int32_t food_item_id) {
  OutPacket packet(opcode::Server::kPetActionCommand);
  packet.Encode4(character_id);
  packet.Encode4(slot);
  packet.Encode1(static_cast<uint8_t>(PetActionCommandMode::kFood));
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(food_item_id));
  return packet;
}

OutPacket CashPetFoodSuccess(const uint8_t slot) {
  OutPacket packet(opcode::Server::kCashPetFoodResult);
  packet.Encode1(kCashPetFoodEaten);
  packet.Encode4(slot);
  return packet;
}

OutPacket CashPetFoodFailed() {
  OutPacket packet(opcode::Server::kCashPetFoodResult);
  packet.Encode1(kCashPetFoodRefused);
  return packet;
}

OutPacket CashPetPickUpOnOffResult(const bool on, const bool success) {
  OutPacket packet(opcode::Server::kCashPetPickUpOnOffResult);
  packet.Encode1(on ? 1 : 0);
  packet.Encode1(success ? 1 : 0);
  return packet;
}

OutPacket CashPetSkillSettingResult() {
  return OutPacket(opcode::Server::kCashPetSkillSettingResult);
}

OutPacket CashPetDyeingResult(const bool success, const int64_t cash_item_sn) {
  OutPacket packet(opcode::Server::kCashPetDyeingResult);
  packet.Encode1(success ? 1 : 0);
  packet.Encode8(static_cast<uint64_t>(cash_item_sn));
  return packet;
}

OutPacket UserPetSkillChanged(const int64_t cash_item_sn, const bool add,
                              const uint16_t skill) {
  OutPacket packet(opcode::Server::kUserPetSkillChanged);
  packet.Encode8(static_cast<uint64_t>(cash_item_sn));
  packet.Encode1(add ? 1 : 0);
  packet.Encode2(skill);
  return packet;
}

OutPacket UserGiantPetBuff(const uint8_t slot, const int32_t time) {
  OutPacket packet(opcode::Server::kUserGiantPetBuff);
  packet.Encode4(slot);
  packet.Encode4(static_cast<uint32_t>(time));
  return packet;
}

}  // namespace lonems::net::packets::pet
