#include <chrono>
#include <cstdint>
#include <utility>

#include "game/field/cook/cook.h"
#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIRecipeSummon::OnButtonClicked 0xE38BF0, SetRewardPhase 0xE3A760
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kCookGameRequest) {
  game::field::Field* field = client.field();
  game::field::CookState* cook = field != nullptr ? field->cook() : nullptr;
  const uint8_t type = packet.Decode1();
  if (packet.failed()) {
    util::LogDebug("[Cook] {} CP 716 malformed", client.character_id());
    return;
  }
  if (type == std::to_underlying(game::field::CookRequestType::kRecipePick)) {
    const auto mob_id = static_cast<int32_t>(packet.Decode4());
    if (packet.failed() || packet.remaining() != 0) {
      util::LogDebug("[Cook] {} CP 716 pick malformed", client.character_id());
      return;
    }
    if (cook == nullptr) {
      util::LogDebug("[Cook] {} CP 716 pick outside a cooking field",
                     client.character_id());
      return;
    }
    cook->OnRecipePick(*field, client, mob_id);
    return;
  }
  if (type == std::to_underlying(game::field::CookRequestType::kTasteResult)) {
    const uint8_t seconds = packet.Decode1();
    const uint8_t success = packet.Decode1();
    const uint32_t character_id = packet.Decode4();
    if (packet.failed() || packet.remaining() != 0) {
      util::LogDebug("[Cook] {} CP 716 taste malformed", client.character_id());
      return;
    }
    if (cook == nullptr) {
      util::LogDebug("[Cook] {} CP 716 taste outside a cooking field",
                     client.character_id());
      return;
    }
    cook->OnTasteResult(*field, client, seconds, success != 0, character_id,
                        std::chrono::steady_clock::now());
    return;
  }
  util::LogDebug("[Cook] {} CP 716 type {} unknown", client.character_id(),
                 type);
}

}  // namespace lonems::server
