#include <chrono>
#include <cstdint>
#include <span>

#include "game/field/field.h"
#include "game/field/move_path.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/companion/user_android.h"
#include "user/user.h"

namespace lonems::server {

// CVecCtrlAndroid::EndUpdateActive 0x15FB3F0: the whole body is the path
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAndroidMove) {
  const game::field::Field* field = client.field();
  if (field == nullptr) {
    return;
  }
  const std::span<const uint8_t> raw_path = packet.unread();
  game::field::MovePath path;
  path.Decode(packet, true);
  if (packet.failed()) {
    return;
  }
  field->OnAndroidMove(client, raw_path, path);
}

// CAndroid::DoActionSet 0x4D4E20 from CUserLocal::SetDamaged 0x150CBF4
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAndroidActionSet) {
  const uint8_t action = packet.Decode1();
  const uint8_t random = packet.Decode1();
  if (packet.failed() || client.field() == nullptr) {
    return;
  }
  client.android().OnAndroidActionSet(action, random,
                                      std::chrono::steady_clock::now());
}

// UserSelectAndroid::Encode 0x4D6250
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSelectAndroid) {
  const uint32_t owner_id = packet.Decode4();
  const uint32_t template_id = packet.Decode4();
  static_cast<void>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed() || client.field() == nullptr) {
    return;
  }
  client.android().OnSelectAndroid(owner_id, template_id, server.shops());
}

}  // namespace lonems::server
