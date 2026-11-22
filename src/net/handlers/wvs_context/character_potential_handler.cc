#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/character/inner_ability/inner_ability.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/character_potential_packet.h"
#include "server/channel/channel_server.h"
#include "user/stat/user_inner_ability.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CWvsContext::SendCharacterPotentialItemUse 0x16E1BF0: u32 item, u32 pos
LONEMS_PACKET_HANDLER(
    ChannelServer, opcode::Client::kUserRequestCharacterPotentialSkillRandSet) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const auto position = static_cast<int32_t>(packet.Decode4());
  client.inner_ability().OnCharacterPotentialItemUse(
      item_id, packet.failed() ? 0 : position);
}

// CWvsContext::SendCharacterPotentialUIUse 0x16E2020: u32 rank, u32 n, n x u32
LONEMS_PACKET_HANDLER(
    ChannelServer,
    opcode::Client::kUserRequestCharacterPotentialSkillRandSetUI) {
  const auto rank_lock = static_cast<int32_t>(packet.Decode4());
  const uint32_t count = packet.Decode4();
  std::array<int32_t, game::character::kMaxCharacterPotentialLines> locks{};
  if (packet.failed() || count >= locks.size() ||
      packet.remaining() != count * sizeof(uint32_t)) {
    util::LogDebug("[InnerAbility] {} CP 297 malformed ({} locks)",
                   client.character_id(), count);
    client.socket().SendPacket(
        net::packets::wvs_context::CharacterPotentialSetUnlock());
    return;
  }
  for (uint32_t index = 0; index < count; ++index) {
    locks[index] = static_cast<int32_t>(packet.Decode4());
  }
  client.inner_ability().OnCharacterPotentialUiUse(
      rank_lock, std::span(locks).first(count));
}

}  // namespace lonems::server
