#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_PLANET_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_PLANET_PACKET_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/star_planet/star_planet.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

struct StarPlanetChannelUserCount {
  int32_t channel_id = 0;
  int32_t user_count = 0;
};

// CWvsContext::OnStarPlanetUserCount 0x1676800 (LP 68)
[[nodiscard]] OutPacket StarPlanetUserCount(
    std::span<const StarPlanetChannelUserCount> channels);

}  // namespace lonems::net::packets::wvs_context

namespace lonems::net::packets::star_planet {

// CWvsContext::OnStarPlanetResult 0x16A0160 switches on the leading u8
enum class StarPlanetResultType : uint8_t {
  kRankerList = 6,
  kUserNearRankerList = 8,
  kSearchUser = 9,
};

// DecodeStarPlanetSearchRankUser 0x169FE80: only 12 carries the ten rows
enum class StarPlanetSearchResult : uint8_t {
  kTryAgain = 10,
  kUnReg = 11,
  kSuccess = 12,
  kUnknown = 13,
};

// LP 343: DecodeStarPlanetRoundInfo 0x1663D00 with no presence byte
[[nodiscard]] OutPacket StarPlanetRoundInfo(
    const game::star_planet::StarPlanetBoard& board);

// DecodeStarPlanetRankerList 0x169F9A0 (LP 344 / 6). No list keeps the cache
[[nodiscard]] OutPacket StarPlanetRankerList(
    uint8_t index, int32_t version, bool has_list,
    std::span<const game::star_planet::StarPlanetBoardRow> rows);

// DecodeStarPlanetUserNearList 0x169FB40 (LP 344 / 8)
[[nodiscard]] OutPacket StarPlanetUserNearRankerList(
    uint8_t index, std::span<const game::star_planet::StarPlanetBoardRow> rows);

// DecodeStarPlanetSearchRankUser 0x169FE80 (LP 344 / 9)
[[nodiscard]] OutPacket StarPlanetSearchUser(
    std::string_view name, StarPlanetSearchResult result,
    const game::star_planet::StarPlanetBoard* board,
    const game::star_planet::StarPlanetBoardRow* identity);

// CUIUserInfo_StarPlanet::OnPacket 0x13D6330, the Star Planet form of LP 92
[[nodiscard]] OutPacket StarPlanetCharacterInfo(
    const game::character::CharacterData& character, bool from_user_list,
    bool online, int64_t now);

}  // namespace lonems::net::packets::star_planet

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_STAR_PLANET_PACKET_H_
