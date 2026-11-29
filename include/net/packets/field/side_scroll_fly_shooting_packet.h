#ifndef LONEMS_NET_PACKETS_FIELD_SIDE_SCROLL_FLY_SHOOTING_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_SIDE_SCROLL_FLY_SHOOTING_PACKET_H_

#include <array>
#include <cstdint>

#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "net/packet.h"

namespace lonems::net::packets::field {

struct SsfShootingUserInfo {
  uint32_t character_id = 0;
  int32_t hearts = 0;
  int32_t level = 0;
  std::array<int32_t, game::field::kShooterBatteryCount> charges{};
  int32_t ready_battery = game::field::kNoReadyShooterBattery;
};

[[nodiscard]] OutPacket SsfShootingGameInit(int32_t max_hearts);
[[nodiscard]] OutPacket SsfShootingStageReady(int32_t stage_index, bool boss);
[[nodiscard]] OutPacket SsfShootingStageClear();
[[nodiscard]] OutPacket SsfShootingStageFail();
[[nodiscard]] OutPacket SsfShootingUserInfoPacket(
    const SsfShootingUserInfo& info);
[[nodiscard]] OutPacket SsfShootingUserLethalAttack(uint32_t character_id,
                                                    int32_t skill_id);

}

#endif
