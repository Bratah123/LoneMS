#ifndef LONEMS_GAME_ANDROID_ANDROID_INFO_H_
#define LONEMS_GAME_ANDROID_ANDROID_INFO_H_

#include <cstdint>
#include <string>

#include "net/packet.h"

namespace lonems::game::android {

// KMST AndroidInfo, saved on the android item. An empty name: never rolled
struct AndroidInfo {
  // The AvatarLook +13 skin index
  int16_t skin = 0;
  // Hair id - 30000, face id - 20000 (AndroidInfo::SetAndroidInfo 0x6BEB30)
  int16_t hair = 0;
  int16_t face = 0;
  std::string name;

  [[nodiscard]] bool HasLook() const { return !name.empty(); }
  [[nodiscard]] int32_t HairId() const;
  [[nodiscard]] int32_t FaceId() const;

  // AndroidInfo::Decode 0x6C9360, run by CAndroid::OnCreated 0x4D3B70
  void Encode(net::OutPacket& packet) const;
};

}  // namespace lonems::game::android

#endif  // LONEMS_GAME_ANDROID_ANDROID_INFO_H_
