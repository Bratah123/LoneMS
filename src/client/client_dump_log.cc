#include "client/client_dump_log.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::client {

namespace {

constexpr size_t kOpcodeLength = sizeof(uint16_t);

}  // namespace

void ClientDumpLog::Decode(net::InPacket& packet) {
  type = static_cast<ClientDumpLogType>(packet.Decode2());
  error_code = packet.Decode4();
  last_packet = packet.DecodeBuffer(packet.Decode2());
}

std::optional<uint16_t> ClientDumpLog::last_opcode() const {
  if (last_packet.size() < kBackupPacketHeaderLength + kOpcodeLength) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(
      last_packet[kBackupPacketHeaderLength] |
      (last_packet[kBackupPacketHeaderLength + 1] << 8U));
}

std::span<const uint8_t> ClientDumpLog::last_payload() const {
  if (last_packet.size() < kBackupPacketHeaderLength + kOpcodeLength) {
    return {};
  }
  return last_packet.subspan(kBackupPacketHeaderLength + kOpcodeLength);
}

std::string_view ClientDumpLogTypeName(const ClientDumpLogType type) {
  switch (type) {
    case ClientDumpLogType::kDecodeFailed:
      return "decode failed";
    case ClientDumpLogType::kUnhandledException:
      return "unhandled exception";
    case ClientDumpLogType::kDisconnectException:
      return "disconnect exception";
  }
  return "unknown type";
}

}  // namespace lonems::client
