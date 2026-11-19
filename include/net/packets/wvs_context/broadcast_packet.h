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
  kNotice = 0,
  kAlert = 1,
  kSpeakerChannel = 2,
  kSpeakerWorld = 3,
  kSlide = 4,
  kEvent = 5,
  kNoticeWithoutPrefix = 6,
  kUtilDlgEx = 7,
  kItemSpeaker = 8,
  kSpeakerBridge = 9,
  kArtSpeakerWorld = 10,
  kGachaponMsg = 11,
  kBlowWeather = 12,
  kAnnouncedQuestOpen = 13,
  kAnnouncedQuestClosed = 14,
  kMiracleTime = 15,
  kEventMsgWithChannel = 16,
  kLotteryItemSpeaker = 17,
  kLotteryItemSpeakerWorld = 18,
  kMonsterLifeWorldMsg = 19,
  kNoticeWindow = 20,
  kPickupItemWorld = 21,
  kMakingSkillMeisterItem = 22,
  kSpeakerWorldGuildSkill = 23,
  kGachapon = 24,
  kUnknown25 = 25,
  kTwinDragonEgg = 26,
  kTwinDragonEggDuplicate = 27,
  kClipboardNotice28 = 28,
  kClipboardNotice29 = 29,
  kItemNotice = 31,
  kSkullSpeakerWorld = 33,
  kCakeSpeakerWorld = 34,
  kPieSpeakerWorld = 35,
};

// CWvsContext::OnAvatarMegaphoneRes 0x16E3570 codes, both unlock the client
enum class AvatarMegaphoneResult : uint8_t {
  kWaitTooLong = 117,
  kLevelTooLow = 118,
};

[[nodiscard]] OutPacket BroadcastNotice(std::string_view text);
// LP 110 type 2, drawn as chat log type 13
[[nodiscard]] OutPacket SpeakerChannel(std::string_view speaker,
                                       std::string_view text);
// OnBroadcastMsg 0x16F4DE0 reads text, channel and whisper for 3, 23 and 33-35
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
// LP 110 type 24: "<name> : got a(n) <prize> from the <ticket>! Congrats!"
[[nodiscard]] OutPacket GachaponBroadcast(std::string_view name,
                                          int32_t ticket_id,
                                          const game::item::ItemSlot& prize);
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
