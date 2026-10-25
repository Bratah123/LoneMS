#ifndef LONEMS_NET_PACKET_HANDLER_H_
#define LONEMS_NET_PACKET_HANDLER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/log.h"

namespace lonems::net {

template <typename Server>
class PacketHandlerRegistry {
 public:
  using Handler = void (*)(Server&, ClientSocket&, InPacket&);

  static PacketHandlerRegistry& Instance() {
    static PacketHandlerRegistry registry;
    return registry;
  }

  bool Register(ClientOpcode opcode, std::string_view name, Handler handler) {
    if (!IsKnown(opcode)) {
      pending_.push_back(name);
      return false;
    }
    const auto slot = static_cast<uint16_t>(opcode);
    if (handlers_[slot] != nullptr) {
      duplicates_.push_back(name);
      return false;
    }
    handlers_[slot] = handler;
    ++registered_count_;
    return true;
  }

  Handler Find(uint16_t opcode) const { return handlers_[opcode]; }

  void LogRegistrations(std::string_view server_name) const {
    util::LogInfo("[{}] {} packet handlers registered, {} awaiting opcodes{}{}",
                  server_name, registered_count_, pending_.size(),
                  pending_.empty() ? "." : ": ", Join(pending_));
    if (!duplicates_.empty()) {
      util::LogError(
          "[{}] Handlers registered for an opcode that already has one: {}",
          server_name, Join(duplicates_));
    }
  }

 private:
  static constexpr size_t kOpcodeSpace = 0x10000;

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

  std::array<Handler, kOpcodeSpace> handlers_{};
  std::vector<std::string_view> pending_;
  std::vector<std::string_view> duplicates_;
  size_t registered_count_ = 0;
};

template <typename Server>
void DispatchPacket(Server& server, std::string_view server_name,
                    ClientSocket& socket, InPacket& packet) {
  const uint16_t opcode = packet.Decode2();
  const auto handler = PacketHandlerRegistry<Server>::Instance().Find(opcode);
  if (handler == nullptr) {
    LogUnhandledPacket(server_name, socket, opcode, packet);
    return;
  }
  handler(server, socket, packet);
}

}  // namespace lonems::net

// Decorator-style handler: LONEMS_PACKET_HANDLER(LoginServer, kOp) { ... }
#define LONEMS_PACKET_HANDLER(Server, Opcode)                                \
  static void OnPacket_##Opcode(Server& server,                              \
                                ::lonems::net::ClientSocket& socket,         \
                                ::lonems::net::InPacket& packet);            \
  [[maybe_unused]] static const bool kRegistered_##Opcode =                  \
      ::lonems::net::PacketHandlerRegistry<Server>::Instance().Register(     \
          ::lonems::net::ClientOpcode::Opcode, #Opcode, &OnPacket_##Opcode); \
  static void OnPacket_##Opcode(                                             \
      [[maybe_unused]] Server& server,                                       \
      [[maybe_unused]] ::lonems::net::ClientSocket& socket,                  \
      [[maybe_unused]] ::lonems::net::InPacket& packet)

#endif  // LONEMS_NET_PACKET_HANDLER_H_
