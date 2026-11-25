#ifndef LONEMS_SERVER_CHAT_CHAT_SERVER_H_
#define LONEMS_SERVER_CHAT_CHAT_SERVER_H_

#include <asio/io_context.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "client/client_identity.h"
#include "net/client_socket.h"
#include "net/io_context_pool.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/tcp_server.h"
#include "server/client_table.h"
#include "server/migration/account_sessions.h"
#include "world/friends/friend.h"
#include "world/friends/friend_service.h"
#include "world/guild/guild_service.h"

namespace lonems::server {

// Requests one chat session may send a second past its burst
inline constexpr int64_t kChatRequestsPerSecond = 4;
inline constexpr int64_t kChatRequestBurst = 16;
// Packets a connection may send before it logs in, and failed logins
inline constexpr size_t kMaxChatPacketsBeforeLogin = 8;
inline constexpr size_t kMaxFailedChatLogins = 2;
// CWvsContext::EncodeAllAccountIDOfFriendAndMe 0x17248A0 sends a u32 count
inline constexpr uint32_t kMaxFriendChatAccountIds = 1024;

// A line the chat server asks the user's game role to check
struct ChatLineCheck {
  uint32_t character_id = 0;
  std::string text;
  // Runs on the home's context, with accepted false when the line is dropped
  std::move_only_function<void(bool accepted, std::string text)> done;
};

// The game role a user plays on. CheckChatLine may be called from any thread
class ChatHome {
 public:
  ChatHome() = default;
  ChatHome(const ChatHome&) = delete;
  ChatHome& operator=(const ChatHome&) = delete;
  ChatHome(ChatHome&&) = delete;
  ChatHome& operator=(ChatHome&&) = delete;
  virtual ~ChatHome() = default;

  // The mute and CChatHelper rules of CP 113, applied to a chat socket line
  virtual void CheckChatLine(ChatLineCheck check) = 0;
};

// What a game role reports about a user a chat login may name
struct ChatCharacter {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  SessionId session = 0;
  client::ClientKey client_key{};
  uint8_t world_id = 0;
  // nullptr in the cash shop, where no line is checked
  ChatHome* home = nullptr;
};

// CChatSocket::SendLogin 0x601810, CNP 1
struct ChatLoginRequest {
  // CWvsContext+8540
  uint32_t account_id = 0;
  // A literal 1, meaning unknown
  uint32_t unknown_login_constant = 0;
  // CWvsContext+8713, the client key MigrateIn sends
  client::ClientKey client_key{};
  // CWvsContext+31140 == 1 (KMST m_nMessengerMode)
  bool messenger_mode = false;
  // CWvsContext+8724
  uint32_t character_id = 0;

  // The name, gender, level and job after it are the server's to know
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// Server-only. One CChatSocket connection
class ChatSession : public std::enable_shared_from_this<ChatSession> {
 public:
  explicit ChatSession(std::shared_ptr<net::ClientSocket> socket);

  [[nodiscard]] net::ClientSocket& socket() const { return *socket_; }
  [[nodiscard]] bool logged_in() const { return character_id_ != 0; }
  [[nodiscard]] uint32_t character_id() const { return character_id_; }
  [[nodiscard]] uint32_t account_id() const { return account_id_; }
  [[nodiscard]] uint8_t world_id() const { return world_id_; }
  [[nodiscard]] SessionId session() const { return session_; }
  [[nodiscard]] bool messenger_mode() const { return messenger_mode_; }

  void LogIn(const ChatCharacter& character, bool messenger_mode);
  // False once the connection sent too many packets before its login
  [[nodiscard]] bool CountPacketBeforeLogin();
  // False once the connection failed too many logins
  [[nodiscard]] bool CountFailedLogin();
  // One request from the session's budget. False drops it
  [[nodiscard]] bool TakeRequest(std::chrono::steady_clock::time_point now);

 private:
  std::shared_ptr<net::ClientSocket> socket_;
  uint32_t character_id_ = 0;
  uint32_t account_id_ = 0;
  uint8_t world_id_ = 0;
  SessionId session_ = 0;
  bool messenger_mode_ = false;
  size_t packets_before_login_ = 0;
  size_t failed_logins_ = 0;
  int64_t request_budget_ = 0;
  std::chrono::steady_clock::time_point request_refilled_;
};

// Server-only. The chat server (CChatSocket's peer): guild and friend lines
class ChatServer : public net::PacketHandler {
 public:
  using Client = ChatSession;
  using ClientOpcode = net::opcode::ChatClient;

  ChatServer(net::IoContextPool& network_pool, net::IoContextPool& game_pool,
             uint16_t port);

  // Before Start. Without it guild chat is refused
  void set_guild_services(world::guild::GuildServices& guilds) {
    guilds_ = &guilds;
  }
  // Before Start. Without it friend chat is dropped
  void set_friend_services(world::friends::FriendServices& friends) {
    friends_ = &friends;
  }
  void Start();
  void StopNetwork();
  // Closes every chat session and refuses new logins, returns the count
  size_t Shutdown();

  void OnConnect(net::ClientSocket& socket) override;
  void OnPacket(net::ClientSocket& socket, net::InPacket& packet) override;
  void OnClose(net::ClientSocket& socket) override;

  // Any thread. A channel or the cash shop took the user in
  void OnUserEnter(ChatCharacter character);
  // Any thread. The user left the game, so its chat session closes
  void OnUserLeave(uint32_t character_id, SessionId session);

  void Login(ChatSession& session, const ChatLoginRequest& request);
  // LNP 1 with a nonzero result, and a close after kMaxFailedChatLogins
  void RefuseLogin(ChatSession& session) const;
  void EnterGuildChatRoom(ChatSession& session, uint32_t guild_id);
  void SendGuildChat(ChatSession& session, uint32_t guild_id,
                     std::string_view text);
  void SendFriendChat(ChatSession& session, std::string_view text);

  [[nodiscard]] asio::io_context& game_context() { return game_context_; }
  [[nodiscard]] const std::string& name() const { return tcp_server_.name(); }

 private:
  [[nodiscard]] world::guild::GuildService* GuildServiceOf(
      const ChatSession& session) const;
  [[nodiscard]] ChatSession* FindSession(uint32_t character_id) const;
  [[nodiscard]] bool AdmitPacket(ChatSession& session, uint16_t opcode);
  void CheckLine(const ChatSession& session, std::string_view text,
                 std::move_only_function<void(std::string)> accepted);
  void DeliverGuildChat(uint32_t speaker_id, uint32_t speaker_account_id,
                        uint8_t world_id, const std::string& text,
                        const std::vector<uint32_t>& member_ids);
  void DeliverFriendChat(
      uint32_t speaker_id, uint32_t speaker_account_id, uint8_t world_id,
      const std::string& text,
      const world::friends::FriendChatRecipients& recipients);
  void CloseSession(uint32_t character_id);

  asio::io_context& game_context_;
  world::guild::GuildServices* guilds_ = nullptr;
  world::friends::FriendServices* friends_ = nullptr;
  ClientTable<ChatSession> sessions_;
  std::unordered_map<uint32_t, ChatCharacter> characters_;
  std::unordered_map<uint32_t, ChatSession*> sessions_by_character_;
  bool stopped_ = false;
  net::TcpServer tcp_server_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHAT_CHAT_SERVER_H_
