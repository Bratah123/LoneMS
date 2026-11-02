#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_BROADCAST_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_BROADCAST_PACKET_H_

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/avatar_look.h"
#include "game/chat/chat.h"
#include "game/item/item_slot.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnBroadcastMsg 0x16F4DE0 types, KMST BM_* up to 23
enum class BroadcastMsgType : uint8_t {
  kSpeakerChannel = 2,
  kSpeakerWorld = 3,
  kItemSpeaker = 8,
  kArtSpeakerWorld = 10,
  kSkullSpeakerWorld = 33,
  kCakeSpeakerWorld = 34,
  kPieSpeakerWorld = 35,
};

// CWvsContext::OnAvatarMegaphoneRes 0x16E3570 codes, both unlock the client
enum class AvatarMegaphoneResult : uint8_t {
  kWaitTooLong = 117,
  kLevelTooLow = 118,
};

// LP 110 type 2, drawn as chat log type 13
[[nodiscard]] OutPacket SpeakerChannel(std::string_view speaker,
                                       std::string_view text);
// LP 110 types 3, 33, 34 and 35: text, u8 channel, u8 whisper icon
[[nodiscard]] OutPacket SpeakerWorld(BroadcastMsgType type,
                                     std::string_view speaker,
                                     std::string_view text, uint8_t channel_id,
                                     bool whisper_icon);
// LP 110 type 8. No item draws the line without the [item] prefix
[[nodiscard]] OutPacket ItemSpeaker(std::string_view speaker,
                                    std::string_view text, uint8_t channel_id,
                                    bool whisper_icon,
                                    const game::item::ItemSlot* item);
// LP 110 type 10, 1 to 3 lines
[[nodiscard]] OutPacket ArtSpeakerWorld(std::string_view speaker,
                                        std::span<const std::string_view> lines,
                                        uint8_t channel_id, bool whisper_icon);
[[nodiscard]] OutPacket AvatarMegaphoneRes(AvatarMegaphoneResult result);
// CWvsContext::OnSetAvatarMegaphone 0x16E3690
[[nodiscard]] OutPacket SetAvatarMegaphone(
    int32_t item_id, std::string_view speaker,
    const std::array<std::string_view, game::chat::kAvatarMegaphoneLines>&
        lines,
    uint8_t channel_id, bool whisper_icon,
    const game::character::AvatarLook& avatar_look);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_BROADCAST_PACKET_H_
