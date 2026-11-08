#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::skill::SkillId;

// 0x8AF140: a batch of these skills adds fields to every entry
constexpr std::array kCollisionTailSkills = {
    SkillId::kUnknownNightWalkerSkill29,
};
// 0x8AF8B2: a 31221014 batch adds the u32 next target to every entry
constexpr int32_t kNextTargetSkill =
    game::skill::SkillIdValue(SkillId::kUnknownDAvenger4Skill1014);

}  // namespace

// CForceAtomMan::Update 0x8AF140: u32 count, u32 skill, 13 or 17 bytes each
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserForceAtomCollision) {
  const uint32_t count = packet.Decode4();
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  if (count > game::constants::kMaxForceAtomCollisions) {
    util::LogWarn("[ForceAtom] {} sent CP 293 with {} atoms",
                  client.character_id(), count);
    return;
  }
  if (std::ranges::contains(kCollisionTailSkills,
                            static_cast<SkillId>(skill_id))) {
    util::LogDebug("[ForceAtom] {} CP 293 of skill {} not decoded",
                   client.character_id(), skill_id);
    return;
  }
  std::array<game::combat::ForceAtomCollision,
             game::constants::kMaxForceAtomCollisions>
      collisions{};
  for (uint32_t index = 0; index < count; ++index) {
    game::combat::ForceAtomCollision& collision = collisions[index];
    collision.key = packet.Decode4();
    collision.expired = packet.Decode1() != 0;
    collision.target = packet.Decode4();
    collision.create_time = packet.Decode4();
    collision.next_target =
        skill_id == kNextTargetSkill ? packet.Decode4() : collision.target;
  }
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[ForceAtom] {} sent a CP 293 of {} atoms with {} bytes left",
                  client.character_id(), count, packet.remaining());
    return;
  }
  client.OnForceAtomCollision(std::span(collisions).first(count),
                              std::chrono::steady_clock::now());
}

}  // namespace lonems::server
