#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_INVASION_SUPPORT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_INVASION_SUPPORT_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::invasion {

// CInvasionSupportMan::OnInvasionSupportStateChange 0x8FFB60 nState
enum class SupportState : int32_t {
  // Closes UIs 170, 171, 172 and 177
  kClosed = 0,
  // Clears the notice list and opens the chosen UI
  kOpen = 1,
};

// CInvasionSupportMan::OnInvasionSystemMsg 0x900840 mode
enum class SystemMsg : int32_t {
  // StringPool 11529
  kStrongerEnemies = 0,
  // StringPool 11530
  kCommanderJoins = 1,
  // StringPool 11531
  kDefenseFailed = 2,
};

// CInvasionSupportMan::OnInvasionSupportStateChange 0x8FFB60
[[nodiscard]] OutPacket InvasionSupportState(SupportState state,
                                             int64_t boss_hp, int32_t boss_type,
                                             std::string_view boss_key);
// CInvasionSupportMan::OnInvasionSupportAttackResult 0x900100, no notices
[[nodiscard]] OutPacket InvasionSupportAttackResult(int64_t boss_hp,
                                                    int32_t boss_type);
// CInvasionSupportMan::OnInvasionSupportSettingResult 0x8FD420
[[nodiscard]] OutPacket InvasionSupportSettingRefresh();
// CInvasionSupportMan::OnInvasionElapsedTime 0x8FD500
[[nodiscard]] OutPacket InvasionElapsedTime(int32_t remaining_ms);
// CInvasionSupportMan::OnInvasionSystemMsg 0x900840
[[nodiscard]] OutPacket InvasionSystemMessage(SystemMsg mode,
                                              int64_t file_time);

}  // namespace lonems::net::packets::invasion

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_INVASION_SUPPORT_PACKET_H_
