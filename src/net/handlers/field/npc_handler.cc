#include <cstdint>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/field/pool/npc_pool.h"
#include "game/npc/npc.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"

namespace lonems::server {

// CNpc::GenerateMovePath 0xB584C0. The path follows only for a move action
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kNpcMove) {
  game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  game::field::NpcMoveRequest request;
  request.object_id = packet.Decode4();
  request.action = static_cast<int8_t>(packet.Decode1());
  request.chat = static_cast<int8_t>(packet.Decode1());
  request.duration = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  const game::npc::Npc* npc = field->npc_pool().Find(request.object_id);
  if (npc == nullptr) {
    return;
  }
  game::field::MovePath path;
  if (npc->moves()) {
    path.Decode(packet, true);
    if (packet.failed()) {
      return;
    }
    request.path = &path;
  }
  field->OnNpcMove(client, request);
}

}  // namespace lonems::server
