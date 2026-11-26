#ifndef LONEMS_GAME_FIELD_MOVE_PATH_H_
#define LONEMS_GAME_FIELD_MOVE_PATH_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "net/packet.h"

namespace lonems::game::field {

// CMovePath::Decode 0xB38990 reads a u8 element count
inline constexpr size_t kMaxMovePathElems = 255;
// CMovePath::Decode 0xB38990 reads a u8 keypad state count
inline constexpr size_t kMaxKeyPadStates = 255;

// KMST MovePathAttribute. v162 lacks STARTDRAGDOWN, so 16-26 are KMST - 1
enum class MovePathAttribute : uint8_t {
  kNormal = 0,
  kJump = 1,
  kImpact = 2,
  kImmediate = 3,
  kTeleport = 4,
  kRandomTeleport = 5,
  kDemonTraceTeleport = 6,
  kReturnTeleport = 7,
  kHangOnBack = 8,
  kAssaulter = 9,
  kAssassination = 10,
  kRush = 11,
  kStatChange = 12,
  kSitDown = 13,
  kStartFallDown = 14,
  kFallDown = 15,
  kDragDown = 16,
  kStartWings = 17,
  kWings = 18,
  kAranAdjust = 19,
  kMobToss = 20,
  kMobTossSlowDown = 21,
  kFlyingBlock = 22,
  kDashSlide = 23,
  kBMageAdjust = 24,
  kBlinkLight = 25,
  kTeleportZero1 = 26,
  // 27-49 drop one more KMST entry somewhere, so their names are unresolved
  kUnknown27 = 27,
  kUnknown28 = 28,
  kUnknown49 = 49,
  // From 50 on v162 is KMST - 2
  kZeroTag = 50,
  kRetreatShot = 51,
  kDbBladeAscension = 52,
  kImpactIgnoreMovePath = 53,
  kAngleImpact = 54,
  kStarPlanetRidingBooster = 55,
  kUserToss = 56,
  kSlashJump = 57,
  kMobLadder = 58,
  kMobRightAngle = 59,
  kMobStopNodeStart = 60,
  kMobBeforeNode = 61,
  kMobTeleport = 62,
  kMobAttackRush = 63,
  kMobAttackRushStop = 64,
  kMobAttackLeap = 65,
  kBattlePvpMugongSomerSault = 66,
  kBattlePvpHelenaStepShot = 67,
  kUnknown68 = 68,
  kUnknown69 = 69,
};

// CMovePath ELEM (KMST names). Which fields are on the wire depends on attr
struct MovePathElem {
  MovePathAttribute attr = MovePathAttribute::kNormal;
  int16_t x = 0;
  int16_t y = 0;
  int16_t vx = 0;
  int16_t vy = 0;
  uint16_t fh = 0;
  uint16_t fh_fall_start = 0;
  int16_t x_offset = 0;
  int16_t y_offset = 0;
  uint8_t stat_change_sn = 0;
  uint8_t move_action = 0;
  uint16_t elapse = 0;
  bool forced_stop = false;
};

struct MovePathRect {
  int16_t left = 0;
  int16_t top = 0;
  int16_t right = 0;
  int16_t bottom = 0;
};

// Client CMovePath. Encode and Decode follow CMovePathCommon::Encode 0xB37EB0
class MovePath {
 public:
  [[nodiscard]] static MovePath GroundStep(int16_t from_x, int16_t from_y,
                                           const MovePathElem& step);
  // CMovePath::Decode 0xB38990. The trailer is read only on a passive path
  void Decode(net::InPacket& packet, bool with_trailer);
  // CMovePathCommon::Encode 0xB37EB0, which always writes the trailer
  void Encode(net::OutPacket& packet, bool with_trailer) const;

  [[nodiscard]] std::span<const MovePathElem> elems() const {
    return std::span(elems_).first(elem_count_);
  }
  [[nodiscard]] int16_t start_x() const { return start_x_; }
  [[nodiscard]] int16_t start_y() const { return start_y_; }
  [[nodiscard]] size_t size_without_trailer() const {
    return size_without_trailer_;
  }
  [[nodiscard]] std::span<const uint8_t> raw_without_trailer() const {
    return raw_without_trailer_;
  }
  // The last element that carries a position, or the start
  [[nodiscard]] const MovePathElem* LastPositioned() const;

 private:
  uint32_t encoded_gather_duration_ = 0;
  size_t size_without_trailer_ = 0;
  std::span<const uint8_t> raw_without_trailer_;
  int16_t start_x_ = 0;
  int16_t start_y_ = 0;
  int16_t start_vx_ = 0;
  int16_t start_vy_ = 0;
  size_t elem_count_ = 0;
  std::array<MovePathElem, kMaxMovePathElems> elems_;
  size_t key_pad_state_count_ = 0;
  std::array<uint8_t, (kMaxKeyPadStates + 1) / 2> key_pad_states_;
  MovePathRect rect_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_MOVE_PATH_H_
