#ifndef LONEMS_NET_PACKETS_USER_IN_GAME_DIRECTION_PACKET_H_
#define LONEMS_NET_PACKETS_USER_IN_GAME_DIRECTION_PACKET_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "net/packet.h"
#include "user/direction_mode.h"

namespace lonems::net::packets::user {

// CUserLocal::OnSetDirectionMode 0x148B810 -> CWvsContext m_bDirectionMode
[[nodiscard]] OutPacket SetDirectionMode(bool set, int32_t delay_ms);

// CUserLocal::OnSetInGameDirectionMode 0x1504C60 -> CWvsContext+0x6024
[[nodiscard]] OutPacket SetInGameDirectionMode(
    bool set, const ::lonems::user::InGameDirectionFrame& frame = {});

// CUserLocal::OnSetStandAloneMode 0x148B870 -> CWvsContext+0x6028
[[nodiscard]] OutPacket SetStandAloneMode(bool on);

// CInGameDirectionNodeInfo::OnCurNodeEventEnd 0x8F8C90: the next node fires
[[nodiscard]] OutPacket InCurNodeEventEnd();

// CInGameDirectionEvent::OnInGameDirectionEvent 0x8F7FF0 switch value
enum class InGameDirectionEventType : uint8_t {
  kOneTimeAction = 0,
  kDelay = 1,
  kEffect = 2,
  kForcedInput = 3,
  kPatternInput = 4,
  kCameraMove = 5,
  kCameraOnCharacter = 6,
  kCameraZoom = 7,
  kCameraReleaseFromUserPoint = 8,
  kVansheeMode = 9,
  kFaceOff = 10,
  kMonologue = 11,
  kMonologueScroll = 12,
  kAvatarLookSet = 13,
  kRemoveAdditionalEffect = 14,
  kForcedMove = 15,
  kForcedFlip = 16,
  kInputUI = 17,
};

// Case 2 NPC block, placed on that NPC when the client finds its object id
struct DirectionEffectNpc {
  uint32_t object_id = 0;
  // 0x8F8306 u8: with no NPC found and face_layer 0, a screen layer
  uint8_t screen_layer = 0;
  // 0x8F8309 u8: with no NPC found, the user's under-face layer
  uint8_t face_layer = 0;
};

struct DirectionEffect {
  std::string_view path;
  // 0 plays once, above 0 repeats that many ms
  int32_t duration_ms = 0;
  int32_t x = 0;
  int32_t y = 0;
  std::optional<int32_t> z;
  std::optional<DirectionEffectNpc> npc;
};

// Case 0: CAvatar::SetOneTimeAction, then repeated for repeat_ms above 0
[[nodiscard]] OutPacket InGameDirectionOneTimeAction(int32_t action,
                                                     int32_t repeat_ms);
// Case 1: exclusive, answered on CP 136 with kind 1 when it ends
[[nodiscard]] OutPacket InGameDirectionDelay(int32_t delay_ms);
// Case 2
[[nodiscard]] OutPacket InGameDirectionEffect(const DirectionEffect& effect);
// Case 3 -> CUserLocal::SetInGameForcedInput 0x14CD8B0
[[nodiscard]] OutPacket InGameDirectionForcedInput(
    ::lonems::user::InGameForcedInput input);
// Case 4: exclusive, answered on CP 136 with kind 2 when time_ms ends
[[nodiscard]] OutPacket InGameDirectionPatternInput(std::string_view pattern,
                                                    int32_t act,
                                                    int32_t request_count,
                                                    int32_t time_ms);
// Case 5: no point moves the camera back to the user
[[nodiscard]] OutPacket InGameDirectionCameraMove(
    int32_t speed, std::optional<std::pair<int32_t, int32_t>> point);
// Case 6 -> CLife::SetCenterOrigin 0x9BA990 on that NPC, or on the user
[[nodiscard]] OutPacket InGameDirectionCameraOnCharacter(
    int32_t npc_template_id);
// Case 6 with no such NPC, so the camera follows the user again
[[nodiscard]] OutPacket InGameDirectionCameraOnUser();
// Case 7 -> CCameraWork::PushScaleInfo, answered at once on CP 136 kind 3
[[nodiscard]] OutPacket InGameDirectionCameraZoom(int32_t time_ms,
                                                  int32_t scale,
                                                  int32_t time_pos, int32_t x,
                                                  int32_t y);
// Case 8 -> CCameraWork::ReleaseCameraFromUserPoint 0x5AF6A0 pins the camera
[[nodiscard]] OutPacket InGameDirectionCameraReleaseFromUserPoint();
// Case 9 -> CUser::SetVanshee
[[nodiscard]] OutPacket InGameDirectionVansheeMode(bool on);
// Case 10 -> CAvatar::SetFaceOff, 0 clears it
[[nodiscard]] OutPacket InGameDirectionFaceOff(int32_t item_id);
// Case 11 -> CUIIndirectionMonologue, answered on CP 136 37 once clicked
[[nodiscard]] OutPacket InGameDirectionMonologue(std::string_view text,
                                                 bool end);
// Case 12, answered on CP 136 37 once clicked, or at once when not modal
[[nodiscard]] OutPacket InGameDirectionMonologueScroll(std::string_view text,
                                                       bool stay_modal,
                                                       uint16_t align,
                                                       int32_t update_speed,
                                                       int32_t dec_tic);
// Case 13: the forced look items. Empty clears it
[[nodiscard]] OutPacket InGameDirectionAvatarLookSet(
    std::span<const int32_t> items);
// Case 14 -> CUser::SetAdditionalEffectVisibleForInGameDirection(1)
[[nodiscard]] OutPacket InGameDirectionRemoveAdditionalEffect();
// Case 15 -> CInGameDirectionEvent::UpdateForcedMove 0x8F74A0
[[nodiscard]] OutPacket InGameDirectionForcedMove(
    ::lonems::user::InGameForcedMove move, int32_t distance);
// Case 16 -> CInGameDirectionEvent+0x10. Ignored while the mode is off
[[nodiscard]] OutPacket InGameDirectionEventForcedFlip(
    ::lonems::user::InGameForcedFlip flip);
// Case 17 -> CDirectionInputMan::GetDirectionInfo
[[nodiscard]] OutPacket InGameDirectionInputUI(uint8_t index);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_IN_GAME_DIRECTION_PACKET_H_
