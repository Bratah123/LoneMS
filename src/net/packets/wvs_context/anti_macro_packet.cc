#include "net/packets/wvs_context/anti_macro_packet.h"

#include <cstdint>
#include <span>
#include <utility>

#include "game/anti_macro/anti_macro.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// _CreateCanvasFromJpegPacket 0x16D03C0: u32 size, then the JPEG bytes
OutPacket AntiMacroQuestion(const game::anti_macro::AntiMacroQuestion& question,
                            const std::span<const uint8_t> jpeg) {
  OutPacket packet(opcode::Server::kAntiMacroResult);
  packet.Encode1(std::to_underlying(AntiMacroResultType::kRes));
  packet.Encode1(std::to_underlying(question.type));
  packet.Encode1(question.first() ? 1 : 0);
  packet.Encode1(question.refresh_count);
  packet.Encode4(static_cast<uint32_t>(jpeg.size()));
  packet.EncodeBuffer(jpeg);
  return packet;
}

OutPacket AntiMacroEnd(const AntiMacroResultType mode,
                       const game::anti_macro::AntiMacroType type) {
  OutPacket packet(opcode::Server::kAntiMacroResult);
  packet.Encode1(std::to_underlying(mode));
  packet.Encode1(std::to_underlying(type));
  return packet;
}

OutPacket AntiMacroBombResult(const AntiMacroBombResultType mode,
                              const uint32_t field_id, const uint32_t channel) {
  OutPacket packet(opcode::Server::kAntiMacroBombResult);
  packet.Encode1(std::to_underlying(mode));
  packet.Encode4(field_id);
  packet.Encode4(channel);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
