#include "server/chat/chat_server.h"

#include <algorithm>
#include <asio/post.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "client/client_identity.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/chat_socket/chat_socket_packet.h"
#include "server/migration/account_sessions.h"
#include "server/server_config.h"
#include "util/log.h"
#include "util/time.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"

namespace lonems::server {

namespace {

using ChatClock = std::chrono::steady_clock;
using net::opcode::ChatClient;

constexpr ChatClock::duration kChatRequestRefill =
    std::chrono::duration_cast<ChatClock::duration>(std::chrono::seconds(1)) /
    kChatRequestsPerSecond;

[[nodiscard]] bool IsAdmittedBeforeLogin(const ChatClient opcode) {
  return opcode == ChatClient::kLoginRequest ||
         opcode == ChatClient::kAliveAck ||
         opcode == ChatClient::kEnterGuildChatRoomRequest;
}

}  // namespace

bool ChatLoginRequest::Decode(net::InPacket& packet) {
  account_id = packet.Decode4();
  unknown_login_constant = packet.Decode4();
  const std::span<const uint8_t> key = packet.DecodeBuffer(client_key.size());
  messenger_mode = packet.Decode1() != 0;
  character_id = packet.Decode4();
  [[maybe_unused]] const std::string_view name = packet.DecodeStr();
  [[maybe_unused]] const uint32_t gender = packet.Decode4();
  [[maybe_unused]] const uint32_t level = packet.Decode4();
  [[maybe_unused]] const uint32_t job = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0 || account_id == 0 ||
      character_id == 0) {
    return false;
  }
  std::ranges::copy(key, client_key.begin());
  return true;
}

ChatSession::ChatSession(std::shared_ptr<net::ClientSocket> socket)
    : socket_(std::move(socket)),
      request_budget_(kChatRequestBurst),
      request_refilled_(ChatClock::now()) {}

void ChatSession::LogIn(const ChatCharacter& character,
                        const bool messenger_mode) {
  character_id_ = character.character_id;
  account_id_ = character.account_id;
  world_id_ = character.world_id;
  session_ = character.session;
  messenger_mode_ = messenger_mode;
}

bool ChatSession::CountPacketBeforeLogin() {
  return ++packets_before_login_ <= kMaxChatPacketsBeforeLogin;
}

bool ChatSession::CountFailedLogin() {
  return ++failed_logins_ < kMaxFailedChatLogins;
}

bool ChatSession::TakeRequest(const ChatClock::time_point now) {
  if (now > request_refilled_) {
    const ChatClock::duration elapsed = now - request_refilled_;
    const int64_t refills = elapsed / kChatRequestRefill;
    if (refills > 0) {
      request_budget_ = std::min(kChatRequestBurst, request_budget_ + refills);
      request_refilled_ += refills * kChatRequestRefill;
    }
  }
  if (request_budget_ <= 0) {
    return false;
  }
  --request_budget_;
  return true;
}

ChatServer::ChatServer(net::IoContextPool& network_pool,
                       net::IoContextPool& game_pool, const uint16_t port)
    : game_context_(game_pool.Next()),
      tcp_server_("ChatServer", network_pool, game_context_, port, *this,
                  net::SocketOptions{.protocol = net::SocketProtocol::kChat,
                                     .idle_timeout = kIdleTimeout,
                                     .alive_interval = kAliveInterval,
                                     .log_packets = LogPacketsEnabled()}) {}

void ChatServer::Start() {
  net::PacketHandlerRegistry<ChatServer>::Instance().LogRegistrations(name());
  tcp_server_.Start();
}

void ChatServer::StopNetwork() { tcp_server_.Stop(); }

size_t ChatServer::Shutdown() {
  std::promise<size_t> done;
  asio::post(game_context_, [this, &done] {
    stopped_ = true;
    std::vector<std::shared_ptr<net::ClientSocket>> sockets;
    sockets.reserve(sessions_.size());
    sessions_.ForEach([&sockets](const ChatSession& session) {
      sockets.push_back(session.socket().shared_from_this());
    });
    for (const std::shared_ptr<net::ClientSocket>& socket : sockets) {
      try {
        OnClose(*socket);
      } catch (const std::exception& error) {
        util::LogError("[{}] Closing {} at shutdown threw: {}", name(),
                       socket->address(), error.what());
      }
      socket->Close();
    }
    characters_.clear();
    sessions_by_character_.clear();
    done.set_value(sockets.size());
  });
  return done.get_future().get();
}

