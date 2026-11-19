#include "net/packets/wvs_context/broadcast_packet.h"

#include <format>
#include <utility>

#include "game/gachapon/gachapon.h"
#include "net/opcodes.h"

namespace lonems::net::packets::wvs_context {

namespace {

// OnBroadcastMsg splits each line at " : " and rebuilds it with 12639
constexpr std::string_view kSpeakerFormat = "{} : {}";
// OnBroadcastMsg type 8 reads a u8 before GW_ItemSlotBase::Decode
constexpr uint8_t kItemSpeakerNoItem = 0;
constexpr uint8_t kItemSpeakerHasItem = 1;
// OnBroadcastMsg 0x16F4DE0 type 24: -1 names the source item, StringPool 5891
constexpr uint32_t kGachaponSourceItem = 0xFFFFFFFF;
// OnBroadcastMsg 0x16F4DE0 type 24: the source name of StringPool 5890, unused
constexpr std::string_view kNoGachaponSourceName;

void EncodeSpeakerLine(OutPacket& packet, const std::string_view speaker,
                       const std::string_view text) {
  packet.EncodeStr(std::format(kSpeakerFormat, speaker, text));
}

OutPacket BroadcastMsg(const BroadcastMsgType type) {
  OutPacket packet(opcode::Server::kBroadcastMsg);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket BroadcastNotice(const std::string_view text) {
  OutPacket packet = BroadcastMsg(BroadcastMsgType::kNotice);
  packet.EncodeStr(text);
  return packet;
}

OutPacket SpeakerChannel(const std::string_view speaker,
                         const std::string_view text) {
  OutPacket packet = BroadcastMsg(BroadcastMsgType::kSpeakerChannel);
  EncodeSpeakerLine(packet, speaker, text);
  return packet;
}

OutPacket SpeakerWorld(const BroadcastMsgType type,
                       const std::string_view speaker,
                       const std::string_view text, const uint8_t channel_id,
                       const bool whisper_icon) {
  OutPacket packet = BroadcastMsg(type);
  EncodeSpeakerLine(packet, speaker, text);
  packet.Encode1(channel_id);
  packet.Encode1(whisper_icon ? 1 : 0);
  return packet;
}

OutPacket ItemSpeaker(const std::string_view speaker,
                      const std::string_view text, const uint8_t channel_id,
                      const bool whisper_icon,
                      const game::item::ItemSlot* item) {
  OutPacket packet = BroadcastMsg(BroadcastMsgType::kItemSpeaker);
  EncodeSpeakerLine(packet, speaker, text);
  packet.Encode1(channel_id);
  packet.Encode1(whisper_icon ? 1 : 0);
  if (item == nullptr) {
    packet.Encode1(kItemSpeakerNoItem);
    return packet;
  }
  packet.Encode1(kItemSpeakerHasItem);
  game::item::Encode(packet, *item);
  return packet;
}

OutPacket ArtSpeakerWorld(const std::string_view speaker,
                          const std::span<const std::string_view> lines,
                          const uint8_t channel_id, const bool whisper_icon) {
  OutPacket packet = BroadcastMsg(BroadcastMsgType::kArtSpeakerWorld);
  EncodeSpeakerLine(packet, speaker, lines.empty() ? "" : lines.front());
  packet.Encode1(static_cast<uint8_t>(lines.size()));
  for (const std::string_view line : lines.subspan(lines.empty() ? 0 : 1)) {
    EncodeSpeakerLine(packet, speaker, line);
  }
  packet.Encode1(channel_id);
  packet.Encode1(whisper_icon ? 1 : 0);
  return packet;
}

OutPacket GachaponBroadcast(const std::string_view name,
                            const int32_t ticket_id,
                            const game::item::ItemSlot& prize) {
  OutPacket packet = BroadcastMsg(BroadcastMsgType::kGachapon);
  EncodeSpeakerLine(packet, name, game::gachapon::kGachaponWinPhrase);
  packet.Encode4(kGachaponSourceItem);
  packet.Encode4(static_cast<uint32_t>(ticket_id));
  packet.EncodeStr(kNoGachaponSourceName);
  game::item::Encode(packet, prize);
  return packet;
}

OutPacket AvatarMegaphoneRes(const AvatarMegaphoneResult result) {
  OutPacket packet(opcode::Server::kAvatarMegaphoneRes);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket SetAvatarMegaphone(
    const int32_t item_id, const std::string_view speaker,
    const std::array<std::string_view, game::chat::kAvatarMegaphoneLines>&
        lines,
    const uint8_t channel_id, const bool whisper_icon,
    const game::character::AvatarLook& avatar_look) {
  OutPacket packet(opcode::Server::kSetAvatarMegaphone);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.EncodeStr(speaker);
  for (const std::string_view line : lines) {
    packet.EncodeStr(line);
  }
  packet.Encode4(channel_id);
  packet.Encode1(whisper_icon ? 1 : 0);
  avatar_look.Encode(packet);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
