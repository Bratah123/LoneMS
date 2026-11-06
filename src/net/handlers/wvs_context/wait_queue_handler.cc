#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "server/channel/wait_queue.h"
#include "user/user.h"

namespace lonems::server {

namespace {

// CP 430 u8 mode
enum class WaitQueueRequestType : uint8_t {
  // CTabBoss::SendRequestBossParty 0x132C7D0 after the SP 12424 YesNo
  kRegister = 2,
  // CUIWaitQueue::OnButtonClicked 0x1400640 button 1000, the stored line
  kCancel = 3,
  // CUser::OnWaitQueueReponse 0x1462470 type 15 YesNo, yes and no
  kReady = 4,
  kNotReady = 5,
};

}  // namespace

// CTabBoss::SendCheckBossParty 0x132C500: queue type, id, boss, difficulty
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kCheckBossPartyByScript) {
  const uint32_t queue_type = packet.Decode4();
  const uint32_t queue_id = packet.Decode4();
  const auto boss_index = static_cast<int32_t>(packet.Decode4());
  const auto difficulty = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  server.wait_queue().CheckBossParty(client, queue_type, queue_id, boss_index,
                                     difficulty);
}

// CWvsContext::SendWaitQueueRequest 0x1675E10: time, mode, queue type, id
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kWaitQueueRequest) {
  static_cast<void>(packet.Decode4());
  const auto type = static_cast<WaitQueueRequestType>(packet.Decode1());
  const uint32_t queue_type = packet.Decode4();
  const uint32_t queue_id = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  WaitQueue& queue = server.wait_queue();
  switch (type) {
    case WaitQueueRequestType::kRegister:
      queue.Register(client, queue_type, queue_id);
      return;
    case WaitQueueRequestType::kCancel:
      queue.Cancel(client, queue_type, queue_id);
      return;
    case WaitQueueRequestType::kReady:
    case WaitQueueRequestType::kNotReady:
      queue.AnswerReady(client, type == WaitQueueRequestType::kReady);
      return;
  }
}

}  // namespace lonems::server
