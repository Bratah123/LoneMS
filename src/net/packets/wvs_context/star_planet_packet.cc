#include "net/packets/wvs_context/star_planet_packet.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/avatar_look.h"
#include "game/character/character_data.h"
#include "game/character/packed_character_look.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/item/body_part.h"
#include "game/star_planet/star_planet.h"
#include "net/opcodes.h"
#include "util/time.h"

namespace lonems::net::packets::wvs_context {

OutPacket StarPlanetUserCount(
    const std::span<const StarPlanetChannelUserCount> channels) {
  OutPacket packet(opcode::Server::kStarPlanetUserCount);
  packet.Encode4(static_cast<uint32_t>(channels.size()));
  for (const StarPlanetChannelUserCount& channel : channels) {
    packet.Encode4(static_cast<uint32_t>(channel.channel_id));
    packet.Encode4(static_cast<uint32_t>(channel.user_count));
  }
  return packet;
}

}  // namespace lonems::net::packets::wvs_context

namespace lonems::net::packets::star_planet {

namespace {

namespace sp = game::star_planet;
namespace spc = game::constants;

// CUIUserInfo_StarPlanet::OnPacket 0x13D6330 reads the Star Planet form for 1
constexpr uint8_t kStarPlanetUserInfo = 1;
// DecodeStarPlanetUserNearList 0x169FB40 drops a row's first two i32
constexpr uint32_t kUnknownStarPlanetRankerRow0 = 0;
constexpr uint32_t kUnknownStarPlanetRankerRow4 = 0;
// DecodeStarPlanetSearchRankUser 0x169FE80 reads one row per rank index
constexpr size_t kStarPlanetSearchRows = spc::kStarPlanetRankIndexCount;
// PackedCharacterLook::UnpackPetTo 0x57A690 -> AvatarLook+561 pet id
constexpr int32_t kPackedPetIdBase = 5'000'000;
// PackedCharacterLook::UnpackPetTo 0x57A690 -> AvatarLook+89 pet wear
constexpr int32_t kPackedPetWearIdBase = 1'802'000;
// PackedCharacterLook::UnpackPetTo 0x57A690: an offset of 0xFFFF is none
constexpr uint32_t kPackedNoPet = 0xFFFF;
constexpr size_t kPackedPetLength = 4;

[[nodiscard]] uint32_t PackedPetPart(const int32_t item_id,
                                     const int32_t base) {
  const int64_t offset = int64_t{item_id} - base;
  return item_id != 0 && offset >= 0 && std::cmp_less(offset, kPackedNoPet)
             ? static_cast<uint32_t>(offset)
             : kPackedNoPet;
}

[[nodiscard]] std::array<uint8_t, kPackedPetLength> PackedCharacterLookPet(
    const game::character::AvatarLook& look) {
  const uint32_t pet =
      PackedPetPart(look.pet_ids[0], kPackedPetIdBase) |
      (PackedPetPart(
           look.hair_equip[std::to_underlying(game::item::BodyPart::kPetWear)],
           kPackedPetWearIdBase)
       << 16U);
  std::array<uint8_t, kPackedPetLength> bytes{};
  for (size_t i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<uint8_t>(pet >> (8 * i));
  }
  return bytes;
}

void EncodeFixedRankerRow(OutPacket& packet,
                          const sp::StarPlanetBoardRow& row) {
  packet.Encode4(kUnknownStarPlanetRankerRow0);
  packet.Encode4(kUnknownStarPlanetRankerRow4);
  packet.Encode4(static_cast<uint32_t>(row.star_point));
  packet.Encode4(static_cast<uint32_t>(row.point));
  packet.EncodeFixedStr(row.name_view(), sp::kStarPlanetNameLength);
  packet.Encode4(static_cast<uint32_t>(row.rank));
}

[[nodiscard]] OutPacket StarPlanetResult(const StarPlanetResultType type) {
  OutPacket packet(opcode::Server::kStarPlanetResult);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket StarPlanetRoundInfo(const sp::StarPlanetBoard& board) {
  OutPacket packet(opcode::Server::kStarPlanetRoundInfo);
  packet.Encode4(static_cast<uint32_t>(board.round_id));
  packet.Encode1(std::to_underlying(sp::StarPlanetRoundState::kPlayGame));
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(board.round_end)));
  return packet;
}

OutPacket StarPlanetRankerList(
    const uint8_t index, const int32_t version, const bool has_list,
    const std::span<const sp::StarPlanetBoardRow> rows) {
  OutPacket packet = StarPlanetResult(StarPlanetResultType::kRankerList);
  packet.Encode4(index);
  packet.Encode4(static_cast<uint32_t>(version));
  packet.Encode1(has_list ? 1 : 0);
  if (!has_list) {
    return packet;
  }
  packet.Encode4(static_cast<uint32_t>(rows.size()));
  for (const sp::StarPlanetBoardRow& row : rows) {
    packet.Encode4(static_cast<uint32_t>(row.rank));
    packet.Encode4(static_cast<uint32_t>(row.star_point));
    packet.Encode4(static_cast<uint32_t>(row.point));
    packet.EncodeStr(row.name_view());
  }
  return packet;
}

OutPacket StarPlanetUserNearRankerList(
    const uint8_t index, const std::span<const sp::StarPlanetBoardRow> rows) {
  OutPacket packet =
      StarPlanetResult(StarPlanetResultType::kUserNearRankerList);
  packet.Encode1(index);
  packet.Encode4(static_cast<uint32_t>(rows.size()));
  for (const sp::StarPlanetBoardRow& row : rows) {
    EncodeFixedRankerRow(packet, row);
  }
  return packet;
}

OutPacket StarPlanetSearchUser(const std::string_view name,
                               const StarPlanetSearchResult result,
                               const sp::StarPlanetBoard* board,
                               const sp::StarPlanetBoardRow* identity) {
  OutPacket packet = StarPlanetResult(StarPlanetResultType::kSearchUser);
  packet.EncodeStr(name);
  if (result != StarPlanetSearchResult::kSuccess || board == nullptr ||
      identity == nullptr) {
    packet.Encode1(std::to_underlying(result == StarPlanetSearchResult::kSuccess
                                          ? StarPlanetSearchResult::kUnReg
                                          : result));
    return packet;
  }
  packet.Encode1(std::to_underlying(result));
  sp::StarPlanetBoardRow blank = *identity;
  blank.rank = 0;
  blank.point = 0;
  for (size_t index = 0; index < kStarPlanetSearchRows; ++index) {
    const sp::StarPlanetBoardRow* found =
        board->FindRow(index, identity->character_id);
    EncodeFixedRankerRow(packet, found != nullptr ? *found : blank);
  }
  return packet;
}

OutPacket StarPlanetCharacterInfo(
    const game::character::CharacterData& character, const bool from_user_list,
    const bool online, const int64_t now) {
  const game::character::CharacterStat& stat = character.character_stat();
  const game::character::CharacterRecords& records = character.records();
  const game::character::StarPlanetRecord& record =
      sp::StarPlanetRecordOf(records);
  OutPacket packet(opcode::Server::kCharacterInfo);
  packet.Encode4(stat.character_id);
  packet.Encode1(kStarPlanetUserInfo);
  packet.Encode1(from_user_list ? 1 : 0);
  packet.Encode1(online ? 1 : 0);
  packet.EncodeStr(stat.character_name);
  packet.Encode4(static_cast<uint32_t>(record.star_point));
  for (const spc::StarPlanetMiniGame game : spc::kStarPlanetMiniGames) {
    packet.Encode4(
        static_cast<uint32_t>(sp::PointOf(records, std::to_underlying(game))));
  }
  packet.Encode1(sp::IsShiningStar(record, now) ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(record.shining_star_count));
  if (!online) {
    return packet;
  }
  const game::character::AvatarLook look = character.MakeAvatarLook();
  packet.EncodeBuffer(game::character::PackCharacterLook(look));
  packet.EncodeBuffer(PackedCharacterLookPet(look));
  packet.Encode4(static_cast<uint32_t>(look.job));
  packet.Encode4(look.beast_tamer_has_ear ? 1 : 0);
  packet.Encode4(look.beast_tamer_has_tail ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(look.beast_tamer_ear_id));
  packet.Encode4(static_cast<uint32_t>(look.beast_tamer_tail_id));
  return packet;
}

}  // namespace lonems::net::packets::star_planet
