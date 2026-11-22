#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "command/command.h"
#include "game/chat/chat.h"
#include "game/constants/social/friend_constants.h"
#include "game/constants/social/guild_constants.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/field/field_packet.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_item_use.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/alliance/alliance_service.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"

namespace lonems::server {

// CField::SendChatMsg 0x7AAD10: u32 update time, str text, u8 only balloon
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserChat) {
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  const std::string_view text = packet.DecodeStr();
  const bool only_balloon = packet.Decode1() != 0;
  if (packet.failed() || client.field() == nullptr) {
    return;
  }
  if (command::TryRun(server, client, text)) {
    return;
  }
  [[maybe_unused]] const bool shown =
      game::chat::UserChat(client, text, only_balloon, util::NowUnixMillis(),
                           std::chrono::steady_clock::now());
}

// CUserLocal::HandleLButtonClk 0x1509826 after ADBoardMouseUp: header only
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserADBoardClose) {
  client.item_use().OnADBoardClose();
}

// CUIStatusBar::SendGroupMessage 0x12FAF70. Only friends use the recipient ids
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGroupMessage) {
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  const auto type =
      static_cast<net::packets::field::GroupMessageType>(packet.Decode1());
  const uint8_t count = packet.Decode1();
  world::friends::FriendChatRecipients recipients;
  for (uint8_t i = 0; i < count; ++i) {
    recipients.Add(packet.Decode4());
  }
  const std::string_view text = packet.DecodeStr();
  if (packet.failed() || packet.remaining() != 0 || text.empty() ||
      client.field() == nullptr) {
    return;
  }
  if (type == net::packets::field::GroupMessageType::kFriend) {
    world::friends::FriendService* friends = server.friend_service();
    if (friends != nullptr && text.size() <= game::chat::kChatStringMax &&
        !client.account().IsChatBlocked(util::NowUnixMillis()) &&
        client.mutable_chat_helper().TryChat(
            text, false, std::chrono::steady_clock::now())) {
      friends->Chat(client.character_id(), recipients, std::string(text));
    }
    return;
  }
  const bool alliance =
      type == net::packets::field::GroupMessageType::kAlliance;
  if (type != net::packets::field::GroupMessageType::kGuild && !alliance) {
    util::LogDebug("[Chat] Group message type {} from {} is not built.",
                   std::to_underlying(type), client.character_id());
    return;
  }
  if (text.size() > (alliance ? game::constants::kAllianceChatMaxLength
                              : game::constants::kGuildChatMaxLength)) {
    return;
  }
  world::guild::GuildService* guilds = server.guild_service();
  if (guilds == nullptr ||
      client.account().IsChatBlocked(util::NowUnixMillis()) ||
      !client.mutable_chat_helper().TryChat(text, false,
                                            std::chrono::steady_clock::now())) {
    return;
  }
  if (alliance) {
    guilds->alliances().Chat(client.character_id(), std::string(text));
    return;
  }
  guilds->Chat(client.character_id(), std::string(text));
}

// CField::SendChatMsgWhisper 0x7AAEB0. Every path answers, CField+1300 locks
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kWhisper) {
  using net::packets::field::WhisperFindResult;
  using net::packets::field::WhisperRequest;
  using net::packets::field::WhisperType;
  const auto type = static_cast<WhisperRequest>(packet.Decode1());
  [[maybe_unused]] const uint32_t update_time = packet.Decode4();
  const std::string_view target = packet.DecodeStr();
  const bool has_text = type == WhisperRequest::kWhisper ||
                        type == WhisperRequest::kWhisperListed ||
                        type == WhisperRequest::kWhisperReserved;
  const std::string_view text = has_text ? packet.DecodeStr() : "";
  if (packet.failed() || packet.remaining() != 0 || client.field() == nullptr) {
    return;
  }
  const bool valid_target =
      !target.empty() && target.size() <= game::constants::kFriendNameMaxLength;
  world::friends::FriendService* friends = server.friend_service();
  if (type == WhisperRequest::kBlocked) {
    if (friends != nullptr && valid_target) {
      friends->RefuseWhisper(client.character_id(), std::string(target));
    }
    return;
  }
  if (!has_text) {
    if (type != WhisperRequest::kFind &&
        type != WhisperRequest::kFindLocation) {
      util::LogDebug("[Chat] Whisper flag {} from {} is not known.",
                     std::to_underlying(type), client.character_id());
      return;
    }
    const WhisperType reply = type == WhisperRequest::kFind
                                  ? WhisperType::kFindResult
                                  : WhisperType::kFindLocationResult;
    if (friends == nullptr || !valid_target ||
        !friends->FindCharacter(client.character_id(), std::string(target),
                                reply)) {
      client.socket().SendPacket(net::packets::field::WhisperFound(
          reply, target, WhisperFindResult::kNotFound));
    }
    return;
  }
  if (type == WhisperRequest::kWhisperReserved) {
    client.socket().SendPacket(net::packets::field::WhisperResult(
        WhisperType::kReservedResult, target, false));
    return;
  }
  const bool is_admin = client.account().IsAdminAccount();
  const size_t text_limit =
      is_admin ? game::chat::kChatStringMaxAdmin : game::chat::kChatStringMax;
  if (friends == nullptr || !valid_target || text.empty() ||
      text.size() > text_limit ||
      client.account().IsChatBlocked(util::NowUnixMillis()) ||
      !client.mutable_chat_helper().TryChat(text, false,
                                            std::chrono::steady_clock::now()) ||
      !friends->Whisper(client.character_id(), std::string(target),
                        std::string(text), is_admin)) {
    client.socket().SendPacket(net::packets::field::WhisperResult(
        WhisperType::kWhisperResult, target, false));
  }
}

}  // namespace lonems::server
