#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/constants/companion/pet_constants.h"
#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/pet/pet.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/companion/user_pets.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CVecCtrlPet::EndUpdateActive 0x1609B40
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetMove) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t pet_index = packet.Decode4();
  const uint8_t field_key = packet.Decode1();
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed() || field_key != client.field_key()) {
    return;
  }
  field->OnPetMove(client, pet_index, raw_path, path);
}

// CPet::DoAction 0xBC73A0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetAction) {
  const uint32_t pet_index = packet.Decode4();
  static_cast<void>(packet.Decode4());
  const uint8_t type = packet.Decode1();
  const uint8_t action = packet.Decode1();
  const std::string_view chat = packet.DecodeStr();
  if (packet.failed()) {
    return;
  }
  client.pets().OnPetAction(pet_index, type, action, chat,
                            std::chrono::steady_clock::now());
}

// CPet::ParseCommand 0xBC4050 sets CPet+252, which only LP 498 clears
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetInteractionRequest) {
  const uint32_t pet_index = packet.Decode4();
  static_cast<void>(packet.Decode1());
  const uint8_t index = packet.Decode1();
  const uint8_t mode = packet.Decode1();
  if (packet.failed()) {
    util::LogDebug("[Pet] {} CP 487 truncated", client.character_id());
    return;
  }
  client.pets().OnPetInteractionRequest(pet_index, index, mode,
                                        std::chrono::steady_clock::now());
}

// CPet::SendDropPickUpRequest 0xBC2330, never answered on a refusal
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetDropPickUpRequest) {
  game::pet::PetDropPickUpRequest request;
  game::field::Field* field = client.field();
  if (field == nullptr || !request.Decode(packet)) {
    return;
  }
  if (const std::optional<int32_t> run = field->OnPetDropPickUp(
          client, request, std::chrono::steady_clock::now());
      run && !RunItemScript(server, client, kNoItemPosition, *run)) {
    util::LogWarn("[{}] {} pet picked up item {}, whose script did not start",
                  server.name(), client.character_id(), *run);
  }
}

// CWvsContext::SendStatChangeItemUseRequestByPetQ 0x16AE740, direct +0x2218
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kPetStatChangeItemUseRequest) {
  static_cast<void>(packet.Decode1());
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  client.pets().OnPetStatChangeItemUseRequest(
      packet.failed() ? int16_t{0} : position, item_id,
      std::chrono::steady_clock::now());
}

// CPet::SendUpdateExceptionListRequest 0xBC24F0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kPetUpdateExceptionListRequest) {
  const uint32_t pet_index = packet.Decode4();
  const size_t count = packet.Decode1();
  if (packet.failed() || count > game::constants::kPetExceptionListMax ||
      packet.remaining() != count * sizeof(int32_t)) {
    util::LogDebug("[Pet] {} CP 490 malformed", client.character_id());
    return;
  }
  std::array<int32_t, game::constants::kPetExceptionListMax> items{};
  for (size_t index = 0; index < count; ++index) {
    items.at(index) = static_cast<int32_t>(packet.Decode4());
  }
  client.pets().OnUpdatePetExceptionListRequest(pet_index,
                                                std::span(items).first(count));
}

// CPet::SendShopOpen 0xBC2600
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPetOpenShop) {
  const uint32_t pet_index = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  client.pets().OnPetOpenShop(pet_index, server.shops());
}

}  // namespace lonems::server
