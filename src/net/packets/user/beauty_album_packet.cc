#include "net/packets/user/beauty_album_packet.h"

#include <cstdint>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/cosmetic/beauty_album.h"
#include "game/constants/character/beauty_album_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

namespace {

using game::character::BeautyAlbumKind;
using game::character::BeautyAlbumSlot;
using game::character::CharacterData;

// BeautyAlbum_RefreshResponseHandler_OnPacket 0x590F80: result, album
constexpr uint8_t kBeautyAlbumRefreshHasResult = 0x01;
constexpr uint8_t kBeautyAlbumRefreshHasAlbum = 0x02;
// BeautyAlbum_DecodeAlbum 0x5912C0: limit, counts, hairs, faces
constexpr uint8_t kBeautyAlbumHasMaxSlotCount = 0x01;
constexpr uint8_t kBeautyAlbumHasHairSlotCount = 0x02;
constexpr uint8_t kBeautyAlbumHasFaceSlotCount = 0x04;
constexpr uint8_t kBeautyAlbumHasHairs = 0x08;
constexpr uint8_t kBeautyAlbumHasFaces = 0x10;
// BeautyAlbum_ChangeResponseHandler_OnPacket 0x58EC40 mask: bit 0 the result
constexpr uint8_t kBeautyAlbumChangeHasResult = 0x01;
// BeautyAlbum_DecodeSaveResponse 0x590A00: result, slot, face, hair
constexpr uint8_t kBeautyAlbumSaveHasResult = 0x01;
constexpr uint8_t kBeautyAlbumSaveHasSlot = 0x02;
constexpr uint8_t kBeautyAlbumSaveHasFace = 0x04;
constexpr uint8_t kBeautyAlbumSaveHasHair = 0x08;
// BeautyAlbum_DecodeExtendResponse 0x58F3E0: result, kind, slot count
constexpr uint8_t kBeautyAlbumExtendHasResult = 0x01;
constexpr uint8_t kBeautyAlbumExtendHasKind = 0x02;
constexpr uint8_t kBeautyAlbumExtendHasSlotCount = 0x04;

OutPacket StartBeautyAlbumResponse(const BeautyAlbumResponseType type) {
  OutPacket packet(opcode::Server::kBeautyAlbumResult);
  packet.Encode4(std::to_underlying(type));
  return packet;
}

void EncodeBeautyAlbumResult(OutPacket& packet,
                             const BeautyAlbumResult result) {
  packet.Encode4(std::to_underlying(result));
}

// BeautyAlbum_DecodeHairSlots 0x5911D0: u32 hair, then mix base, add, prob
void EncodeBeautyAlbumHair(OutPacket& packet, const BeautyAlbumSlot& slot) {
  packet.Encode4(static_cast<uint32_t>(slot.look));
  packet.Encode1(slot.mix_base_hair_color);
  packet.Encode1(slot.mix_add_hair_color);
  packet.Encode1(slot.mix_hair_base_prob);
}

void EncodeBeautyAlbumSlots(OutPacket& packet, const CharacterData& character,
                            const BeautyAlbumKind kind) {
  const int32_t count =
      game::character::BeautyAlbumSlotCount(character.ex(), kind);
  packet.Encode4(static_cast<uint32_t>(count));
  for (int32_t index = 0; index < count; ++index) {
    const int32_t slot_id = game::character::BeautyAlbumSlotId(kind, index);
    const BeautyAlbumSlot* found =
        game::character::FindBeautyAlbumSlot(character.records(), slot_id);
    const BeautyAlbumSlot slot =
        found != nullptr ? *found : BeautyAlbumSlot{.slot = slot_id};
    if (kind == BeautyAlbumKind::kHair) {
      EncodeBeautyAlbumHair(packet, slot);
    } else {
      packet.Encode4(static_cast<uint32_t>(slot.look));
    }
  }
}

}  // namespace

