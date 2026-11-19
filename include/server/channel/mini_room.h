#ifndef LONEMS_SERVER_CHANNEL_MINI_ROOM_H_
#define LONEMS_SERVER_CHANNEL_MINI_ROOM_H_

#include <optional>

#include "game/field/pool/mini_room_pool.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::server {

class ChannelServer;

// One transaction for every character and store a room change touched
void SaveMiniRoom(ChannelServer& server, const game::field::Field& field,
                  std::optional<game::mini_room::MiniRoomSave> save);

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_MINI_ROOM_H_
