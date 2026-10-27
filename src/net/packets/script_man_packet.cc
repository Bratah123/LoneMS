#include "net/packets/script_man_packet.h"

#include <cstdint>
#include <variant>

#include "net/opcodes.h"
#include "net/packet.h"
#include "script/script_message.h"

namespace lonems::net::packets::script_man {

namespace {

// OnScriptMessage 0xC4B276: read, then ignored by every dialog. KessokuMS 4.
constexpr uint8_t kUnknownSpeakerTypeId = 4;
// OnScriptMessage 0xC4B282: a u32 template override follows when nonzero.
constexpr uint8_t kNoSpeakerTemplateOverride = 0;

}  // namespace

// CScriptMan::OnScriptMessage 0xC4B230
OutPacket ScriptMessage(const script::ScriptSpeaker& speaker,
                        const script::ScriptMessage& message) {
  OutPacket packet(opcode::Server::kScriptMessage);
  packet.Encode1(kUnknownSpeakerTypeId);
  packet.Encode4(static_cast<uint32_t>(speaker.template_id));
  packet.Encode1(kNoSpeakerTemplateOverride);
  packet.Encode1(static_cast<uint8_t>(script::MessageType(message)));
  packet.Encode1(static_cast<uint8_t>(speaker.param));
  packet.Encode1(speaker.color);
  std::visit([&](const auto& value) { value.Encode(packet); }, message);
  return packet;
}

}  // namespace lonems::net::packets::script_man
