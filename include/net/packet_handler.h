#ifndef LONEMS_NET_PACKET_HANDLER_H_
#define LONEMS_NET_PACKET_HANDLER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/log.h"

namespace lonems::net {

// A role whose client sends another opcode set declares Server::ClientOpcode
template <typename Server>
struct ClientOpcodeOf {
  using Type = opcode::Client;
};

template <typename Server>
  requires requires { typename Server::ClientOpcode; }
struct ClientOpcodeOf<Server> {
  using Type = Server::ClientOpcode;
};

template <typename Server>
class PacketHandlerRegistry {
 public:
  using Client = Server::Client;
  using Opcode = ClientOpcodeOf<Server>::Type;
  using SocketHandler = void (*)(Server&, ClientSocket&, InPacket&);
  using ClientHandler = void (*)(Server&, Client&, InPacket&);

  struct Entry {
    SocketHandler socket_handler = nullptr;
    ClientHandler client_handler = nullptr;
  };

  static PacketHandlerRegistry& Instance() {
    static PacketHandlerRegistry registry;
    return registry;
  }

  bool Register(Opcode opcode, std::string_view name, SocketHandler handler) {
    Entry* entry = Claim(opcode, name);
    if (entry == nullptr) {
      return false;
    }
    entry->socket_handler = handler;
    return true;
  }

  bool Register(Opcode opcode, std::string_view name, ClientHandler handler) {
    Entry* entry = Claim(opcode, name);
    if (entry == nullptr) {
      return false;
    }
    entry->client_handler = handler;
    return true;
  }

  [[nodiscard]] const Entry& Find(uint16_t opcode) const {
    static constexpr Entry kEmpty{};
    return opcode < kOpcodeSpace ? entries_[opcode] : kEmpty;
  }

  void LogRegistrations(std::string_view server_name) const {
    util::LogInfo("[{}] {} packet handlers registered, {} awaiting opcodes.",
                  server_name, registered_count_, pending_count_);
    if (!duplicates_.empty()) {
      util::LogError(
          "[{}] Handlers registered for an opcode that already has one: {}",
          server_name, Join(duplicates_));
    }
    if (!out_of_range_.empty()) {
      util::LogError(
          "[{}] Handlers registered past the dispatch table ceiling ({}): {}",
          server_name, kOpcodeSpace, Join(out_of_range_));
    }
  }

 private:
  static constexpr size_t kOpcodeSpace =
      std::is_same_v<Opcode, opcode::ChatClient> ? 32 : 1024;
  static_assert(!std::is_same_v<Opcode, opcode::Client> ||
                static_cast<size_t>(opcode::Client::kArcadeMapTimeout) <
                    kOpcodeSpace);
  static_assert(
      !std::is_same_v<Opcode, opcode::ChatClient> ||
      static_cast<size_t>(opcode::ChatClient::kUpdateLastReadDateRequest) <
          kOpcodeSpace);

  Entry* Claim(Opcode opcode, std::string_view name) {
    if (!IsKnown(opcode)) {
      ++pending_count_;
      return nullptr;
    }
    const auto index = static_cast<uint16_t>(opcode);
    if (index >= kOpcodeSpace) {
      out_of_range_.push_back(name);
      return nullptr;
    }
    Entry& entry = entries_[index];
    if (entry.socket_handler != nullptr || entry.client_handler != nullptr) {
      duplicates_.push_back(name);
      return nullptr;
    }
    ++registered_count_;
    return &entry;
  }

  static std::string Join(const std::vector<std::string_view>& names) {
    std::string joined;
    for (const std::string_view name : names) {
      if (!joined.empty()) {
        joined += ", ";
      }
      joined += name;
    }
    return joined;
  }

  std::array<Entry, kOpcodeSpace> entries_{};
  std::vector<std::string_view> duplicates_;
  std::vector<std::string_view> out_of_range_;
  size_t registered_count_ = 0;
  size_t pending_count_ = 0;
};

template <typename Server>
void DispatchPacket(Server& server, std::string_view server_name,
                    ClientSocket& socket, InPacket& packet) {
  using Registry = PacketHandlerRegistry<Server>;
  const uint16_t opcode = packet.Decode2();
  const typename Registry::Entry& entry = Registry::Instance().Find(opcode);
  if (entry.socket_handler != nullptr) {
    entry.socket_handler(server, socket, packet);
    return;
  }
  if (entry.client_handler == nullptr) {
    LogUnhandledPacket(server_name, socket, opcode, packet);
    return;
  }
  auto* client = socket.context<typename Server::Client>();
  if (client == nullptr) {
    util::LogWarn("[{}] {} sent opcode {} before its client was attached.",
                  server_name, socket.address(), opcode);
    return;
  }
  entry.client_handler(server, *client, packet);
}

// Runs a deferred reply if the client is still here. A throw disconnects it
template <typename Client, typename Function>
void RunForClient(std::string_view server_name,
                  const std::weak_ptr<Client>& weak, Function&& function) {
  const std::shared_ptr<Client> client = weak.lock();
  if (client == nullptr) {
    return;
  }
  try {
    std::forward<Function>(function)(*client);
  } catch (const std::exception& error) {
    util::LogError("[{}] Reply to {} threw, disconnecting: {}", server_name,
                   client->socket().address(), error.what());
    client->socket().Close();
  } catch (...) {
    util::LogError("[{}] Reply to {} threw, disconnecting: unknown exception",
                   server_name, client->socket().address());
    client->socket().Close();
  }
}

}  // namespace lonems::net

#define LONEMS_PACKET_HANDLER_CONCAT_(a, b) a##b
#define LONEMS_PACKET_HANDLER_CONCAT(a, b) LONEMS_PACKET_HANDLER_CONCAT_(a, b)

#define LONEMS_PACKET_HANDLER_IMPL(Server, Opcode, Function, Registered, \
                                   Target, target)                       \
  static void Function(Server& server, Target& target,                   \
                       ::lonems::net::InPacket& packet);                 \
  [[maybe_unused]] static const bool Registered =                        \
      ::lonems::net::PacketHandlerRegistry<Server>::Instance().Register( \
          ::lonems::net::Opcode, #Opcode, &Function);                    \
  static void Function([[maybe_unused]] Server& server,                  \
                       [[maybe_unused]] Target& target,                  \
                       [[maybe_unused]] ::lonems::net::InPacket& packet)

// Decorator-style: LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kOp) {}
#define LONEMS_PACKET_HANDLER(Server, Opcode)                                  \
  LONEMS_PACKET_HANDLER_IMPL(                                                  \
      Server, Opcode, LONEMS_PACKET_HANDLER_CONCAT(OnPacket_, __COUNTER__),    \
      LONEMS_PACKET_HANDLER_CONCAT(kRegistered_, __COUNTER__), Server::Client, \
      client)

// Same, for packets handled before a client is attached: `socket` in scope
#define LONEMS_SOCKET_PACKET_HANDLER(Server, Opcode)                        \
  LONEMS_PACKET_HANDLER_IMPL(                                               \
      Server, Opcode, LONEMS_PACKET_HANDLER_CONCAT(OnPacket_, __COUNTER__), \
      LONEMS_PACKET_HANDLER_CONCAT(kRegistered_, __COUNTER__),              \
      ::lonems::net::ClientSocket, socket)

#endif  // LONEMS_NET_PACKET_HANDLER_H_
