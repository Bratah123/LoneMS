#include <chrono>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/field/field.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_combat.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUserLocal::RequestCreateArrowFlaterObj 0x149CE60
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kRequestArrowPlaterObj) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::ArrowPlaterObjRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "Arrow Blaster");
    return;
  }
  field->field_attack_obj_pool().OnArrowPlaterObjRequest(
      client, request, std::chrono::steady_clock::now(), field->user_pool());
}

// CFieldAttackObjPool::RequestBoardFromLocalUser 0x87B870
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserFieldAttackObjRequestBoarding) {
  game::field::FieldAttackObjBoardRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "field attack object boarding");
    client.socket().Close();
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    client.socket().SendPacket(net::packets::wvs_context::StatChanged(
        client.character_data(), 0,
        net::packets::wvs_context::ExclRequestAnswer()));
    return;
  }
  field->field_attack_obj_pool().OnBoardRequest(
      client, request, std::chrono::steady_clock::now(), field->user_pool());
}

// CFieldAttackObjPool::RequestGetOffFromLocalUser 0x87B5C0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserFieldAttackObjRequestGetOff) {
  game::field::FieldAttackObjGetOffRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "field attack object get off");
    client.socket().Close();
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    client.socket().SendPacket(net::packets::wvs_context::StatChanged(
        client.character_data(), 0,
        net::packets::wvs_context::ExclRequestAnswer()));
    return;
  }
  field->field_attack_obj_pool().OnGetOffRequest(
      client, request, std::chrono::steady_clock::now(), field->user_pool());
}

// CFieldAttackObj::PushAct 0x879F50
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kFieldAttackObjPushAct) {
  game::field::FieldAttackObjPushActRequest request;
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "field attack object push act");
    client.socket().Close();
    return;
  }
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  field->field_attack_obj_pool().OnPushActRequest(client, request,
                                                  field->user_pool());
}

// Hypogram bodies send types 0 and 3, Box2DObjThough 0x878110 type 4
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserB2BodyRequest) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::B2BodyRequest request;
  if (!request.DecodeType(packet)) {
    LogMalformed(server, client, "B2 body");
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  if (request.type == game::field::B2BodyType::kCreate) {
    game::field::B2BodyCreateRequest create;
    if (!create.Decode(packet)) {
      LogMalformed(server, client, "B2 body create");
      return;
    }
    std::ignore = field->field_attack_obj_pool().OnB2BodyCreateRequest(
        client, create, field->field_id(), now, field->user_pool());
    return;
  }
  if (request.type == game::field::B2BodyType::kSetVelocity) {
    game::field::B2BodyVelocityRequest velocity;
    if (!velocity.Decode(packet)) {
      LogMalformed(server, client, "B2 body velocity");
      return;
    }
    std::ignore = field->field_attack_obj_pool().OnB2BodyVelocityRequest(
        client, velocity, field->field_id(), now, field->user_pool());
    return;
  }
  if (request.type == game::field::B2BodyType::kDestroyReserve) {
    const uint32_t ball_id = packet.Decode4();
    const uint32_t reserved = packet.Decode4();
    const uint32_t skill = packet.Decode4();
    const uint32_t level = packet.Decode4();
    if (packet.failed() || packet.remaining() != 0) {
      LogMalformed(server, client, "B2 body destroy reserve");
      return;
    }
    util::LogDebug(
        "[{}] {} B2 body destroy reserve of ball {} ({}) skill {}/{} dropped",
        server.name(), client.character_id(), ball_id, reserved, skill, level);
    return;
  }
  if (request.type != game::field::B2BodyType::kBox2DObjThough) {
    util::LogDebug("[{}] {} B2 body type {} ignored", server.name(),
                   client.character_id(), std::to_underlying(request.type));
    return;
  }
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "B2 body");
    return;
  }
  if (game::field::IsShotBodySkill(request.skill_id)) {
    client.combat().OnShotBodyRequest(request, now);
    return;
  }
  std::ignore = field->field_attack_obj_pool().OnB2BodyRequest(
      client, request, field->field_id(), now, field->user_pool());
}

}  // namespace lonems::server
