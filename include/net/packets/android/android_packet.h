#ifndef LONEMS_NET_PACKETS_ANDROID_ANDROID_PACKET_H_
#define LONEMS_NET_PACKETS_ANDROID_ANDROID_PACKET_H_

#include <cstdint>
#include <optional>
#include <span>

#include "game/android/android.h"
#include "game/android/android_info.h"
#include "game/companion/companion.h"
#include "game/constants/companion/android_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::android {

// CAndroid::OnCreated 0x4D3B70 (LP 502). Replaces any android the user had
[[nodiscard]] OutPacket AndroidEnterField(
    uint32_t character_id, uint8_t template_id,
    const game::companion::Companion& place,
    const game::android::AndroidInfo& look,
    const game::android::CostumeIds& costume);
// CAndroid::OnMove 0x4CA9B0 (LP 503): the path as the client sent it
[[nodiscard]] OutPacket AndroidMove(uint32_t character_id,
                                    std::span<const uint8_t> raw_path);
// CAndroid::OnActionSet 0x4D4F90 (LP 504)
[[nodiscard]] OutPacket AndroidActionSet(
    uint32_t character_id, game::constants::AndroidActionSet action,
    uint8_t random);
// CAndroid::OnModified 0x4D3780 (LP 505), every id. Only the owner's has unlock
[[nodiscard]] OutPacket AndroidModifiedItems(
    uint32_t character_id, const game::android::CostumeIds& costume,
    std::optional<bool> unlock);
// LP 505 mask 0, the look
[[nodiscard]] OutPacket AndroidModifiedLook(
    uint32_t character_id, const game::android::AndroidInfo& look,
    std::optional<bool> unlock);
// CUser::OnAndroidPacket 0x1419B10 case 506
[[nodiscard]] OutPacket AndroidLeaveField(uint32_t character_id);
// CUser::OnAndroidEmotion 0x14199A0 (LP 540)
[[nodiscard]] OutPacket AndroidEmotion(uint32_t character_id, int32_t emotion,
                                       int32_t duration);

}  // namespace lonems::net::packets::android

#endif  // LONEMS_NET_PACKETS_ANDROID_ANDROID_PACKET_H_
