#ifndef LONEMS_NET_PACKETS_FIELD_STAR_PLANET_MATCHING_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_STAR_PLANET_MATCHING_PACKET_H_

#include <cstdint>
#include <span>

#include "net/packet.h"

namespace lonems::net::packets::star_planet_matching {

// CUIStarPlanetMatching::ErrorNotice 0x1299F40, LP 1169 nErrorCode
enum class StarPlanetMatchingErrorCode : int32_t {
  kNone = 0,
  // SP 12505, closes the window
  kAlreadyMatching = 1,
  // SP 12506, state 0
  kNotInParty = 2,
  // SP 12507, state 0
  kNotPartyLeader = 3,
  // SP 12515, closes the window
  kNotAcceptedCanceled = 4,
  // SP 12514, back to state 1
  kNotAcceptedRestart = 5,
  // SP 12508, back to state 1
  kNotEnoughPlayersRestart = 6,
  // SP 12509, back to state 1
  kNotEnoughPeopleRestart = 7,
  // SP 12510, state 0
  kTooManyPeopleCanceled = 8,
  // SP 12511, closes the window
  kEnterFailed = 9,
  // SP 12512, state 0
  kPartyMemberElsewhere = 10,
  // SP 12513, closes the window
  kPartyMemberWaiting = 11,
  // SP 12516, state 0
  kPlayerNotFound = 12,
  // SP 12532, closes the window
  kUnavailable = 13,
  // SP 12540 with QuestEx 43611 handicap and sec, closes the window
  kDeclinePenalty = 14,
  // SP 12559, state 0
  kInParty = 15,
  // SP 12839, state 0
  kNotEnoughPeople = 16,
  // SP 12560, state 0
  kTooManyPeople = 17,
  // SP 12564, closes the window
  kPartyMemberBlocked = 18,
};

// CStarPlanetMatchingMan::OnOpenUI 0xCFF570 category list entry
struct StarPlanetMatchingCategory {
  int32_t category = 0;
  std::span<const int32_t> options;
};

// LP 1164 StarPlanetMatching_OpenUI
[[nodiscard]] OutPacket StarPlanetMatchingOpenUI(
    int32_t mini_game_type, uint32_t party_boss_id, bool in_party,
    int32_t min_user, int32_t max_user,
    std::span<const StarPlanetMatchingCategory> categories);
// LP 1165
[[nodiscard]] OutPacket StarPlanetMatchingRegisterAck(int32_t mini_game_type);
// LP 1166
[[nodiscard]] OutPacket StarPlanetMatchingUnRegisterAck(int32_t mini_game_type);
// LP 1167
[[nodiscard]] OutPacket StarPlanetMatchingWaitAssent(int32_t mini_game_type);
// LP 1168
[[nodiscard]] OutPacket StarPlanetMatchingTransfer(int32_t mini_game_type);
// LP 1169
[[nodiscard]] OutPacket StarPlanetMatchingError(
    int32_t mini_game_type, StarPlanetMatchingErrorCode error);

}  // namespace lonems::net::packets::star_planet_matching

#endif  // LONEMS_NET_PACKETS_FIELD_STAR_PLANET_MATCHING_PACKET_H_
