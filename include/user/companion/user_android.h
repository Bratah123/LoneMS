#ifndef LONEMS_USER_COMPANION_USER_ANDROID_H_
#define LONEMS_USER_COMPANION_USER_ANDROID_H_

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

#include "game/android/android.h"
#include "game/constants/companion/android_constants.h"
#include "game/shop/shop.h"
#include "net/packet.h"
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

class UserAndroid {
 public:
  explicit UserAndroid(User& user);
  UserAndroid(const UserAndroid&) = delete;
  UserAndroid& operator=(const UserAndroid&) = delete;
  UserAndroid(UserAndroid&&) = delete;
  UserAndroid& operator=(UserAndroid&&) = delete;
  ~UserAndroid() = default;

  // CUser+0x8DB4: the android the client draws, which only LP 502 creates
  [[nodiscard]] const std::optional<game::android::Android>& placed() const {
    return android_;
  }
  // Field::AddUser before SetField. Rolls a look for an android without one
  void PlaceAndroid();
  // Field::AddUser after the views: LP 502 to all, at login a hello too
  void OnAndroidEnteredField(bool session_start);
  // The shown android's LP 502 for a viewer
  [[nodiscard]] std::optional<net::OutPacket> AndroidEnterFieldPacket() const;
  // CP 516 accepted
  void MoveAndroid(int16_t x, int16_t y, uint16_t foothold,
                   uint8_t move_action);
  // CWvsContext::SendAndroidEmotionChange 0x16DAD00 (CP 116)
  void OnAndroidEmotion(int32_t emotion,
                        std::chrono::steady_clock::time_point now);
  // CAndroid::DoActionSet 0x4D4E20 (CP 517), the alert on a hit
  void OnAndroidActionSet(uint8_t action, uint8_t random,
                          std::chrono::steady_clock::time_point now);
  // LP 504 to every viewer, the owner too
  void PlayAndroidAction(game::constants::AndroidActionSet action);
  // CAndroid::OnOpenShop 0x4CDAC0 (CP 448)
  void OnSelectAndroid(
      uint32_t owner_id, uint32_t template_id,
      const std::shared_ptr<const game::shop::ShopInfo>& shops);
  // CP 172 type 90 after its LP 240, so each ends in LP 42 byte 0
  void OnAndroidRename(int16_t position, int32_t item_id, int64_t serial,
                       std::string_view name);
  // CWvsContext::SendConsumeHairItemUseRequest 0x1692D40 (CP 292), exclusive
  void OnConsumeHairItemUse(int16_t position, int32_t item_id, bool dress_up,
                            bool android, bool zero_beta);
  // A skin index or a face or hair id on the shown android, LP 505 to all
  [[nodiscard]] bool SetAndroidLook(int32_t id);
  // After an equip change: LP 502 shows, 506 hides, 505 dresses the android
  void SyncAndroid(bool android_slots, bool costume_slots);
  // The plain resets of User::OnEnterField, for the new CUserLocal
  void OnEnterField();

 private:
  User& user_;
  // Rolls a look for an android item made without one. False without a field
  [[nodiscard]] bool EnsureAndroidLook(
      const game::android::ShownAndroid& shown);
  // The look of the -53 android item, edited in place and marked dirty
  template <typename Edit>
  [[nodiscard]] bool EditAndroidLook(const Edit& edit);
  // LP 505 mask 0 to the others, and to the owner with its unlock byte
  void BroadcastAndroidLook(bool unlock);
  std::optional<game::android::Android> android_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMPANION_USER_ANDROID_H_
