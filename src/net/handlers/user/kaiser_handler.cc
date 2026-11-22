#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/constants/job/kaiser_constants.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "game/skill/nova/kaiser/kaiser.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/user_pool_packet.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_inventory.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::skill::DKTransformSkillSlotMode;
using game::skill::DKTransformSkillSlotRequest;
using game::skill::KaiserTransformItemKind;

void OnTransformItemChange(user::User& user, net::InPacket& packet,
                           const KaiserTransformItemKind kind) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  if (!game::skill::OnKaiserTransformItemChange(user, kind, item_id)) {
    util::LogDebug("[Kaiser] {} transform item {} not relayed",
                   user.character_id(), item_id);
    return;
  }
  if (const game::field::Field* field = user.field()) {
    field->user_pool().Broadcast(
        net::packets::user_pool::UserSetKaiserTransformItem(
            user, item_id, std::to_underlying(kind)),
        &user);
  }
}

}  // namespace

// CUserLocal::SendSetCountSmashStack 0x1493680 sends no body
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestSetSmashCount) {
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  game::skill::OnSetSmashCount(client);
}

// CUIDKTransform 0x10408D0 / 0x10409C0: mode, slot, skill, mode 1's pair
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kDKTransformSkillSlotRequest) {
  DKTransformSkillSlotRequest request;
  const uint8_t mode = packet.Decode1();
  request.slot = packet.Decode1();
  request.skill_id = static_cast<int32_t>(packet.Decode4());
  if (mode == std::to_underlying(DKTransformSkillSlotMode::kSwap)) {
    request.mode = DKTransformSkillSlotMode::kSwap;
    request.source_slot = packet.Decode1();
    request.previous_skill_id = static_cast<int32_t>(packet.Decode4());
  } else if (mode != std::to_underlying(DKTransformSkillSlotMode::kSet)) {
    request.slot = static_cast<uint8_t>(game::constants::kDragonLinkSlotCount);
  }
  if (packet.failed()) {
    request.slot = static_cast<uint8_t>(game::constants::kDragonLinkSlotCount);
  }
  game::skill::OnDKTransformSkillSlotRequest(client, request);
}

// CUserLocal::SendRequestKaiserFlyingSwordStart 0x1533230: u32 n, n mob ids
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestFlyingSwordStart) {
  const uint32_t count = packet.Decode4();
  std::array<uint32_t, game::constants::kMaxFlyingSwordTargets> mob_ids{};
  size_t read = 0;
  for (uint32_t i = 0; i < count && read < mob_ids.size(); ++i) {
    mob_ids[read++] = packet.Decode4();
  }
  if (packet.failed()) {
    read = 0;
  }
  game::skill::OnFlyingSwordStart(client, std::span(mob_ids).first(read));
}

// CWvsContext::SendKaiserTransformItemChange 0x16FFDF0: u32 item
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserKaiserTransformWing) {
  OnTransformItemChange(client, packet, KaiserTransformItemKind::kWing);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserKaiserTransformTail) {
  OnTransformItemChange(client, packet, KaiserTransformItemKind::kTail);
}

// SendKaiserColorChangeItemUseRequest 0x16799D0: u32 slot, u32 item
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserKaiserColorChangeItemUseRequest) {
  const uint32_t position = packet.Decode4();
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || position > std::numeric_limits<int16_t>::max()) {
    client.inventory().ApplyInventoryChange({}, true);
    return;
  }
  game::skill::OnKaiserColorChangeItemUse(
      client, static_cast<int16_t>(position), item_id);
}

}  // namespace lonems::server
