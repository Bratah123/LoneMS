#ifndef LONEMS_NET_PACKETS_USER_BEAST_TAMER_PACKET_H_
#define LONEMS_NET_PACKETS_USER_BEAST_TAMER_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::user {

// CWvsContext::OnBeastTamerEarTailVisible 0x1710EB0 part byte
enum class BeastTamerEarTailPart : uint8_t {
  // Sets CUser+795, then UpdateBeastTamerEarEffect
  kEar = 0,
  // Sets CUser+799, then UpdateBeastTamerTailEffect
  kTail = 1,
};

// LP 349, CWvsContext::OnBeastTamerEarTailVisible 0x1710EB0
[[nodiscard]] OutPacket BeastTamerEarTailVisible(uint32_t character_id,
                                                 BeastTamerEarTailPart part,
                                                 bool visible);

// CBeastTamerHawk state machine 0x580080 bird states, CP 626 and LP 571 u8
enum class BeastTamerHawkState : uint8_t {
  kIdle = 0,
  // OnArriveTarget 0x57F810 case 1: one 112110005 attack on the target mob
  kDefensiveFormation = 1,
  // ReserveSortie 0x57F500: the 112111004 sortie on the target mob
  kBabyBombers = 2,
  // CBeastTamerHawk_OnTarget 0x57EBD0 takes it without a mob: birds go home
  kReturn = 3,
  // ReserveSortie 0x57F500: the 112111016 sortie
  kTornadoFlight = 4,
};

// LP 571, CUserRemote::OnBeastTamerHawkTarget 0x1567AB0 -> OnTarget 0x57EBD0
[[nodiscard]] OutPacket UserBeastTamerHawkTarget(uint32_t character_id,
                                                 BeastTamerHawkState state,
                                                 uint32_t mob_id);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_BEAST_TAMER_PACKET_H_
