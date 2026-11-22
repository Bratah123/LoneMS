#include <chrono>
#include <cstdint>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/field/field.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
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
