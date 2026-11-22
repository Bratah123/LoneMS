#include <chrono>
#include <cstdint>
#include <string_view>

#include "game/field/field.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/user_pool_packet.h"
#include "server/channel/channel_server.h"
#include "user/active_look.h"
#include "user/look/user_look.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

void BroadcastLookChange(const user::User& user, const net::OutPacket& packet) {
  const game::field::Field* field = user.field();
  if (field != nullptr) {
    field->user_pool().Broadcast(packet, &user);
  }
}

void LogRejected(const user::User& user, const std::string_view what,
                 const int32_t value) {
  util::LogWarn("[Channel] character {} refused {} {}", user.character_id(),
                what, value);
}

}  // namespace

// CWvsContext::SendActiveEffectItemChange 0x16FFBA0: u32 item id, 0 clears it
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserActivateEffectItem) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const user::ActiveLookChange change = client.look().SetActiveEffectItem(
      item_id, std::chrono::steady_clock::now());
  if (change == user::ActiveLookChange::kRejected) {
    LogRejected(client, "effect item", item_id);
  } else if (change == user::ActiveLookChange::kChanged) {
    BroadcastLookChange(
        client, net::packets::user_pool::UserSetActiveEffectItem(client));
  }
}

// CWvsContext::SendActiveNickItemChange 0x16FFFC0: u32 item id, u32 position
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserActivateNickItem) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const auto position = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const user::ActiveLookChange change = client.look().SetActiveNickItem(
      item_id, position, std::chrono::steady_clock::now());
  if (change == user::ActiveLookChange::kRejected) {
    LogRejected(client, "nick item", item_id);
  } else if (change == user::ActiveLookChange::kChanged) {
    BroadcastLookChange(client,
                        net::packets::user_pool::UserSetActiveNickItem(client));
  }
}

// CWvsContext::SendActiveDamageSkinCheck 0x16DAE10: u32 skin id
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserActivateDamageSkin) {
  const auto skin = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const user::ActiveLookChange change =
      client.look().SetActiveDamageSkin(skin, std::chrono::steady_clock::now());
  if (change == user::ActiveLookChange::kRejected) {
    LogRejected(client, "damage skin", skin);
  } else if (change == user::ActiveLookChange::kChanged) {
    BroadcastLookChange(client,
                        net::packets::user_pool::UserSetDamageSkin(client));
  }
}

// CWvsContext::SendActiveCustomizeEffect 0x16E3980: u32 item id, u32 slot
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSetCustomizeEffect) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const auto position = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const user::ActiveLookChange change = client.look().SetCustomizeEffect(
      item_id, position, std::chrono::steady_clock::now());
  if (change == user::ActiveLookChange::kRejected) {
    LogRejected(client, "customize effect", item_id);
  } else if (change == user::ActiveLookChange::kChanged) {
    BroadcastLookChange(
        client, net::packets::user_pool::UserSetCustomizeEffect(client));
  }
}

// CWvsContext::SendDefaultWingItemChange 0x16FFD10: u32 item, never morphed
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserDefaultWingItem) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const user::ActiveLookChange change = client.look().AnnounceDefaultWing(
      item_id, std::chrono::steady_clock::now());
  if (change == user::ActiveLookChange::kRejected) {
    LogRejected(client, "default wing", item_id);
  } else if (change == user::ActiveLookChange::kChanged) {
    BroadcastLookChange(
        client, net::packets::user_pool::UserSetDefaultWingItem(client));
  }
}

// CWvsContext::SetDressChangedState 0x1675CA0: u8 dressed, then CP 121
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserSetDressChangedRequest) {
  const bool dressed = packet.Decode1() != 0;
  if (packet.failed()) {
    return;
  }
  client.look().OnSetDressChangedRequest(dressed,
                                         std::chrono::steady_clock::now());
}

}  // namespace lonems::server
