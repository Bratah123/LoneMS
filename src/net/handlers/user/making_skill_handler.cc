#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

#include "game/constants/profession/profession_constants.h"
#include "game/field/field_state.h"
#include "game/inventory/inventory.h"
#include "game/profession/making.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/profession/user_profession.h"
#include "user/user.h"

namespace lonems::server {

namespace {

[[nodiscard]] bool IsMakingItemTab(const uint32_t tab) {
  return tab >= std::to_underlying(game::inventory::InventoryType::kEquip) &&
         tab <= std::to_underlying(game::inventory::InventoryType::kCash);
}

[[nodiscard]] bool IsMakingItemPosition(const uint32_t position) {
  return position > 0 && position <= std::numeric_limits<int16_t>::max();
}

}  // namespace

// CMakingProgressDlg::SendRequest 0x1071BE0, answered by LP 470 on every path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMakingSkillRequest) {
  game::profession::MakingSkillRequest request;
  request.recipe_id = static_cast<int32_t>(packet.Decode4());
  switch (game::profession::GetMakingClass(request.recipe_id)) {
    case game::profession::MakingClass::kNormal:
      break;
    case game::profession::MakingClass::kDecomposition: {
      request.decomposer_owner_id = packet.Decode4();
      request.item_id = static_cast<int32_t>(packet.Decode4());
      request.item_serial = static_cast<int64_t>(packet.Decode8());
      const uint32_t tab = packet.Decode4();
      const uint32_t position = packet.Decode4();
      if (IsMakingItemTab(tab) && IsMakingItemPosition(position)) {
        request.tab = static_cast<game::inventory::InventoryType>(tab);
        request.position = static_cast<int16_t>(position);
      }
      break;
    }
    case game::profession::MakingClass::kSynthesis:
      request.item_id = static_cast<int32_t>(packet.Decode4());
      request.item_serial = static_cast<int64_t>(packet.Decode8());
      request.second_item_serial = static_cast<int64_t>(packet.Decode8());
      break;
  }
  if (packet.failed()) {
    request = {.recipe_id = request.recipe_id};
  }
  client.profession().OnMakingSkillRequest(request,
                                           game::field::FieldClock::now());
}

// CUserLocal::BroadcastEffectToSplit 0x14B21E0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kBroadcastEffectToSplit) {
  const std::string_view uol = packet.DecodeStr();
  const auto period = static_cast<int32_t>(packet.Decode4());
  const auto option = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  client.profession().OnBroadcastEffectToSplit(uol, period, option,
                                               game::field::FieldClock::now());
}

// CUserLocal::BroadcastOneTimeActionToSplit 0x149BEB0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kBroadcastOneTimeActionToSplit) {
  const auto action = static_cast<int32_t>(packet.Decode4());
  const auto period = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  client.profession().OnBroadcastOneTimeActionToSplit(
      action, period, game::field::FieldClock::now());
}

// CWvsContext::SendRecipeOpenItemRequest 0x16AE900, exclusive: LP 49 unlocks
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRecipeOpenItemUseRequest) {
  static_cast<void>(packet.Decode4());
  const auto position = static_cast<int16_t>(packet.Decode2());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const bool failed = packet.failed();
  client.profession().OnRecipeOpenItemUseRequest(
      failed ? int16_t{0} : position, failed ? 0 : item_id,
      game::field::FieldClock::now());
}

// CWvsContext::SendDecomposerRequest 0x167A310
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kDecomposerRequest) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  int32_t fee = 0;
  if (item_id != game::constants::profession::kDecomposerTakeDown) {
    fee = static_cast<int32_t>(packet.Decode4());
    if (packet.failed()) {
      return;
    }
  }
  client.profession().OnDecomposerRequest(item_id, fee,
                                          game::field::FieldClock::now());
}

}  // namespace lonems::server
