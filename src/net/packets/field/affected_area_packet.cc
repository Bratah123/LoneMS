#include "net/packets/field/affected_area_packet.h"

#include <cstdint>
#include <utility>

#include "game/field/pool/affected_area_pool.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::affected_area {

namespace {

// 0x4C6990 u16 -> AFFECTEDAREA+0x14, the start in 100 ms steps, 0 is now
constexpr uint16_t kAffectedAreaStartNow = 0;
// 0x4C6990 u32 -> AFFECTEDAREA+0x48, 8 makes the client send CP 304 / 305
constexpr uint32_t kUnknownAffectedAreaElemAttr = 0;
// 0x4C6990 u32 -> AFFECTEDAREA+0xB4
constexpr uint32_t kUnknownAffectedAreaElemAttrCopy = 0;
// 0x4C6990 u32 -> AFFECTEDAREA+0x70
constexpr uint32_t kUnknownAffectedAreaForce = 0;
// 0x4C6990 u32 -> AFFECTEDAREA+0x74, then its u8 flag -> +0x78
constexpr uint32_t kUnknownAffectedAreaOption = 0;
// 0x4C6990 u32 -> CAffectedAreaPool::MakeAffectedAreaLayer 0x4C16E0 arg 3
constexpr uint32_t kUnknownAffectedAreaSetupArg = 0;
// 0x4C6990 last u32, read and dropped
constexpr uint32_t kUnknownAffectedAreaTrailer = 0;

// OnAffectedAreaRemoved 0x4C5510 reads the explode u8 only for this skill
constexpr int32_t kPoisonMistSkill =
    game::skill::SkillIdValue(game::skill::SkillId::kMageFirePoisonPoisonMist);

}  // namespace

OutPacket AffectedAreaCreated(const game::field::AffectedArea& area) {
  OutPacket packet(opcode::Server::kAffectedAreaCreated);
  packet.Encode4(area.id);
  packet.Encode1(std::to_underlying(area.type));
  packet.Encode4(area.owner_id);
  packet.Encode4(static_cast<uint32_t>(area.skill_id));
  packet.Encode1(area.level);
  packet.Encode2(kAffectedAreaStartNow);
  packet.Encode4(static_cast<uint32_t>(area.rect.left));
  packet.Encode4(static_cast<uint32_t>(area.rect.top));
  packet.Encode4(static_cast<uint32_t>(area.rect.right));
  packet.Encode4(static_cast<uint32_t>(area.rect.bottom));
  packet.Encode4(kUnknownAffectedAreaElemAttr);
  packet.Encode4(kUnknownAffectedAreaElemAttrCopy);
  packet.Encode2(static_cast<uint16_t>(area.x));
  packet.Encode2(static_cast<uint16_t>(area.y));
  packet.Encode4(kUnknownAffectedAreaForce);
  packet.Encode4(kUnknownAffectedAreaOption);
  packet.Encode1(kUnknownAffectedAreaOption != 0 ? 1 : 0);
  packet.Encode4(kUnknownAffectedAreaSetupArg);
  if (game::skill::IsDistortionFieldSkill(area.skill_id)) {
    packet.Encode1(area.flip ? 1 : 0);
  }
  packet.Encode4(kUnknownAffectedAreaTrailer);
  return packet;
}

OutPacket AffectedAreaRemoved(const game::field::AffectedArea& area,
                              const bool explode) {
  OutPacket packet(opcode::Server::kAffectedAreaRemoved);
  packet.Encode4(area.id);
  if (area.skill_id == kPoisonMistSkill) {
    packet.Encode1(explode ? 1 : 0);
  }
  return packet;
}

}  // namespace lonems::net::packets::affected_area
