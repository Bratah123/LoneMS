#include <array>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_force_atom.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::skill::SkillId;

// 0x8AF8B2: a 31221014 batch adds the u32 next target to every entry
constexpr int32_t kNextTargetSkill =
    game::skill::SkillIdValue(SkillId::kUnknownDAvenger4Skill1014);
// 0x8AFBCE: a live entry of a 14000029 batch adds next target, x and y
constexpr int32_t kBatBounceSkill =
    game::skill::SkillIdValue(SkillId::kUnknownNightWalkerSkill29);

}  // namespace

// CForceAtomMan::Update 0x8AF140: u32 count, u32 skill, 13, 17 or 25 bytes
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
    if (skill_id == kBatBounceSkill && !collision.expired) {
      collision.next_target = packet.Decode4();
      collision.point_x = static_cast<int32_t>(packet.Decode4());
      collision.point_y = static_cast<int32_t>(packet.Decode4());
    }
  }
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[ForceAtom] {} sent a CP 293 of {} atoms with {} bytes left",
                  client.character_id(), count, packet.remaining());
    return;
  }
  client.force_atom().OnForceAtomCollision(std::span(collisions).first(count),
                                           std::chrono::steady_clock::now());
}

}  // namespace lonems::server
