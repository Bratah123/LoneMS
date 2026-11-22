#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "client/client_dump_log.h"
#include "client/client_environment.h"
#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/login/login_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

template <typename Client>
void OnUpdateClientEnvironment(const std::string_view server_name,
                               Client& client, net::InPacket& packet) {
  client::ClientEnvironment environment;
  environment.Decode(packet);
  if (packet.failed()) {
    util::LogWarn("[{}] {} sent a malformed client environment.", server_name,
                  client.socket().address());
    return;
  }
  client.set_client_environment(std::move(environment));
}

constexpr size_t kMaxLoggedDumpBytes = 256;

std::string_view ReportedOpcodeName(const client::ClientDumpLog& dump) {
  const std::optional<uint16_t> opcode = dump.last_opcode();
  if (!opcode) {
    return "no packet";
  }
  const std::string_view name =
      net::OpcodeName(static_cast<net::opcode::Server>(*opcode));
  return name.empty() ? "unnamed" : name;
}

void OnClientDumpLog(const std::string_view server_name,
                     const net::ClientSocket& socket, net::InPacket& packet) {
  client::ClientDumpLog dump;
  dump.Decode(packet);
  if (packet.failed()) {
    util::LogWarn("[{}] {} sent a malformed client dump log.", server_name,
                  socket.address());
    return;
  }
  const std::span<const uint8_t> payload = dump.last_payload();
  util::LogError(
      "[{}] Client crash report from {}: {} (error code {}), last packet "
      "{} ({}), {} payload bytes: {}",
      server_name, socket.address(), client::ClientDumpLogTypeName(dump.type),
      dump.error_code, ReportedOpcodeName(dump), dump.last_opcode().value_or(0),
      payload.size(),
      util::HexDump(
          payload.first(std::min(payload.size(), kMaxLoggedDumpBytes))));
}

}  // namespace

LONEMS_SOCKET_PACKET_HANDLER(LoginServer, opcode::Client::kClientDumpLog) {
  OnClientDumpLog("LoginServer", socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(ChannelServer, opcode::Client::kClientDumpLog) {
  OnClientDumpLog("ChannelServer", socket, packet);
}

LONEMS_SOCKET_PACKET_HANDLER(CashShopServer, opcode::Client::kClientDumpLog) {
  OnClientDumpLog("CashShopServer", socket, packet);
}

LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kUpdateClientEnvironment) {
  OnUpdateClientEnvironment("LoginServer", client, packet);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUpdateClientEnvironment) {
  OnUpdateClientEnvironment("ChannelServer", client, packet);
}

LONEMS_PACKET_HANDLER(CashShopServer,
                      opcode::Client::kUpdateClientEnvironment) {
  OnUpdateClientEnvironment("CashShopServer", client, packet);
}

}  // namespace lonems::server
