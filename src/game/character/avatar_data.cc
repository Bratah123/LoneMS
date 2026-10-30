#include "game/character/avatar_data.h"

#include "game/character/avatar_look.h"
#include "game/job/job.h"
#include "net/packet.h"

namespace lonems::game::character {

// AvatarData::Decode 0x9D2270: Zero jobs carry a second AvatarLook
void AvatarData::Encode(net::OutPacket& packet) const {
  character_stat.Encode(packet, character_card);
  avatar_look.Encode(packet);
  if (job::IsZeroJob(character_stat.job)) {
    zero_sub_avatar_look.value_or(AvatarLook{}).Encode(packet);
  }
}

void AvatarData::Decode(net::InPacket& packet) {
  character_stat.Decode(packet, character_card);
  avatar_look.Decode(packet);
  zero_sub_avatar_look.reset();
  if (job::IsZeroJob(character_stat.job)) {
    zero_sub_avatar_look.emplace().Decode(packet);
  }
}

}  // namespace lonems::game::character