void ChatServer::OnConnect(net::ClientSocket& socket) {
  if (stopped_) {
    socket.Close();
    return;
  }
  sessions_.Attach(socket,
                   std::make_shared<ChatSession>(socket.shared_from_this()));
  util::LogInfo("[{}] {} connected.", name(), socket.address());
}

void ChatServer::OnPacket(net::ClientSocket& socket, net::InPacket& packet) {
  ChatSession* session = socket.context<ChatSession>();
  if (session == nullptr || stopped_) {
    return;
  }
  const std::span<const uint8_t> data = packet.data();
  if (data.size() < sizeof(uint16_t)) {
    util::LogWarn("[{}] {} sent a packet without an opcode.", name(),
                  socket.address());
    socket.Close();
    return;
  }
  const auto opcode = static_cast<uint16_t>(data[0] | (data[1] << 8));
  if (!AdmitPacket(*session, opcode)) {
    return;
  }
  net::DispatchPacket(*this, name(), socket, packet);
}

void ChatServer::OnClose(net::ClientSocket& socket) {
  if (const std::shared_ptr<ChatSession> session = sessions_.Detach(socket);
      session != nullptr && session->logged_in()) {
    if (const auto found = sessions_by_character_.find(session->character_id());
        found != sessions_by_character_.end() &&
        found->second == session.get()) {
      sessions_by_character_.erase(found);
      util::LogInfo("[{}] Character {} left the chat server.", name(),
                    session->character_id());
    }
  }
  util::LogInfo("[{}] {} disconnected.", name(), socket.address());
}

void ChatServer::OnUserEnter(ChatCharacter character) {
  asio::post(game_context_, [this, character] {
    if (stopped_) {
      return;
    }
    if (const ChatSession* session = FindSession(character.character_id);
        session != nullptr && session->session() != character.session) {
      CloseSession(character.character_id);
    }
    characters_.insert_or_assign(character.character_id, character);
  });
}

void ChatServer::OnUserLeave(const uint32_t character_id,
                             const SessionId session) {
  asio::post(game_context_, [this, character_id, session] {
    const auto found = characters_.find(character_id);
    if (found == characters_.end() || found->second.session != session) {
      return;
    }
    characters_.erase(found);
    CloseSession(character_id);
  });
}

void ChatServer::Login(ChatSession& session, const ChatLoginRequest& request) {
  const auto found = characters_.find(request.character_id);
  if (found == characters_.end() ||
      found->second.account_id != request.account_id ||
      found->second.client_key != request.client_key) {
    util::LogWarn(
        "[{}] {} chat login for character {} of account {} matches no user.",
        name(), session.socket().address(), request.character_id,
        request.account_id);
    RefuseLogin(session);
    return;
  }
  CloseSession(request.character_id);
  session.LogIn(found->second, request.messenger_mode);
  sessions_by_character_.insert_or_assign(request.character_id, &session);
  session.socket().SendPacket(net::packets::chat_socket::LoginResult(
      net::packets::chat_socket::ChatLoginResult::kSuccess));
  util::LogInfo("[{}] Character {} logged in from {}.", name(),
                request.character_id, session.socket().address());
}

void ChatServer::RefuseLogin(ChatSession& session) const {
  session.socket().SendPacket(net::packets::chat_socket::LoginResult(
      net::packets::chat_socket::ChatLoginResult::kRefused));
  if (!session.CountFailedLogin()) {
    util::LogWarn("[{}] {} failed too many chat logins.", name(),
                  session.socket().address());
    session.socket().Close();
  }
}

