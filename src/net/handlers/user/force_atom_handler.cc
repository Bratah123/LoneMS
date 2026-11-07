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
    SkillId::kUnknownDAvenger4Skill1014,
};

}  // namespace

// CForceAtomMan::Update 0x8AF140: u32 count, u32 skill, 13 bytes per atom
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
  }
  if (packet.failed()) {
    util::LogWarn("[ForceAtom] {} sent a short CP 293 of {} atoms",
                  client.character_id(), count);
    return;
  }
  client.OnForceAtomCollision(std::span(collisions).first(count),
                              std::chrono::steady_clock::now());
}

}  // namespace lonems::server
