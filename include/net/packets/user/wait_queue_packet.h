#ifndef LONEMS_NET_PACKETS_USER_WAIT_QUEUE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_WAIT_QUEUE_PACKET_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::net::packets::wait_queue {

// CUserLocal::OnBossPartyCheckDone 0x1488D30 u32 result
enum class BossPartyCheckResult : uint32_t {
  // SP 12429
  kEntryLimit = 0,
  // CTabBoss::SendRequestBossParty 0x132C7D0 asks, then sends CP 430 2
  kAllowed = 1,
  // SP 12430
  kMemberRequirement = 2,
  // SP 12431
  kMemberOffline = 3,
  // SP 12432
  kMemberCannotMove = 4,
  // SP 11156
  kQueueUnavailableHere = 5,
  // Any other value: SP 12723
  kFailed = 6,
};

// CUser::OnWaitQueueReponse 0x1462470 u8 type
enum class WaitQueueReponseType : uint8_t {
  // Stores the line and the field, opens CUIWaitQueue when the field is set
  kRegister = 8,
  kRefuse = 9,
  // 10 and 11 both clear CWvsContext+30480, closing CUIWaitQueue
  kClear = 10,
  kClearOnEntry = 11,
  // SP 11164 YesNo, answered with CP 430 4 or 5
  kReadyCheck = 15,
};

// 0x142F550 type 8 notice, the u8 after the type
enum class WaitQueueNotice : uint8_t {
  kNone = 0,
  // SP 11161
  kRegistered = 2,
  // SP 11162
  kDeleted = 3,
  // SP 11166
  kOtherCanceled = 12,
  // SP 11165
  kTimedOut = 13,
  // SP 11167
  kFailed = 14,
};

// 0x142F550 type 9 result, the fifth u32
enum class WaitQueueRefuseReason : uint32_t {
  kNone = 0,
  // SP 12798
  kTryLater = 2,
  // SP 11153
  kLeaveParty = 3,
  // SP 11154
  kRequestInProgress = 4,
  // SP 11156
  kQueueUnavailableHere = 5,
  // SP 11157
  kLevel = 6,
  // SP 12743
  kInvalidRequest = 7,
  // SP 11155
  kContentUnavailable = 8,
  // SP 11159
  kPartyMember = 9,
  // SP 11160
  kFullParty = 10,
  // SP 11158
  kNotSameChannel = 11,
};

// LP 710
[[nodiscard]] OutPacket BossPartyCheckDone(BossPartyCheckResult result);

// LP 477 through CUserPool::OnUserCommonPacket, so the user's id leads
[[nodiscard]] OutPacket WaitQueueReponse(uint32_t character_id,
                                         WaitQueueReponseType type,
                                         uint32_t queue_type, uint32_t queue_id,
                                         WaitQueueNotice notice,
                                         WaitQueueRefuseReason reason,
                                         uint32_t field_id);

}  // namespace lonems::net::packets::wait_queue

#endif  // LONEMS_NET_PACKETS_USER_WAIT_QUEUE_PACKET_H_
