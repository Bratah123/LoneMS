#ifndef LONEMS_USER_LOOK_USER_LOOK_H_
#define LONEMS_USER_LOOK_USER_LOOK_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_records.h"
#include "user/active_look.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

// CWvsContext::SendSitOnPortableChairRequest 0x16A4FE0, CP 103
struct PortableChairSitRequest {
  int32_t item_id = 0;
  // CharacterData::GetItem, or GetItemInBag 0x6C2620 when in_bag
  int32_t position = 0;
  bool in_bag = false;
  // Set for is_text_chair_item 0x140DBF0 chairs, which carry a message
  bool has_message = false;
  std::string message;
  // The randEffect child the client rolled, or the child count for none
  int32_t rand_effect = 0;
};

class UserLook {
 public:
  explicit UserLook(User& user);
  UserLook(const UserLook&) = delete;
  UserLook& operator=(const UserLook&) = delete;
  UserLook(UserLook&&) = delete;
  UserLook& operator=(UserLook&&) = delete;
  ~UserLook() = default;

  // CUser::SetActiveEffectItem 0x1449190 for CP 117, 0 clears it
  [[nodiscard]] ActiveLookChange SetActiveEffectItem(
      int32_t item_id, std::chrono::steady_clock::time_point now);
  // CWvsContext+0x688C, shared by CP 117 and CP 925. False while it waits
  [[nodiscard]] bool StampActiveEffectItemChange(
      std::chrono::steady_clock::time_point now);

  // Only the job's own wing, never morphed, relayed once per change
  [[nodiscard]] ActiveLookChange AnnounceDefaultWing(
      int32_t item_id, std::chrono::steady_clock::time_point now);
  // CP 415 from SetDressChangedState 0x1675CA0, LP 549 to the others
  void OnSetDressChangedRequest(bool dressed,
                                std::chrono::steady_clock::time_point now);
  // CP 172 of a Dress-Up outfit, exclusive: LP 258 or the unlock alone
  void OnDressUpClotheItemUse(int16_t position, int32_t item_id);
  // LP 258 dresses the client, so the others see the dressed look too
  void SetDressUpInfo(const game::character::DressUpInfo& info);
  // The look UserEnterField and LP 549 show: dressed for a dressed AB
  [[nodiscard]] bool dress_changed() const {
    return user_.remote_state().dress_changed;
  }

  // CUser::SetActiveNickItem 0x1448B40 for CP 119, kept in QR 7290
  [[nodiscard]] ActiveLookChange SetActiveNickItem(
      int32_t item_id, int32_t position,
      std::chrono::steady_clock::time_point now);
  // CUser::SetActiveDamageSkin 0x140ED60 for CP 120 (CUser+44496)
  [[nodiscard]] ActiveLookChange SetActiveDamageSkin(
      int32_t skin, std::chrono::steady_clock::time_point now);
  [[nodiscard]] int32_t active_damage_skin() const;
  // Writes QR 7291 (LP 58) before LP 479, so the client's CP 120 is a no-op
  [[nodiscard]] DamageSkinChange SetDamageSkin(int32_t skin);
  // CUser::SetCustomizeEffect 0x141F560 for CP 569, kept in QR 7292
  [[nodiscard]] ActiveLookChange SetCustomizeEffect(
      int32_t item_id, int32_t position,
      std::chrono::steady_clock::time_point now);
  // CWvsContext::SendEmotionChange 0x16FFA80 gate. True takes the slot
  [[nodiscard]] bool TryEmotionChange(
      std::chrono::steady_clock::time_point now);
  [[nodiscard]] bool SetSkin(uint8_t skin) const;
  [[nodiscard]] bool SetFace(int32_t face) const;
  [[nodiscard]] bool SetHair(int32_t hair) const;
  // The client sits first, so a refusal stands it up with LP 481
  void OnPortableChairSitRequest(const PortableChairSitRequest& request,
                                 std::chrono::steady_clock::time_point now);
  // An empty notice with no answer. Validated and logged only
  void OnStatChangeByPortableChairRequest(
      std::chrono::steady_clock::time_point now);
  // kNoFieldSeat leaves a chair or seat, else sits on a Map.wz seat
  void OnSitRequest(int16_t field_seat_id);
  // BeautyAlbum_SendRefreshRequest 0xE06310 (CP 636), the window's album
  void OnBeautyAlbumRefreshRequest();
  // BeautyAlbum_SendChangeRequest 0xE081D0 (CP 636), wears a saved look
  void OnBeautyAlbumChangeRequest(int32_t slot, bool normal_look);
  // BeautyAlbum_SendSaveRequest 0xE08600 (CP 636), keeps the worn look
  void OnBeautyAlbumSaveRequest(int32_t slot, int32_t kind, bool normal_look);
  // BeautyAlbum_SendDeleteRequest 0xE07D00 (CP 636), answered by a Save
  void OnBeautyAlbumDeleteRequest(int32_t slot);
  // CP 172 from BeautyAlbum_UseSlotCoupon, exclusive until ExtendResponse
  void OnBeautyAlbumSlotCouponUse(int16_t position, int32_t item_id);
  void BroadcastAvatarModified(bool coalesced = true) const;

 private:
  User& user_;
  // Leaves a chair or seat. LP 481 also unlocks the user's client
  void StandUp();
  std::optional<int32_t> active_damage_skin_;
  std::chrono::steady_clock::time_point last_nick_item_change_;
  std::chrono::steady_clock::time_point last_effect_item_change_;
  std::chrono::steady_clock::time_point last_default_wing_change_;
  // The wing the last LP 544 showed, the job's own after a job change
  int32_t announced_default_wing_ = 0;
  std::chrono::steady_clock::time_point last_dress_change_;
  std::chrono::steady_clock::time_point previous_dress_change_;
  std::chrono::steady_clock::time_point last_customize_effect_change_;
  std::chrono::steady_clock::time_point last_emotion_change_;
  std::chrono::steady_clock::time_point last_damage_skin_change_;
  std::chrono::steady_clock::time_point last_portable_chair_request_;
  // The sit, by its request time, that already sent CP 162
  std::chrono::steady_clock::time_point portable_chair_stat_change_sit_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_LOOK_USER_LOOK_H_
