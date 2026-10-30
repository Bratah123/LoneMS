#include "net/packets/field/drop_pool_packet.h"

#include <cstdint>
#include <variant>

#include "game/field/pool/drop_pool.h"
#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::drop_pool {

namespace {

// DROP +176 nDropMotionType, KMST DMT_NORMAL: the plain arc
constexpr uint32_t kDropMotionNormal = 0;
// DROP +180 nDropSpeed. 0 keeps the client's default fall speed
constexpr uint32_t kDefaultDropSpeed = 0;
// DROP +200 fRand, the value over a constant. 0 drops straight
constexpr uint32_t kNoDropRand = 0;
// DROP +160 bExplosiveDrop
constexpr bool kNotExplosiveDrop = false;
// DROP +152 bByPet
constexpr bool kNotByPet = false;
// OnDropEnterField 0x6F83A0: nonzero Putz -1073471723, above every page
constexpr bool kNotTopLayer = false;
// DROP +156 nFallingVY. 0 lets the client pick the vertical speed
constexpr uint16_t kDefaultFallingVy = 0;
// DROP +161 bFadeInEffect
constexpr bool kNoFadeIn = false;
// DROP +168 nMakeType. 2 with enter type 1 on mesos takes a special path
constexpr uint8_t kNormalMakeType = 0;
// DROP +172 bCollisionPickUp. 0 needs the pickup key
constexpr uint32_t kNoCollisionPickUp = 0;
// IsTimeLimitedItem 0x5E7FA0: a dateExpire of 2079-01-01 never expires
constexpr int64_t kPermanentFileTime = 150842304000000000;
// OnDropEnterField 0x6F83A0 aura: 1 Rare, 2 Epic, 3 Unique, 4 Legendary
constexpr uint8_t kNoItemAura = 0;
constexpr uint8_t kLegendaryAura = 4;
// GW_ItemSlotEquipOpt grade from 17 is the revealed form of 1-4
constexpr uint8_t kRevealedGradeOffset = 16;
// OnDropLeaveField 0x6F1B60 reads a u16 delay for an explode
constexpr uint16_t kNoExplodeDelay = 0;
// OnDropLeaveField 0x6F1B60 reads the pet index for a pet pickup
constexpr uint32_t kFirstPetIndex = 0;

uint8_t ItemAuraGrade(const game::field::Drop& drop) {
  const auto* equip =
      drop.item ? std::get_if<game::item::ItemSlotEquip>(&*drop.item) : nullptr;
  if (equip == nullptr) {
    return kNoItemAura;
  }
  uint8_t grade = equip->option.grade;
  if (grade > kRevealedGradeOffset) {
    grade -= kRevealedGradeOffset;
  }
  return grade <= kLegendaryAura ? grade : kNoItemAura;
}

// 0x6F83A0 reads the start and the delay for enter types 0, 1, 3 and 4
bool ReadsStartPosition(const game::field::DropEnterType type) {
  return type != game::field::DropEnterType::kOnTheFoothold;
}

}  // namespace

OutPacket DropEnterField(const game::field::Drop& drop,
                         const game::field::DropEnterType enter_type,
                         const int32_t delay_millis) {
  OutPacket packet(opcode::Server::kDropEnterField);
  packet.Encode1(static_cast<uint8_t>(game::field::DropType::kDefault));
  packet.Encode1(static_cast<uint8_t>(enter_type));
  packet.Encode4(drop.id);
  packet.Encode1(drop.is_money() ? 1 : 0);
  packet.Encode4(kDropMotionNormal);
  packet.Encode4(kDefaultDropSpeed);
  packet.Encode4(kNoDropRand);
  packet.Encode4(static_cast<uint32_t>(drop.info()));
  packet.Encode4(drop.owner_id);
  packet.Encode1(static_cast<uint8_t>(drop.own_type));
  packet.Encode2(static_cast<uint16_t>(drop.x));
  packet.Encode2(static_cast<uint16_t>(drop.y));
  packet.Encode4(drop.source_id);
  if (ReadsStartPosition(enter_type)) {
    packet.Encode2(static_cast<uint16_t>(drop.start_x));
    packet.Encode2(static_cast<uint16_t>(drop.start_y));
    packet.Encode4(static_cast<uint32_t>(delay_millis));
  }
  packet.Encode1(kNotExplosiveDrop ? 1 : 0);
  if (drop.item.has_value()) {
    packet.Encode8(static_cast<uint64_t>(util::ToFileTime(
        game::item::Base(*drop.item).date_expire, kPermanentFileTime)));
  }
  packet.Encode1(kNotByPet ? 1 : 0);
  packet.Encode1(kNotTopLayer ? 1 : 0);
  packet.Encode2(kDefaultFallingVy);
  packet.Encode1(kNoFadeIn ? 1 : 0);
  packet.Encode1(kNormalMakeType);
  packet.Encode4(kNoCollisionPickUp);
  packet.Encode1(ItemAuraGrade(drop));
  return packet;
}

OutPacket DropLeaveField(const game::field::ObjectId drop_id,
                         const game::field::DropLeaveType leave_type,
                         const uint32_t picker_id) {
  using game::field::DropLeaveType;
  OutPacket packet(opcode::Server::kDropLeaveField);
  packet.Encode1(static_cast<uint8_t>(leave_type));
  packet.Encode4(drop_id);
  switch (leave_type) {
    case DropLeaveType::kPickedUpByUser:
    case DropLeaveType::kPickedUpByMob:
      packet.Encode4(picker_id);
      break;
    case DropLeaveType::kPickedUpByPet:
      packet.Encode4(picker_id);
      packet.Encode4(kFirstPetIndex);
      break;
    case DropLeaveType::kExplode:
      packet.Encode2(kNoExplodeDelay);
      break;
    default:
      break;
  }
  return packet;
}

}  // namespace lonems::net::packets::drop_pool
