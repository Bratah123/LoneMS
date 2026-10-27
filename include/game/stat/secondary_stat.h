#ifndef LONEMS_GAME_STAT_SECONDARY_STAT_H_
#define LONEMS_GAME_STAT_SECONDARY_STAT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "net/packet.h"

namespace lonems::game::stat {

// SecondaryStat::DecodeForRemote 0x439350 reads a 16 x u32 flag mask.
inline constexpr size_t kSecondaryStatRemoteFlagWords = 16;

// SecondaryStat::StopForceAtom::Decode 0xD2E730.
struct StopForceAtom {
  int32_t idx = 0;
  int32_t count = 0;
  int32_t weapon_id = 0;
  std::vector<int32_t> angle_info;

  void Encode(net::OutPacket& packet) const;
};

class SecondaryStat {
 public:
  // SecondaryStat::DecodeForRemote 0x439350.
  void EncodeForRemote(net::OutPacket& packet) const;

 private:
  std::array<uint32_t, kSecondaryStatRemoteFlagWords> remote_flags_{};
  uint8_t defense_att_ = 0;
  uint8_t defense_state_ = 0;
  uint8_t pvp_damage_ = 0;
  StopForceAtom stop_force_atom_;
  int32_t viper_energy_charge_ = 0;
};

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_SECONDARY_STAT_H_
