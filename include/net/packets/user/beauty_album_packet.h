#ifndef LONEMS_NET_PACKETS_USER_BEAUTY_ALBUM_PACKET_H_
#define LONEMS_NET_PACKETS_USER_BEAUTY_ALBUM_PACKET_H_

#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/cosmetic/beauty_album.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

// InterClientPacket_HashTypeName 0x5899F0 over type_info::name
[[nodiscard]] constexpr uint32_t HashInterClientTypeName(
    const std::string_view name) {
  constexpr uint32_t kFirstMultiplier = 63'689;
  constexpr uint32_t kMultiplierStep = 378'551;
  uint32_t hash = 0;
  uint32_t multiplier = kFirstMultiplier;
  for (const char letter : name) {
    hash = (multiplier * hash) +
           static_cast<uint32_t>(static_cast<signed char>(letter));
    multiplier *= kMultiplierStep;
  }
  return hash;
}

// CP 636 type ids, BeautyAlbum_Get*RequestTypeId 0xE04890..0xE04A10
enum class BeautyAlbumRequestType : uint32_t {
  kRefresh = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::RefreshRequest"),
  kChange = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::ChangeRequest"),
  kSave = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::SaveRequest"),
  kDelete = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::DeleteRequest"),
};

// LP 742 type ids, BeautyAlbum_Get*ResponseTypeId 0x589DB0..0x589F30
enum class BeautyAlbumResponseType : uint32_t {
  kRefresh = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::RefreshResponse"),
  kChange = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::ChangeResponse"),
  kSave = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::SaveResponse"),
  kExtend = HashInterClientTypeName(
      "struct BeautyAlbum::InterClientGame::ExtendResponse"),
};

// sub_E0AD20 0xE0AD20 and sub_E0AC90 0xE0AC90 show 12460 above 1
enum class BeautyAlbumResult : uint32_t { kSuccess = 1, kFailed = 2 };

// Decoder 0x590F80 and sub_5912C0 0x5912C0: every slot up to the count
[[nodiscard]] OutPacket BeautyAlbumRefreshResponse(
    const game::character::CharacterData& character);
// sub_E05CF0 0xE05CF0 keeps the window waiting on result 0
[[nodiscard]] OutPacket BeautyAlbumChangeResponse(BeautyAlbumResult result);
// Decoder 0x590A00, callback 0x58E260 writes the look into its slot
[[nodiscard]] OutPacket BeautyAlbumSaveResponse(
    const game::character::BeautyAlbumSlot& slot,
    game::character::BeautyAlbumKind kind);
[[nodiscard]] OutPacket BeautyAlbumSaveFailed();
// Decoder 0x58F3E0, callback 0x58FC80 always ends the exclusive request
[[nodiscard]] OutPacket BeautyAlbumExtendResponse(
    game::character::BeautyAlbumKind kind, int32_t slot_count);
[[nodiscard]] OutPacket BeautyAlbumExtendFailed();

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_BEAUTY_ALBUM_PACKET_H_
