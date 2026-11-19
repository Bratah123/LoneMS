#ifndef LONEMS_GAME_FIELD_FIELD_STATE_H_
#define LONEMS_GAME_FIELD_FIELD_STATE_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "net/packet.h"

namespace lonems::wz {
struct Portal;
}  // namespace lonems::wz

namespace lonems::game::field {

// SetField mob stat adjust rate. The client reads it and drops it
inline constexpr int32_t kDefaultMobStatAdjustRate = 100;

// CFieldCustom::Decode 0x883000. The member names are not traced yet
struct FieldCustom {
  int32_t unknown_12 = 0;
  std::string unknown_16;
  int32_t unknown_20 = 0;

  void Encode(net::OutPacket& packet) const {
    packet.Encode4(static_cast<uint32_t>(unknown_12));
    packet.EncodeStr(unknown_16);
    packet.Encode4(static_cast<uint32_t>(unknown_20));
  }
};

// What CStage::OnSetField 0xCF6240 reads about the field itself
struct FieldStageState {
  int32_t mob_stat_adjust_rate = kDefaultMobStatAdjustRate;
  std::optional<FieldCustom> custom;
  bool pvp = false;
  std::vector<std::string> banban_messages;
  int32_t stack_event_gauge = 0;
};

struct FieldPoint {
  int32_t x = 0;
  int32_t y = 0;
};

// Server-only. Which copy of a field: 0 is the shared field every user sees
using InstanceId = uint32_t;
inline constexpr InstanceId kSharedInstance = 0;

// A live field of a channel, the shared one or a copy owned by an instance
struct FieldKey {
  int32_t field_id = 0;
  InstanceId instance = kSharedInstance;

  friend auto operator<=>(const FieldKey&, const FieldKey&) = default;
};

// How a user arrives in a field (SetField map change form and its options)
struct TransferTarget {
  int32_t field_id = 0;
  // Never sent. The client sees an instanced field as the plain field id
  InstanceId instance = kSharedInstance;
  uint8_t portal = 0;
  std::optional<FieldPoint> spawn_position;
  bool revive = false;
  bool white_fade_in_out = false;
  bool overlap_screen = false;
  const wz::Portal* follow_portal = nullptr;
  uint32_t old_driver_id = 0;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_STATE_H_
