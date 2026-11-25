#ifndef LONEMS_GAME_FIELD_FIELD_STATE_H_
#define LONEMS_GAME_FIELD_FIELD_STATE_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::net {
class OutPacket;
}  // namespace lonems::net

namespace lonems::wz {
struct Portal;
}  // namespace lonems::wz

namespace lonems::game::field {

using ObjectId = uint32_t;

// SetField mob stat adjust rate. The client reads it and drops it
inline constexpr int32_t kDefaultMobStatAdjustRate = 100;

// CFieldCustom::Decode 0x883000
struct FieldCustom {
  int32_t party_bonus_exp_rate = 0;
  std::string bgm;
  int32_t bg_field_id = 0;

  void Encode(net::OutPacket& packet) const;
};

// What the user's action did to a reactor. The handler runs the script
struct ReactorHitResult {
  int32_t template_id = 0;
  ObjectId object_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int32_t old_state = 0;
  // The state it reached
  int32_t state = 0;
  // The Map.wz placement name, empty for a scripted reactor
  std::string_view name;
  // Reached a state with no event: its script runs, it waits for its respawn
  bool destroyed = false;
  bool broken = false;
};

// What CStage::OnSetField 0xCF6240 reads about the field itself
struct FieldStageState {
  int32_t mob_stat_adjust_rate = kDefaultMobStatAdjustRate;
  std::optional<FieldCustom> custom;
  bool pvp = false;
  std::vector<std::string> shown_objects;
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
