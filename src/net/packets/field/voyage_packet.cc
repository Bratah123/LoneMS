#include "net/packets/field/voyage_packet.h"

#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

namespace {

OutPacket VoyagePacket(const VoyagePacketType type) {
  OutPacket packet(opcode::Server::kVoyagePacket);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

// The running-voyage prefix both field types decode after fresh = 0
void EncodeProgress(OutPacket& packet, const VoyageProgress& progress) {
  packet.Encode4(progress.elapsed_ms);
  packet.Encode4(progress.shortened_ms);
  packet.Encode4(progress.kills);
  packet.Encode1(progress.clock_running ? 1 : 0);
  packet.Encode1(progress.wave.has_value() ? 1 : 0);
  if (progress.wave) {
    packet.Encode4(progress.wave->elapsed_ms);
    packet.Encode4(progress.wave->limit_ms);
    packet.Encode1(std::to_underlying(progress.wave->kind));
  }
}

void EncodeOperands(OutPacket& packet, const VoyageResultOperands& result) {
  packet.Encode4(result.offset);
  packet.Encode4(result.basic);
  packet.Encode4(result.bonus);
}

}  // namespace

OutPacket SoloVoyageInitPacket(const SoloVoyageInit& init) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kInit);
  constexpr bool kTutorial = false;
  packet.Encode4(init.power_up);
  packet.Encode4(init.target_up);
  packet.Encode4(init.unknown_value6464);
  packet.Encode1(kTutorial ? 1 : 0);
  packet.Encode4(init.destination);
  packet.Encode1(init.progress ? 0 : 1);
  if (init.progress) {
    EncodeProgress(packet, *init.progress);
    packet.Encode1(init.result.has_value() ? 1 : 0);
    if (init.result) {
      EncodeOperands(packet, *init.result);
    }
  }
  return packet;
}

OutPacket MerchantUnionInitPacket(const MerchantUnionInit& init) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kInit);
  packet.Encode4(init.destination);
  packet.Encode4(init.cargo);
  packet.Encode1(init.progress ? 0 : 1);
  if (init.progress) {
    EncodeProgress(packet, *init.progress);
    packet.Encode1(init.completed ? 1 : 0);
  }
  return packet;
}

OutPacket SoloVoyageCompletePacket(const SoloVoyageComplete& complete) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kComplete);
  packet.Encode1(complete.time_ms.has_value() ? 1 : 0);
  if (complete.time_ms) {
    packet.Encode4(*complete.time_ms);
  }
  packet.Encode4(complete.shortened_ms);
  packet.Encode4(complete.kills);
  EncodeOperands(packet, complete.result);
  packet.Encode1(complete.destination);
  packet.Encode4(complete.voyage_count);
  return packet;
}

OutPacket MerchantUnionCompletePacket() {
  return VoyagePacket(VoyagePacketType::kComplete);
}

OutPacket VoyageKills(const uint32_t kills) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kKills);
  packet.Encode4(kills);
  return packet;
}

OutPacket VoyageWaveStart(const uint32_t duration_ms,
                          const VoyageWaveKind kind) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kWaveStart);
  packet.Encode4(duration_ms);
  packet.Encode1(std::to_underlying(kind));
  return packet;
}

OutPacket SoloVoyageWaveEnd(const uint32_t shortened_ms) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kWaveEnd);
  packet.Encode4(shortened_ms);
  return packet;
}

OutPacket MerchantUnionWaveEnd(const uint32_t shortened_ms,
                               const bool cargo_preserved) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kWaveEnd);
  packet.Encode4(shortened_ms);
  packet.Encode1(cargo_preserved ? 1 : 0);
  return packet;
}

OutPacket VoyageClockStart() {
  return VoyagePacket(VoyagePacketType::kClockStart);
}

OutPacket MerchantUnionRanking(
    const std::span<const MerchantUnionRankRow> rows) {
  OutPacket packet = VoyagePacket(VoyagePacketType::kRanking);
  packet.Encode1(static_cast<uint8_t>(rows.size()));
  for (const MerchantUnionRankRow& row : rows) {
    packet.Encode4(row.unknown_value0);
    packet.EncodeStr(row.name);
  }
  return packet;
}

}  // namespace lonems::net::packets::field
