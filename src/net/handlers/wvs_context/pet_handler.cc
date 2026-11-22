#include <cstdint>
#include <optional>

#include "game/constants/companion/pet_constants.h"
#include "game/item/item.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/pet/pet_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/companion/user_pets.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendActivatePetRequest 0x16DA8B0, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserActivatePetRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  if (packet.failed()) {
    util::LogDebug("[Pet] {} CP 236 truncated", client.character_id());
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  client.pets().OnActivatePetRequest(position);
}

// CWvsContext::SendActivatePetRequest 0x16DA8B0 dead no-revive path, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserDestroyPetItemRequest) {
  static_cast<void>(packet.Decode4());
  const auto cash_item_sn = static_cast<int64_t>(packet.Decode8());
  if (packet.failed()) {
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  client.pets().OnDestroyPetItemRequest(cash_item_sn);
}

// CWvsContext::SendPetFoodItemUseRequest 0x1679480, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserPetFoodItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || client.field() == nullptr) {
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  client.pets().OnPetFoodItemUseRequest(std::nullopt, position, item_id);
}

// CWvsContext::SendPetFoodItemUseRequestByPet 0x1679650, exclusive
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetFoodItemUseRequest) {
  const uint32_t pet_index = packet.Decode4();
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || client.field() == nullptr) {
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  client.pets().OnPetFoodItemUseRequest(pet_index, position, item_id);
}

// SendCashPetPickUpOnOffRequest 0x1675820. Migrate's flag 1 gets no answer
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCashPetPickUpOnOffRequest) {
  static_cast<void>(packet.Decode4());
  const bool on = packet.Decode1() != 0;
  const bool channel_change = packet.Decode1() != 0;
  if (channel_change) {
    return;
  }
  if (packet.failed()) {
    client.socket().SendPacket(
        net::packets::pet::CashPetPickUpOnOffResult(false, false));
    return;
  }
  client.pets().OnCashPetPickUpOnOffRequest(on);
}

// CWvsContext::SendCashPetSkillSettingRequest 0x167AC00, exclusive
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserCashPetSkillSettingRequest) {
  static_cast<void>(packet.Decode4());
  const uint32_t skill = packet.Decode4();
  const bool on = packet.Decode1() != 0;
  if (packet.failed()) {
    client.socket().SendPacket(net::packets::pet::CashPetSkillSettingResult());
    return;
  }
  client.pets().OnCashPetSkillSettingRequest(skill, on);
}

// CWvsContext::SendRegisterPetAutoBuffRequest 0x16F70A0, no answer
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRegisterPetAutoBuffRequest) {
  const uint32_t slot = packet.Decode4();
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  const bool stolen = packet.Decode1() != 0;
  if (packet.failed()) {
    return;
  }
  client.pets().OnRegisterPetAutoBuffRequest(slot, skill_id, stolen);
}

// SendPetLifeItemUseRequest 0x16D3240: empty, so the item is looked up
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetLifeItemUseRequest) {
  const std::optional<int16_t> position = client.pets().FindPetLifeItem();
  if (position && !RunPetLifeScript(server, client, *position)) {
    util::LogDebug("[Pet] {} CP 269 started no script", client.character_id());
  }
}

}  // namespace lonems::server
