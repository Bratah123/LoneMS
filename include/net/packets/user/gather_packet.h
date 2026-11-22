#ifndef LONEMS_NET_PACKETS_USER_GATHER_PACKET_H_
#define LONEMS_NET_PACKETS_USER_GATHER_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::gather {

// CWvsContext::SetGatherErrMsg 0x16A8890 codes. Descriptive names
enum class GatherResult : int32_t {
  kSilent = 0,
  // StringPool 8396, also sent for Mining (no Mining text exists)
  kLevelTooLow = 2,
  kNoHerbalism = 3,
  kNoMining = 4,
  kTooTired = 5,
  kTooFar = 6,
  kCanceled = 7,
  // StringPool 7849 "Someone is already collecting it."
  kAlreadyGathering = 8,
  // StringPool 7850 "You cannot collect it yet."
  kNotReady = 9,
  kUnknownError = 10,
  // CUserLocal::OnGatherRequestResult 0x14AF370 starts the swings
  kStart = 11,
  kNoHerbTool = 12,
  kNoMineTool = 13,
};

// LP 635, CUserLocal::OnGatherRequestResult 0x14AF370. Answers CP 707
[[nodiscard]] OutPacket GatherRequestResult(uint32_t reactor_object_id,
                                            GatherResult result);
// LP 557, CUserRemote::OnGatherActionSet 0x1570B30: the swing starts
[[nodiscard]] OutPacket GatherActionSetStart(uint32_t character_id,
                                             int32_t tool_item_id,
                                             int32_t vehicle_id);
// LP 557 u8 0: the remote swing stops
[[nodiscard]] OutPacket GatherActionSetEnd(uint32_t character_id);
// LP 472, CUser::OnGatherResult 0x141A050: the face and the gauge's end
[[nodiscard]] OutPacket UserGatherResult(uint32_t character_id, bool success);

}  // namespace lonems::net::packets::gather

#endif  // LONEMS_NET_PACKETS_USER_GATHER_PACKET_H_
