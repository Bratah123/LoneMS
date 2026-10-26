#ifndef LONEMS_CLIENT_CLIENT_DUMP_LOG_H_
#define LONEMS_CLIENT_CLIENT_DUMP_LOG_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::client {

// CWvsApp_SendBackupPacket 0x16543B0 nType: which client path reported.
enum class ClientDumpLogType : uint16_t {
  kDecodeFailed = 1,
  kUnhandledException = 2,
  kDisconnectException = 3,
};

// CInPacket throws ZException 0x26 (Error 38) when a Decode runs past the end.
inline constexpr uint32_t kDecodeFailedErrorCode = 0x26;
// The backed-up packet starts with the 4-byte packet header, then the opcode.
inline constexpr size_t kBackupPacketHeaderLength = 4;

struct ClientDumpLog {
  ClientDumpLogType type = ClientDumpLogType::kDecodeFailed;
  uint32_t error_code = 0;
  std::span<const uint8_t> last_packet;

  void Decode(net::InPacket& packet);

  [[nodiscard]] std::optional<uint16_t> last_opcode() const;
  [[nodiscard]] std::span<const uint8_t> last_payload() const;
};

[[nodiscard]] std::string_view ClientDumpLogTypeName(ClientDumpLogType type);

}  // namespace lonems::client

#endif  // LONEMS_CLIENT_CLIENT_DUMP_LOG_H_
