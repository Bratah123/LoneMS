#ifndef LONEMS_NET_PACKETS_FIELD_RHYTHM_GAME_JP_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_RHYTHM_GAME_JP_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/avatar_look.h"
#include "net/packet.h"

namespace lonems::net::packets::rhythm_game_jp {

// CField_RhythmGameJp::OnParticipantInfo 0x869290
enum class RhythmGameJpParticipantMode : uint8_t {
  // Opens the slot's door and draws name, step and best step
  kJoin = 1,
  // Closes the door and drops the participant record
  kLeave = 2,
  kStep = 3,
};

// CUIRhythmGameJp::GetNoteName 0x131BEB0, PlayUI/StepUI/note/<skin>/<name>
enum class RhythmGameJpNote : uint8_t {
  kUp = 0,
  kDown = 1,
  kLeft = 2,
  kRight = 3,
  kSpace = 4,
};

// CField_RhythmGameJp::OnEmotion 0x8683B0 ignores a larger emotion
inline constexpr int32_t kRhythmGameJpMaxEmotion = 4;
// UIMiniGame.img/custom/element/info/9/0 "Key Note": two note skins
inline constexpr int32_t kRhythmGameJpNoteSkins = 2;

// CField_RhythmGameJp::PARTICIPANT::Decode 0xD3A4F0 before the AvatarLook
struct RhythmGameJpParticipant {
  uint32_t character_id = 0;
  std::string_view name;
  // 0-4: UserSlot/slot<n>, a slot outside it drops the packet
  int32_t slot = 0;
  // SetComponentNPC puts the look on it, nothing when the NPC is missing
  uint32_t slot_npc_object_id = 0;
  int32_t step = 0;
  // The slot's best step and, for the local player, FieldUI/MyBestStep
  int32_t best_step = 0;

  void Encode(OutPacket& packet, const game::character::AvatarLook& look) const;
};

// Dropped unless the field is still waiting, as is LP 984
[[nodiscard]] OutPacket RhythmGameJpMusicInit(std::string_view bgm_path,
                                              int32_t note_skin);
// The client's countdown ends in CP 812 with sequence 0
[[nodiscard]] OutPacket RhythmGameJpStartCountDown();
[[nodiscard]] OutPacket RhythmGameJpParticipantInfo(
    RhythmGameJpParticipantMode mode,
    const RhythmGameJpParticipant& participant,
    const game::character::AvatarLook& look);
// Turns input off. The standings are the LP 985 steps
[[nodiscard]] OutPacket RhythmGameJpResult();
// For the sender's own id this clears its exclusive request
[[nodiscard]] OutPacket RhythmGameJpEmotion(uint32_t character_id,
                                            int32_t emotion);
[[nodiscard]] OutPacket RhythmGameJpNoteSequence(
    uint32_t sequence_id, int32_t limit_ms,
    std::span<const RhythmGameJpNote> notes);
// After the outcome animation the client sends CP 812 with next_sequence_id
[[nodiscard]] OutPacket RhythmGameJpNoteOutcome(uint32_t next_sequence_id,
                                                int32_t step, bool clear,
                                                bool timeout);

}  // namespace lonems::net::packets::rhythm_game_jp

#endif  // LONEMS_NET_PACKETS_FIELD_RHYTHM_GAME_JP_PACKET_H_
