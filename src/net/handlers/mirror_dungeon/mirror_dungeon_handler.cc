#include <string_view>

#include "game/field/field_instance.h"
#include "game/field/mirror_dungeon/mirror_dungeon.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/mirror_dungeon/mirror_dungeon_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// CUIMirrorDungeon::_SelectDungeon 0x10E8CB0: str key
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMakeEnterFieldPacketForMirrorDungeon) {
  const std::string_view key = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0 ||
      key.size() > game::field::kMaxMirrorDungeonKeyLength) {
    util::LogInfo("[MirrorDungeon] {} sent a malformed CP 718",
                  client.character_id());
    client.socket().SendPacket(
        net::packets::mirror_dungeon::MirrorDungeonEnterFail(
            net::packets::mirror_dungeon::MirrorDungeonEnterFailCode::
                kUnknown));
    return;
  }
  game::field::EnterMirrorDungeon(server.field_manager(), client, key,
                                  game::field::FieldClock::now());
}

// CUIStatusBar::OnButtonClicked 0x12FFA00 button 1000 inside a dungeon
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kLeaveMirrorDungeon) {
  if (packet.remaining() != 0) {
    util::LogInfo("[MirrorDungeon] {} sent a malformed CP 719",
                  client.character_id());
    return;
  }
  game::field::LeaveMirrorDungeon(server.field_manager(), client,
                                  game::field::FieldClock::now());
}

}  // namespace lonems::server
