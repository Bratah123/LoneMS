#include "game/stat/secondary_stat.h"

#include <cstdint>

#include "net/packet.h"

namespace lonems::game::stat {

void StopForceAtom::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(idx));
  packet.Encode4(static_cast<uint32_t>(count));
  packet.Encode4(static_cast<uint32_t>(weapon_id));
  packet.Encode4(static_cast<uint32_t>(angle_info.size()));
  for (const int32_t angle : angle_info) {
    packet.Encode4(static_cast<uint32_t>(angle));
  }
}

void SecondaryStat::EncodeForRemote(net::OutPacket& packet) const {
  for (const uint32_t word : remote_flags_) {
    packet.Encode4(word);
  }
  packet.Encode1(defense_att_);
  packet.Encode1(defense_state_);
  packet.Encode1(pvp_damage_);
  stop_force_atom_.Encode(packet);
  packet.Encode4(static_cast<uint32_t>(viper_energy_charge_));
}

}  // namespace lonems::game::stat
