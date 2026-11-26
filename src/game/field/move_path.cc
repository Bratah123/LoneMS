#include "game/field/move_path.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"

namespace lonems::game::field {

namespace {

enum class ElemFields : uint8_t {
  kNormal,
  kJump,
  kTeleport,
  kStatChange,
  kStartFallDown,
  kFlyingBlock,
  kActionOnly,
  kAngle,
  kNone,
};

using Mpa = MovePathAttribute;

// CMovePathCommon::Encode 0xB37EB0 attr groups (v162 values)
constexpr std::array kNormalAttrs = {Mpa::kNormal,
                                     Mpa::kHangOnBack,
                                     Mpa::kFallDown,
                                     Mpa::kDragDown,
                                     Mpa::kWings,
                                     Mpa::kMobAttackLeap,
                                     Mpa::kBattlePvpMugongSomerSault,
                                     Mpa::kBattlePvpHelenaStepShot};
constexpr std::array kJumpAttrs = {Mpa::kJump,
                                   Mpa::kImpact,
                                   Mpa::kStartWings,
                                   Mpa::kMobToss,
                                   Mpa::kMobTossSlowDown,
                                   Mpa::kDashSlide,
                                   Mpa::kMobStopNodeStart,
                                   Mpa::kMobBeforeNode,
                                   Mpa::kMobTeleport,
                                   Mpa::kMobAttackRush};
constexpr std::array kTeleportAttrs = {
    Mpa::kImmediate,      Mpa::kTeleport,
    Mpa::kRandomTeleport, Mpa::kDemonTraceTeleport,
    Mpa::kReturnTeleport, Mpa::kAssaulter,
    Mpa::kAssassination,  Mpa::kRush,
    Mpa::kSitDown,        Mpa::kBlinkLight,
    Mpa::kTeleportZero1,  Mpa::kZeroTag,
    Mpa::kRetreatShot,    Mpa::kDbBladeAscension,
    Mpa::kMobRightAngle};
constexpr std::array kAngleAttrs = {Mpa::kAngleImpact, Mpa::kMobAttackRushStop,
                                    Mpa::kUnknown69};
constexpr std::array kFallStartNormalAttrs = {Mpa::kFallDown, Mpa::kDragDown};
constexpr std::array kFallStartJumpAttrs = {Mpa::kMobToss,
                                            Mpa::kMobTossSlowDown};

// CMovePath::Decode 0xB38990 action only attrs 28-49 and 55-58
constexpr bool IsActionOnly(const Mpa attr) {
  return (attr >= Mpa::kUnknown28 && attr <= Mpa::kUnknown49) ||
         (attr >= Mpa::kStarPlanetRidingBooster && attr <= Mpa::kMobLadder);
}

constexpr ElemFields ComputeFieldsOf(const Mpa attr) {
  if (std::ranges::contains(kNormalAttrs, attr)) {
    return ElemFields::kNormal;
  }
  if (std::ranges::contains(kJumpAttrs, attr)) {
    return ElemFields::kJump;
  }
  if (std::ranges::contains(kTeleportAttrs, attr)) {
    return ElemFields::kTeleport;
  }
  if (std::ranges::contains(kAngleAttrs, attr)) {
    return ElemFields::kAngle;
  }
  switch (attr) {
    case Mpa::kStatChange:
      return ElemFields::kStatChange;
    case Mpa::kStartFallDown:
      return ElemFields::kStartFallDown;
    case Mpa::kFlyingBlock:
      return ElemFields::kFlyingBlock;
    default:
      break;
  }
  return IsActionOnly(attr) ? ElemFields::kActionOnly : ElemFields::kNone;
}

constexpr size_t kAttrValueCount = 256;

constexpr std::array<ElemFields, kAttrValueCount> MakeElemFieldsTable() {
  std::array<ElemFields, kAttrValueCount> table{};
  for (size_t value = 0; value < table.size(); ++value) {
    table[value] = ComputeFieldsOf(static_cast<Mpa>(value));
  }
  return table;
}

// One load per element on the hottest packet instead of scanning the groups
constexpr std::array<ElemFields, kAttrValueCount> kElemFields =
    MakeElemFieldsTable();

ElemFields FieldsOf(const Mpa attr) {
  return kElemFields[std::to_underlying(attr)];
}

bool HasPosition(const ElemFields fields) {
  return fields == ElemFields::kNormal || fields == ElemFields::kTeleport ||
         fields == ElemFields::kFlyingBlock || fields == ElemFields::kAngle;
}

int16_t DecodeI16(net::InPacket& packet) {
  return static_cast<int16_t>(packet.Decode2());
}

void EncodeI16(net::OutPacket& packet, const int16_t value) {
  packet.Encode2(static_cast<uint16_t>(value));
}

void DecodeElem(net::InPacket& packet, MovePathElem& elem,
                const MovePathElem& previous) {
  elem.attr = static_cast<Mpa>(packet.Decode1());
  const ElemFields fields = FieldsOf(elem.attr);
  if (!HasPosition(fields)) {
    elem.x = previous.x;
    elem.y = previous.y;
  }
  switch (fields) {
    case ElemFields::kNormal:
      elem.x = DecodeI16(packet);
      elem.y = DecodeI16(packet);
      elem.vx = DecodeI16(packet);
      elem.vy = DecodeI16(packet);
      elem.fh = packet.Decode2();
      if (std::ranges::contains(kFallStartNormalAttrs, elem.attr)) {
        elem.fh_fall_start = packet.Decode2();
      }
      elem.x_offset = DecodeI16(packet);
      elem.y_offset = DecodeI16(packet);
      break;
    case ElemFields::kJump:
      elem.vx = DecodeI16(packet);
      elem.vy = DecodeI16(packet);
      if (std::ranges::contains(kFallStartJumpAttrs, elem.attr)) {
        elem.fh_fall_start = packet.Decode2();
      }
      break;
    case ElemFields::kTeleport:
      elem.x = DecodeI16(packet);
      elem.y = DecodeI16(packet);
      elem.fh = packet.Decode2();
      break;
    case ElemFields::kStatChange:
      elem.stat_change_sn = packet.Decode1();
      return;
    case ElemFields::kStartFallDown:
      elem.vx = DecodeI16(packet);
      elem.vy = DecodeI16(packet);
      elem.fh_fall_start = packet.Decode2();
      break;
    case ElemFields::kFlyingBlock:
      elem.x = DecodeI16(packet);
      elem.y = DecodeI16(packet);
      elem.vx = DecodeI16(packet);
      elem.vy = DecodeI16(packet);
      break;
    case ElemFields::kAngle:
      elem.x = DecodeI16(packet);
      elem.y = DecodeI16(packet);
      elem.vx = DecodeI16(packet);
      elem.vy = DecodeI16(packet);
      elem.fh = packet.Decode2();
      break;
    case ElemFields::kActionOnly:
    case ElemFields::kNone:
      break;
  }
  elem.move_action = packet.Decode1();
  elem.elapse = packet.Decode2();
  elem.forced_stop = packet.Decode1() != 0;
}

void EncodeElem(net::OutPacket& packet, const MovePathElem& elem) {
  packet.Encode1(std::to_underlying(elem.attr));
  switch (FieldsOf(elem.attr)) {
    case ElemFields::kNormal:
      EncodeI16(packet, elem.x);
      EncodeI16(packet, elem.y);
      EncodeI16(packet, elem.vx);
      EncodeI16(packet, elem.vy);
      packet.Encode2(elem.fh);
      if (std::ranges::contains(kFallStartNormalAttrs, elem.attr)) {
        packet.Encode2(elem.fh_fall_start);
      }
      EncodeI16(packet, elem.x_offset);
      EncodeI16(packet, elem.y_offset);
      break;
    case ElemFields::kJump:
      EncodeI16(packet, elem.vx);
      EncodeI16(packet, elem.vy);
      if (std::ranges::contains(kFallStartJumpAttrs, elem.attr)) {
        packet.Encode2(elem.fh_fall_start);
      }
      break;
    case ElemFields::kTeleport:
      EncodeI16(packet, elem.x);
      EncodeI16(packet, elem.y);
      packet.Encode2(elem.fh);
      break;
    case ElemFields::kStatChange:
      packet.Encode1(elem.stat_change_sn);
      return;
    case ElemFields::kStartFallDown:
      EncodeI16(packet, elem.vx);
      EncodeI16(packet, elem.vy);
      packet.Encode2(elem.fh_fall_start);
      break;
    case ElemFields::kFlyingBlock:
      EncodeI16(packet, elem.x);
      EncodeI16(packet, elem.y);
      EncodeI16(packet, elem.vx);
      EncodeI16(packet, elem.vy);
      break;
    case ElemFields::kAngle:
      EncodeI16(packet, elem.x);
      EncodeI16(packet, elem.y);
      EncodeI16(packet, elem.vx);
      EncodeI16(packet, elem.vy);
      packet.Encode2(elem.fh);
      break;
    case ElemFields::kActionOnly:
    case ElemFields::kNone:
      break;
  }
  packet.Encode1(elem.move_action);
  packet.Encode2(elem.elapse);
  packet.Encode1(elem.forced_stop ? 1 : 0);
}

}  // namespace

MovePath MovePath::GroundStep(const int16_t from_x, const int16_t from_y,
                              const MovePathElem& step) {
  MovePath path;
  path.start_x_ = from_x;
  path.start_y_ = from_y;
  path.encoded_gather_duration_ = step.elapse;
  path.elem_count_ = 1;
  path.elems_.front() = step;
  return path;
}

void MovePath::Decode(net::InPacket& packet, const bool with_trailer) {
  const size_t start_offset = packet.offset();
  encoded_gather_duration_ = packet.Decode4();
  start_x_ = DecodeI16(packet);
  start_y_ = DecodeI16(packet);
  start_vx_ = DecodeI16(packet);
  start_vy_ = DecodeI16(packet);
  const size_t count = packet.Decode1();
  elem_count_ = 0;
  const MovePathElem start{.x = start_x_, .y = start_y_};
  for (size_t index = 0; index < count && !packet.failed(); ++index) {
    elems_[index] = MovePathElem{};
    DecodeElem(packet, elems_[index], index == 0 ? start : elems_[index - 1]);
    elem_count_ = index + 1;
  }
  size_without_trailer_ = packet.offset() - start_offset;
  raw_without_trailer_ =
      packet.failed()
          ? std::span<const uint8_t>{}
          : packet.data().subspan(start_offset, size_without_trailer_);
  key_pad_state_count_ = 0;
  rect_ = MovePathRect{};
  if (!with_trailer || packet.failed()) {
    return;
  }
  const size_t key_pad_count = packet.Decode1();
  const size_t key_pad_bytes = (key_pad_count + 1) / 2;
  for (size_t index = 0; index < key_pad_bytes && !packet.failed(); ++index) {
    key_pad_states_[index] = packet.Decode1();
  }
  if (!packet.failed()) {
    key_pad_state_count_ = key_pad_count;
  }
  rect_.left = DecodeI16(packet);
  rect_.top = DecodeI16(packet);
  rect_.right = DecodeI16(packet);
  rect_.bottom = DecodeI16(packet);
}

void MovePath::Encode(net::OutPacket& packet, const bool with_trailer) const {
  packet.Encode4(encoded_gather_duration_);
  EncodeI16(packet, start_x_);
  EncodeI16(packet, start_y_);
  EncodeI16(packet, start_vx_);
  EncodeI16(packet, start_vy_);
  packet.Encode1(static_cast<uint8_t>(elem_count_));
  for (const MovePathElem& elem : elems()) {
    EncodeElem(packet, elem);
  }
  if (!with_trailer) {
    return;
  }
  packet.Encode1(static_cast<uint8_t>(key_pad_state_count_));
  const size_t key_pad_bytes = (key_pad_state_count_ + 1) / 2;
  for (size_t index = 0; index < key_pad_bytes; ++index) {
    packet.Encode1(key_pad_states_[index]);
  }
  EncodeI16(packet, rect_.left);
  EncodeI16(packet, rect_.top);
  EncodeI16(packet, rect_.right);
  EncodeI16(packet, rect_.bottom);
}

const MovePathElem* MovePath::LastPositioned() const {
  const std::span<const MovePathElem> all = elems();
  const auto found = std::ranges::find_if(
      all.rbegin(), all.rend(), [](const MovePathElem& elem) {
        return HasPosition(FieldsOf(elem.attr));
      });
  return found == all.rend() ? nullptr : &*found;
}

}  // namespace lonems::game::field
