#include <chrono>
#include <cstdint>
#include <string_view>
#include <tuple>

#include "game/field/field.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

void LogMalformed(const ChannelServer& server, const user::User& user,
                  const std::string_view request) {
  util::LogWarn("[{}] {} {} refused: malformed", server.name(),
                user.character_id(), request);
}

}  // namespace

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

// Box2DObjThough 0x878110 and MakePhysicalShape 0x1533D30 send type 4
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
  if (request.type != game::field::B2BodyType::kBox2DObjThough) {
    util::LogDebug("[{}] {} B2 body type {} ignored", server.name(),
                   client.character_id(), static_cast<uint16_t>(request.type));
    return;
  }
  if (!request.Decode(packet)) {
    LogMalformed(server, client, "B2 body");
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  if (game::field::IsShotBodySkill(request.skill_id)) {
    client.OnShotBodyRequest(request, now);
    return;
  }
  std::ignore = field->field_attack_obj_pool().OnB2BodyRequest(
      client, request, field->field_id(), now, field->user_pool());
}

}  // namespace lonems::server