void ChatServer::EnterGuildChatRoom(ChatSession& session,
                                    const uint32_t guild_id) {
  using net::packets::chat_socket::EnterGuildChatRoomResult;
  using net::packets::chat_socket::EnterGuildChatRoomResultCode;
  world::guild::GuildService* guilds = GuildServiceOf(session);
  if (!session.logged_in() || guild_id == 0 || guilds == nullptr) {
    session.socket().SendPacket(
        EnterGuildChatRoomResult(EnterGuildChatRoomResultCode::kRefused));
    return;
  }
  const std::weak_ptr<ChatSession> weak = session.weak_from_this();
  guilds->CheckGuildChatRoom(
      session.character_id(), guild_id, [this, weak](const bool entered) {
        asio::post(game_context_, [this, weak, entered] {
          net::RunForClient(name(), weak, [entered](ChatSession& session) {
            session.socket().SendPacket(EnterGuildChatRoomResult(
                entered ? EnterGuildChatRoomResultCode::kEntered
                        : EnterGuildChatRoomResultCode::kRefused));
          });
        });
      });
}

void ChatServer::SendGuildChat(ChatSession& session, const uint32_t guild_id,
                               const std::string_view text) {
  if (!session.logged_in() || guild_id == 0 ||
      GuildServiceOf(session) == nullptr) {
    return;
  }
  const uint32_t speaker_id = session.character_id();
  const uint32_t speaker_account_id = session.account_id();
  const uint8_t world_id = session.world_id();
  CheckLine(session, text,
            [this, speaker_id, speaker_account_id, world_id,
             guild_id](std::string line) {
              world::guild::GuildService* guilds =
                  guilds_ == nullptr ? nullptr : guilds_->Find(world_id);
              if (guilds == nullptr) {
                return;
              }
              guilds->GetGuildChatMembers(
                  speaker_id, guild_id,
                  [this, speaker_id, speaker_account_id, world_id,
                   line = std::move(line)](std::vector<uint32_t> members) {
                    asio::post(game_context_,
                               [this, speaker_id, speaker_account_id, world_id,
                                line, members = std::move(members)] {
                                 DeliverGuildChat(speaker_id,
                                                  speaker_account_id, world_id,
                                                  line, members);
                               });
                  });
            });
}

void ChatServer::SendFriendChat(ChatSession& session,
                                const std::string_view text) {
  if (!session.logged_in() || friends_ == nullptr) {
    return;
  }
  const uint32_t speaker_id = session.character_id();
  const uint32_t speaker_account_id = session.account_id();
  const uint8_t world_id = session.world_id();
  CheckLine(session, text,
            [this, speaker_id, speaker_account_id, world_id](std::string line) {
              world::friends::FriendService* friends = friends_->Find(world_id);
              if (friends == nullptr) {
                return;
              }
              friends->GetFriendChatRecipients(
                  speaker_id,
                  [this, speaker_id, speaker_account_id, world_id,
                   line = std::move(line)](
                      const world::friends::FriendChatRecipients& recipients) {
                    asio::post(
                        game_context_, [this, speaker_id, speaker_account_id,
                                        world_id, line, recipients] {
                          DeliverFriendChat(speaker_id, speaker_account_id,
                                            world_id, line, recipients);
                        });
                  });
            });
}

world::guild::GuildService* ChatServer::GuildServiceOf(
    const ChatSession& session) const {
  return guilds_ == nullptr ? nullptr : guilds_->Find(session.world_id());
}

ChatSession* ChatServer::FindSession(const uint32_t character_id) const {
  const auto found = sessions_by_character_.find(character_id);
  return found == sessions_by_character_.end() ? nullptr : found->second;
}

bool ChatServer::AdmitPacket(ChatSession& session, const uint16_t opcode) {
  const auto chat_opcode = static_cast<ChatClient>(opcode);
  if (!session.logged_in()) {
    if (!session.CountPacketBeforeLogin()) {
      util::LogWarn("[{}] {} sent too many packets before its chat login.",
                    name(), session.socket().address());
      session.socket().Close();
      return false;
    }
    return IsAdmittedBeforeLogin(chat_opcode);
  }
  if (FindSession(session.character_id()) != &session) {
    return false;
  }
  if (chat_opcode == ChatClient::kLoginRequest) {
    util::LogWarn("[{}] Character {} sent a second chat login.", name(),
                  session.character_id());
    session.socket().Close();
    return false;
  }
  if (chat_opcode == ChatClient::kAliveAck) {
    return true;
  }
  if (!session.TakeRequest(ChatClock::now())) {
    util::LogDebug("[{}] Dropped chat opcode {} from character {}: too fast.",
                   name(), opcode, session.character_id());
    return false;
  }
  return true;
}

