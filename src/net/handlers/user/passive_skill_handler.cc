#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/stat/user_stat.h"
#include "user/user.h"

namespace lonems::server {

// CUserLocal::UpdatePassiveSkillData 0x152C360 sends it unless bDontSend
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPassiveskillInfoUpdate) {
  user::PassiveSkillInfoUpdate update;
  update.update_time = packet.Decode4();
  update.character_potential_psd_lock_free = packet.Decode1() != 0;
  update.temporary_stat_psd_lock_free = packet.Decode1() != 0;
  if (packet.failed()) {
    return;
  }
  client.stat().set_passive_skill_info_update(update);
}

}  // namespace lonems::server
