#include <chrono>
#include <string_view>
#include <utility>

#include "game/character/new_character.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/black_list_packet.h"
#include "server/channel/black_list.h"
#include "server/channel/channel_server.h"
#include "user/social/user_friends.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using net::packets::wvs_context::BlackListRequest;

}  // namespace

// The client blocks CP 480 until any LP 333 arrives, so every path answers
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kBlackList) {
  const auto mode = static_cast<BlackListRequest>(packet.Decode1());
  const std::string_view target_ign = packet.DecodeStr();
  if (client.field() == nullptr) {
    return;
  }
  if (packet.failed() || packet.remaining() != 0 ||
      !game::character::IsValidCharacterName(target_ign) ||
      !client.friends().TryFriendRequest(std::chrono::steady_clock::now())) {
    client.friends().RefuseBlackListRequest();
    return;
  }
  switch (mode) {
    case BlackListRequest::kAdd:
      RequestBlackListInsert(server, client, target_ign);
      return;
    case BlackListRequest::kDelete:
      client.friends().DeleteBlackList(target_ign);
      return;
  }
  util::LogDebug("[BlackList] Character {} sent unknown CP 480 mode {}.",
                 client.character_id(), std::to_underlying(mode));
  client.friends().RefuseBlackListRequest();
}

}  // namespace lonems::server
