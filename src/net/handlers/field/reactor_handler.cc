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
  if (!hit || !hit->destroyed) {
    return;
  }
  const game::field::Field* field = user.field();
  if (field != nullptr &&
      (field->runs_party_quest() || !field->runs_field_scripts())) {
    return;
  }
  RunReactorScript(server, user, *hit);
}

}  // namespace

// CReactorPool::FindHitReactor 0xC1D510 by key, FindSkillReactor 0xC1E0B0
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
  if (packet.failed()) {
    return;
  }
  const game::field::FieldClock::time_point now =
      game::field::FieldClock::now();
  if (HasOpenConversation(server, client)) {
    field->reactor_pool().AnswerRefusedHit(client, request.object_id, now);
    return;
  }
  OnReactorResult(server, client, field->OnReactorHit(client, request, now));
}

// CReactorPool::CheckClick 0xC20C50
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kReactorClick) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const game::field::ObjectId object_id = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  if (packet.remaining() != 0 || HasOpenConversation(server, client)) {
    field->ResyncReactorClick(client, object_id,
                              game::field::FieldClock::now());
    return;
  }
  OnReactorResult(
      server, client,
      field->OnReactorClick(client, object_id, game::field::FieldClock::now()));
}

// CReactorPool::CheckRectInMob 0xC1DDA0
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kReactorRectInMob) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const game::field::ObjectId reactor_id = packet.Decode4();
  const game::field::ObjectId mob_id = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  field->OnReactorRectInMob(client, reactor_id, mob_id,
                            game::field::FieldClock::now());
}

}  // namespace lonems::server
