#ifndef LONEMS_NET_PACKETS_STAGE_STAGE_PACKET_H_
#define LONEMS_NET_PACKETS_STAGE_STAGE_PACKET_H_

#include <cstdint>
#include <string>
#include <vector>

#include "game/field/field_state.h"
#include "net/packet.h"
#include "user/user.h"

namespace lonems::net::packets::stage {

// CStage::OnSetField 0xCF6240 notifier dialog: a title and its lines
struct FieldNotifier {
  std::string title;
  std::vector<std::string> lines;
};

// CStage::OnSetField 0xCF6240. CharacterData goes on the first SetField only
[[nodiscard]] OutPacket SetField(const user::User& user, uint8_t channel_id,
                                 const FieldNotifier& notifier,
                                 const game::field::FieldStageState& field,
                                 const game::field::TransferTarget& target);

}  // namespace lonems::net::packets::stage

#endif  // LONEMS_NET_PACKETS_STAGE_STAGE_PACKET_H_
