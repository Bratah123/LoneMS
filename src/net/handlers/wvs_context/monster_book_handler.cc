#include <chrono>
#include <cstdint>
#include <memory>
#include <span>

#include "game/field/field_manager.h"
#include "game/monster_book/monster_book.h"
#include "game/reward/reward.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/monster_book_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_monster_book.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

// MonsterBookUI::SendSelectSetRequest 0x1110CA0 sends a second u32 that is 0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMonsterBookSelectSetRequest) {
  const auto set_id = static_cast<int32_t>(packet.Decode4());
  static_cast<void>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[{}] Dropped a malformed CP 129 from {}.", server.name(),
                   client.character_id());
    return;
  }
  client.monster_book().SelectMonsterBookSet(set_id,
                                             std::chrono::steady_clock::now());
}

// CWvsContext::SendMonsterBookTutorialShown 0x16D85F0
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMonsterBookTutorialShown) {
  const uint32_t mode = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogDebug("[{}] Dropped a malformed CP 130 from {}.", server.name(),
                   client.character_id());
    return;
  }
  client.monster_book().OnMonsterBookTutorialShown(mode);
}

// CWvsContext::SendMonsterBookSetScoreSync 0x16D1BC0 sends the opcode alone
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMonsterBookSetScoreSyncRequest) {
  if (packet.remaining() != 0) {
    util::LogDebug("[{}] Dropped a malformed CP 131 from {}.", server.name(),
                   client.character_id());
    return;
  }
  client.monster_book().SyncMonsterBook(std::chrono::steady_clock::now());
}

// MonsterBookUI::SendMobInfoRequest 0x1110BC0, exclusive: LP 139 on every path
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kMonsterBookMobInfoRequest) {
  static_cast<void>(packet.Decode4());
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const std::shared_ptr<const game::reward::RewardInfo>& rewards =
      server.field_manager().rewards();
  std::span<const game::reward::RewardEntry> entries;
  if (!packet.failed() && rewards != nullptr &&
      client.monster_book().TakeMonsterBookMobInfoRequest(
          std::chrono::steady_clock::now())) {
    entries = game::monster_book::GetCardRewards(*rewards, item_id);
  }
  client.socket().SendPacket(
      net::packets::wvs_context::MonsterBookMobInfoResult(item_id, entries));
}

// CWvsContext::SendMonsterBookInfoRequest 0x16D8520, exclusive: LP 240 unlocks
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMonsterBookInfoRequest) {
  client.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
}

}  // namespace lonems::server
