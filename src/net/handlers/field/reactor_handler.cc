#include <cstdint>
#include <optional>

#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/reactor_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/user.h"

namespace lonems::server {

namespace {

void OnReactorResult(ChannelServer& server, user::User& user,
                     const std::optional<game::field::ReactorHitResult>& hit) {
  if (hit && hit->destroyed) {
    RunReactorScript(server, user, hit->template_id);
  }
}

}  // namespace

// sub_C1D510 (the attack key) and CReactorPool::FindSkillReactor 0xC1E0B0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kReactorHit) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::ReactorHitRequest request;
  request.object_id = packet.Decode4();
  request.by_skill = packet.Decode4() != 0;
  request.hit_option = packet.Decode4();
  request.delay = packet.Decode2();
  request.skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || HasOpenConversation(server, client)) {
    return;
  }
  OnReactorResult(
      server, client,
      field->OnReactorHit(client, request, game::field::FieldClock::now()));
}

// CReactorPool::CheckClick 0xC20C50
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kReactorClick) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const game::field::ObjectId object_id = packet.Decode4();
  if (packet.failed() || HasOpenConversation(server, client)) {
    return;
  }
  OnReactorResult(
      server, client,
      field->OnReactorClick(client, object_id, game::field::FieldClock::now()));
}

}  // namespace lonems::server