OutPacket BeautyAlbumRefreshResponse(const CharacterData& character) {
  OutPacket packet =
      StartBeautyAlbumResponse(BeautyAlbumResponseType::kRefresh);
  packet.Encode1(kBeautyAlbumRefreshHasResult | kBeautyAlbumRefreshHasAlbum);
  EncodeBeautyAlbumResult(packet, BeautyAlbumResult::kSuccess);
  packet.Encode1(kBeautyAlbumHasMaxSlotCount | kBeautyAlbumHasHairSlotCount |
                 kBeautyAlbumHasFaceSlotCount | kBeautyAlbumHasHairs |
                 kBeautyAlbumHasFaces);
  packet.Encode4(
      static_cast<uint32_t>(game::constants::kBeautyAlbumMaxSlotCount));
  packet.Encode4(static_cast<uint32_t>(game::character::BeautyAlbumSlotCount(
      character.ex(), BeautyAlbumKind::kHair)));
  packet.Encode4(static_cast<uint32_t>(game::character::BeautyAlbumSlotCount(
      character.ex(), BeautyAlbumKind::kFace)));
  EncodeBeautyAlbumSlots(packet, character, BeautyAlbumKind::kHair);
  EncodeBeautyAlbumSlots(packet, character, BeautyAlbumKind::kFace);
  return packet;
}

OutPacket BeautyAlbumChangeResponse(const BeautyAlbumResult result) {
  OutPacket packet = StartBeautyAlbumResponse(BeautyAlbumResponseType::kChange);
  packet.Encode1(kBeautyAlbumChangeHasResult);
  EncodeBeautyAlbumResult(packet, result);
  return packet;
}

OutPacket BeautyAlbumSaveResponse(const BeautyAlbumSlot& slot,
                                  const BeautyAlbumKind kind) {
  OutPacket packet = StartBeautyAlbumResponse(BeautyAlbumResponseType::kSave);
  const uint8_t look_bit = kind == BeautyAlbumKind::kHair
                               ? kBeautyAlbumSaveHasHair
                               : kBeautyAlbumSaveHasFace;
  packet.Encode1(kBeautyAlbumSaveHasResult | kBeautyAlbumSaveHasSlot |
                 look_bit);
  EncodeBeautyAlbumResult(packet, BeautyAlbumResult::kSuccess);
  packet.Encode4(static_cast<uint32_t>(slot.slot));
  if (kind == BeautyAlbumKind::kHair) {
    EncodeBeautyAlbumHair(packet, slot);
  } else {
    packet.Encode4(static_cast<uint32_t>(slot.look));
  }
  return packet;
}

OutPacket BeautyAlbumSaveFailed() {
  OutPacket packet = StartBeautyAlbumResponse(BeautyAlbumResponseType::kSave);
  packet.Encode1(kBeautyAlbumSaveHasResult);
  EncodeBeautyAlbumResult(packet, BeautyAlbumResult::kFailed);
  return packet;
}

OutPacket BeautyAlbumExtendResponse(const BeautyAlbumKind kind,
                                    const int32_t slot_count) {
  OutPacket packet = StartBeautyAlbumResponse(BeautyAlbumResponseType::kExtend);
  packet.Encode1(kBeautyAlbumExtendHasResult | kBeautyAlbumExtendHasKind |
                 kBeautyAlbumExtendHasSlotCount);
  EncodeBeautyAlbumResult(packet, BeautyAlbumResult::kSuccess);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(kind)));
  packet.Encode4(static_cast<uint32_t>(slot_count));
  return packet;
}

OutPacket BeautyAlbumExtendFailed() {
  OutPacket packet = StartBeautyAlbumResponse(BeautyAlbumResponseType::kExtend);
  packet.Encode1(kBeautyAlbumExtendHasResult);
  EncodeBeautyAlbumResult(packet, BeautyAlbumResult::kFailed);
  return packet;
}

}  // namespace lonems::net::packets::user
