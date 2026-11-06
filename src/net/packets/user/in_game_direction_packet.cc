#include "net/packets/user/in_game_direction_packet.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"
#include "user/direction_mode.h"

namespace lonems::net::packets::user {

namespace {

// 0x1504CAB reads this u8 and drops it
constexpr uint8_t kUnusedDirectionModeByte = 0;
// 0x8F8C97 -> CInGameDirectionNodeInfo+24 = (end == 0), so 1 frees nodes
constexpr uint8_t kNodeEventEnded = 1;
// 0x8F8265 finds no NPC of it, so 0x148C650 centres on CUserLocal
constexpr int32_t kNoCameraNpcTemplate = 0;

OutPacket DirectionEvent(const InGameDirectionEventType type) {
  OutPacket packet(opcode::Server::kInGameDirectionEvent);
  packet.Encode1(static_cast<uint8_t>(type));
  return packet;
}

}  // namespace

OutPacket SetDirectionMode(const bool set, const int32_t delay_ms) {
  OutPacket packet(opcode::Server::kSetDirectionMode);
  packet.Encode1(set ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(delay_ms));
  return packet;
}

OutPacket SetInGameDirectionMode(
    const bool set, const ::lonems::user::InGameDirectionFrame& frame) {
  OutPacket packet(opcode::Server::kSetInGameDirectionMode);
  packet.Encode1(set ? 1 : 0);
  if (set) {
    packet.Encode1(frame.black_frame ? 1 : 0);
    packet.Encode1(frame.frame_arg);
    packet.Encode1(kUnusedDirectionModeByte);
  }
  return packet;
}

OutPacket SetStandAloneMode(const bool on) {
  OutPacket packet(opcode::Server::kSetStandAloneMode);
  packet.Encode1(on ? 1 : 0);
  return packet;
}

OutPacket InCurNodeEventEnd() {
  OutPacket packet(opcode::Server::kInCurNodeEventEnd);
  packet.Encode1(kNodeEventEnded);
  return packet;
}

OutPacket InGameDirectionOneTimeAction(const int32_t action,
                                       const int32_t repeat_ms) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kOneTimeAction);
  packet.Encode4(static_cast<uint32_t>(action));
  packet.Encode4(static_cast<uint32_t>(repeat_ms));
  return packet;
}

OutPacket InGameDirectionDelay(const int32_t delay_ms) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kDelay);
  packet.Encode4(static_cast<uint32_t>(delay_ms));
  return packet;
}

OutPacket InGameDirectionEffect(const DirectionEffect& effect) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kEffect);
  packet.EncodeStr(effect.path);
  packet.Encode4(static_cast<uint32_t>(effect.duration_ms));
  packet.Encode4(static_cast<uint32_t>(effect.x));
  packet.Encode4(static_cast<uint32_t>(effect.y));
  packet.Encode1(effect.z ? 1 : 0);
  if (effect.z) {
    packet.Encode4(static_cast<uint32_t>(*effect.z));
  }
  packet.Encode1(effect.npc ? 1 : 0);
  if (effect.npc) {
    packet.Encode4(effect.npc->object_id);
    packet.Encode1(effect.npc->screen_layer);
    packet.Encode1(effect.npc->face_layer);
  }
  return packet;
}

OutPacket InGameDirectionForcedInput(
    const ::lonems::user::InGameForcedInput input) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kForcedInput);
  packet.Encode4(static_cast<uint32_t>(input));
  return packet;
}

OutPacket InGameDirectionPatternInput(const std::string_view pattern,
                                      const int32_t act,
                                      const int32_t request_count,
                                      const int32_t time_ms) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kPatternInput);
  packet.EncodeStr(pattern);
  packet.Encode4(static_cast<uint32_t>(act));
  packet.Encode4(static_cast<uint32_t>(request_count));
  packet.Encode4(static_cast<uint32_t>(time_ms));
  return packet;
}

OutPacket InGameDirectionCameraMove(
    const int32_t speed,
    const std::optional<std::pair<int32_t, int32_t>> point) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kCameraMove);
  packet.Encode1(point ? 0 : 1);
  packet.Encode4(static_cast<uint32_t>(speed));
  if (point) {
    packet.Encode4(static_cast<uint32_t>(point->first));
    packet.Encode4(static_cast<uint32_t>(point->second));
  }
  return packet;
}

OutPacket InGameDirectionCameraOnCharacter(const int32_t npc_template_id) {
  OutPacket packet =
      DirectionEvent(InGameDirectionEventType::kCameraOnCharacter);
  packet.Encode4(static_cast<uint32_t>(npc_template_id));
  return packet;
}

OutPacket InGameDirectionCameraOnUser() {
  return InGameDirectionCameraOnCharacter(kNoCameraNpcTemplate);
}

OutPacket InGameDirectionCameraZoom(const int32_t time_ms, const int32_t scale,
                                    const int32_t time_pos, const int32_t x,
                                    const int32_t y) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kCameraZoom);
  packet.Encode4(static_cast<uint32_t>(time_ms));
  packet.Encode4(static_cast<uint32_t>(scale));
  packet.Encode4(static_cast<uint32_t>(time_pos));
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  return packet;
}

OutPacket InGameDirectionCameraReleaseFromUserPoint() {
  return DirectionEvent(InGameDirectionEventType::kCameraReleaseFromUserPoint);
}

OutPacket InGameDirectionVansheeMode(const bool on) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kVansheeMode);
  packet.Encode1(on ? 1 : 0);
  return packet;
}

OutPacket InGameDirectionFaceOff(const int32_t item_id) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kFaceOff);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket InGameDirectionMonologue(const std::string_view text,
                                   const bool end) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kMonologue);
  packet.EncodeStr(text);
  packet.Encode1(end ? 1 : 0);
  return packet;
}

OutPacket InGameDirectionMonologueScroll(const std::string_view text,
                                         const bool stay_modal,
                                         const uint16_t align,
                                         const int32_t update_speed,
                                         const int32_t dec_tic) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kMonologueScroll);
  packet.EncodeStr(text);
  packet.Encode1(stay_modal ? 1 : 0);
  packet.Encode2(align);
  packet.Encode4(static_cast<uint32_t>(update_speed));
  packet.Encode4(static_cast<uint32_t>(dec_tic));
  return packet;
}

OutPacket InGameDirectionAvatarLookSet(const std::span<const int32_t> items) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kAvatarLookSet);
  packet.Encode1(static_cast<uint8_t>(items.size()));
  for (const int32_t item : items) {
    packet.Encode4(static_cast<uint32_t>(item));
  }
  return packet;
}

OutPacket InGameDirectionRemoveAdditionalEffect() {
  return DirectionEvent(InGameDirectionEventType::kRemoveAdditionalEffect);
}

OutPacket InGameDirectionForcedMove(const ::lonems::user::InGameForcedMove move,
                                    const int32_t distance) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kForcedMove);
  packet.Encode4(static_cast<uint32_t>(move));
  packet.Encode4(static_cast<uint32_t>(distance));
  return packet;
}

OutPacket InGameDirectionEventForcedFlip(
    const ::lonems::user::InGameForcedFlip flip) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kForcedFlip);
  packet.Encode4(static_cast<uint32_t>(flip));
  return packet;
}

OutPacket InGameDirectionInputUI(const uint8_t index) {
  OutPacket packet = DirectionEvent(InGameDirectionEventType::kInputUI);
  packet.Encode1(index);
  return packet;
}

}  // namespace lonems::net::packets::user
