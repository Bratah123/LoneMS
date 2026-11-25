#include "net/packets/field/rhythm_game_jp_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/avatar_look.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::rhythm_game_jp {

namespace {

// CField_RhythmGameJp::OnMusicInit 0x868060 -> field +1602, no reader found
constexpr uint16_t kUnknownStarStepMusic1602 = 0;
// CField_RhythmGameJp::OnMusicInit 0x868060 -> field +1601, no reader found
constexpr uint8_t kUnknownStarStepMusic1601 = 0;
// CField_RhythmGameJp::OnMusicInit 0x868060 -> field +1604, no reader found
constexpr int32_t kUnknownStarStepMusic1604 = 0;
// PARTICIPANT::Decode 0xD3A4F0 -> record +24, no reader found
constexpr int32_t kUnknownStarStepParticipant24 = 0;

}  // namespace

void RhythmGameJpParticipant::Encode(
    OutPacket& packet, const game::character::AvatarLook& look) const {
  packet.Encode4(character_id);
  packet.EncodeStr(name);
  packet.Encode4(static_cast<uint32_t>(slot));
  packet.Encode4(slot_npc_object_id);
  packet.Encode4(static_cast<uint32_t>(step));
  packet.Encode4(static_cast<uint32_t>(best_step));
  packet.Encode4(static_cast<uint32_t>(kUnknownStarStepParticipant24));
  look.Encode(packet);
}

OutPacket RhythmGameJpMusicInit(const std::string_view bgm_path,
                                const int32_t note_skin) {
  OutPacket packet(opcode::Server::kRhythmGameJpMusicInit);
  packet.Encode2(kUnknownStarStepMusic1602);
  packet.Encode1(kUnknownStarStepMusic1601);
  packet.EncodeStr(bgm_path);
  packet.Encode4(static_cast<uint32_t>(kUnknownStarStepMusic1604));
  packet.Encode4(static_cast<uint32_t>(note_skin));
  return packet;
}

OutPacket RhythmGameJpStartCountDown() {
  return OutPacket(opcode::Server::kRhythmGameJpStartCountDown);
}

OutPacket RhythmGameJpParticipantInfo(
    const RhythmGameJpParticipantMode mode,
    const RhythmGameJpParticipant& participant,
    const game::character::AvatarLook& look) {
  OutPacket packet(opcode::Server::kRhythmGameJpParticipantInfo);
  packet.Encode1(std::to_underlying(mode));
  participant.Encode(packet, look);
  return packet;
}

OutPacket RhythmGameJpResult() {
  return OutPacket(opcode::Server::kRhythmGameJpResult);
}

OutPacket RhythmGameJpEmotion(const uint32_t character_id,
                              const int32_t emotion) {
  OutPacket packet(opcode::Server::kRhythmGameJpEmotion);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(emotion));
  return packet;
}

OutPacket RhythmGameJpNoteSequence(
    const uint32_t sequence_id, const int32_t limit_ms,
    const std::span<const RhythmGameJpNote> notes) {
  OutPacket packet(opcode::Server::kRhythmGameJpNoteSequence);
  packet.Encode4(sequence_id);
  packet.Encode4(static_cast<uint32_t>(limit_ms));
  packet.Encode4(static_cast<uint32_t>(notes.size()));
  for (const RhythmGameJpNote note : notes) {
    packet.Encode1(std::to_underlying(note));
  }
  return packet;
}

OutPacket RhythmGameJpNoteOutcome(const uint32_t next_sequence_id,
                                  const int32_t step, const bool clear,
                                  const bool timeout) {
  OutPacket packet(opcode::Server::kRhythmGameJpNoteOutcome);
  packet.Encode4(next_sequence_id);
  packet.Encode4(static_cast<uint32_t>(step));
  packet.Encode1(clear ? 1 : 0);
  packet.Encode1(timeout ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::rhythm_game_jp