void ChatServer::CheckLine(
    const ChatSession& session, const std::string_view text,
    std::move_only_function<void(std::string)> accepted) {
  const auto found = characters_.find(session.character_id());
  if (found == characters_.end() || found->second.home == nullptr) {
    util::LogDebug("[{}] Character {} chats where no line can be checked.",
                   name(), session.character_id());
    return;
  }
  found->second.home->CheckChatLine(ChatLineCheck{
      .character_id = session.character_id(),
      .text = std::string(text),
      .done = [this, accepted = std::move(accepted)](const bool ok,
                                                     std::string line) mutable {
        if (!ok) {
          return;
        }
        asio::post(game_context_, [accepted = std::move(accepted),
                                   line = std::move(line)] mutable {
          accepted(std::move(line));
        });
      }});
}

void ChatServer::DeliverGuildChat(const uint32_t speaker_id,
                                  const uint32_t speaker_account_id,
                                  const uint8_t world_id,
                                  const std::string& text,
                                  const std::vector<uint32_t>& member_ids) {
  if (stopped_ || member_ids.empty()) {
    return;
  }
  const net::OutPacket packet = net::packets::chat_socket::GuildChatMessage(
      speaker_account_id, speaker_id, util::NowUnixMillis(), text);
  std::vector<uint32_t> missed;
  size_t recipients = 0;
  const ChatSession* logged = nullptr;
  for (const uint32_t member_id : member_ids) {
    if (ChatSession* member = FindSession(member_id);
        member != nullptr && member->world_id() == world_id) {
      member->socket().SendBroadcastPacket(packet);
      ++recipients;
      logged = member;
    } else if (member_id != speaker_id) {
      missed.push_back(member_id);
    }
  }
  if (logged != nullptr) {
    logged->socket().LogBroadcast(packet, recipients);
  }
  if (!missed.empty() && guilds_ != nullptr) {
    if (world::guild::GuildService* guilds = guilds_->Find(world_id);
        guilds != nullptr) {
      guilds->SendGuildChat(speaker_id, std::move(missed), text);
    }
  }
}

void ChatServer::DeliverFriendChat(
    const uint32_t speaker_id, const uint32_t speaker_account_id,
    const uint8_t world_id, const std::string& text,
    const world::friends::FriendChatRecipients& recipients) {
  if (stopped_) {
    return;
  }
  const net::OutPacket packet = net::packets::chat_socket::FriendChatMessage(
      speaker_account_id, speaker_id, util::NowUnixMillis(), text);
  world::friends::FriendChatRecipients missed;
  size_t sent = 0;
  const ChatSession* logged = nullptr;
  for (const uint32_t recipient :
       std::span(recipients.ids).first(recipients.count)) {
    if (ChatSession* session = FindSession(recipient);
        session != nullptr && session->world_id() == world_id) {
      session->socket().SendBroadcastPacket(packet);
      ++sent;
      logged = session;
    } else {
      missed.Add(recipient);
    }
  }
  if (ChatSession* speaker = FindSession(speaker_id)) {
    speaker->socket().SendBroadcastPacket(packet);
    ++sent;
    logged = speaker;
  }
  if (logged != nullptr) {
    logged->socket().LogBroadcast(packet, sent);
  }
  if (missed.count != 0) {
    if (world::friends::FriendService* friends = friends_->Find(world_id)) {
      friends->SendFriendChat(speaker_id, missed, text);
    }
  }
}

void ChatServer::CloseSession(const uint32_t character_id) {
  const auto found = sessions_by_character_.find(character_id);
  if (found == sessions_by_character_.end()) {
    return;
  }
  ChatSession* session = found->second;
  sessions_by_character_.erase(found);
  session->socket().Close();
}

}  // namespace lonems::server
