#ifndef LONEMS_GAME_SKILL_EXPLORER_WIZARD_FIRE_POISON_H_
#define LONEMS_GAME_SKILL_EXPLORER_WIZARD_FIRE_POISON_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/archer.h"
#include "net/packet.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// The 2111003 SkillValues slot, the mean line of its last cast for the mist
inline constexpr size_t kPoisonMistLineDamageValue = 0;
// The 2121011 SkillValues slots: when it hit and the point of its target
inline constexpr size_t kFlameHazeTimeValue = 0;
inline constexpr size_t kFlameHazePointValue = 1;
inline constexpr size_t kFlameHazeHasPointValue = 2;
[[nodiscard]] int64_t PackSkillValuePoint(int16_t x, int16_t y);
[[nodiscard]] field::FieldPoint UnpackSkillValuePoint(int64_t packed);
// How far a mist may lie outside 2121003's rect and still erupt
inline constexpr int32_t kMystEruptionRectSlack = 100;
// How far a Megiddo Flame target may lie outside the 2121052 rect
inline constexpr int32_t kMegiddoFlameTargetSlack = 100;
inline constexpr combat::ForceAtomType kMegiddoFlameForceAtomType =
    combat::ForceAtomType::kMegiddoFlame;

// The line's dot every interval, with Burning Magic's x seconds added
[[nodiscard]] ArrowBurn MakeFirePoisonBurn(const user::User& user,
                                           int32_t skill_id,
                                           const wz::SkillLevelData& data,
                                           int32_t lines, int32_t dot_bonus,
                                           int32_t time_bonus);
// 2121003's x replaces the mist dot once learned, then the two mist hypers
[[nodiscard]] ArrowBurn MakePoisonMistBurn(const user::User& user,
                                           int32_t level);
[[nodiscard]] mob::BurnedInfo MakeLineBurn(
    uint32_t character_id, const ArrowBurn& burn, int64_t line_damage,
    std::chrono::steady_clock::time_point now);
// Each live damaged target passing the prop roll: the burn, then the stats
void BurnHitMobsOnProp(const user::User& user,
                       const combat::AttackResult& result,
                       const ArrowBurn& burn,
                       std::span<const mob::MobTemporaryStatEntry> stats,
                       int32_t prop, bool stats_on_bosses);

// 2121003's y: the mists one user keeps, and the most one eruption takes
[[nodiscard]] int32_t GetMaxOwnPoisonMists(const user::User& user);
[[nodiscard]] bool IsOwnPoisonMistIn(const field::AffectedArea& area,
                                     uint32_t owner_id,
                                     const field::AffectedAreaRect& rect);

// CP 146 from CUserLocal::TryDoingMagicAttack 0x14FAE10
struct CreateAreaDotRequest {
  int32_t skill_id = 0;
  // ATTACKINFO +20, the delay of the target that rolled Ignite
  uint32_t delay = 0;
  std::array<field::AffectedAreaRect, constants::kMaxIgniteRects> rects{};
  size_t rect_count = 0;

  [[nodiscard]] std::span<const field::AffectedAreaRect> rect_list() const {
    return std::span(rects).first(rect_count);
  }
  // False on a short packet, trailing bytes or more than kMaxIgniteRects
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// Ignite's firewalls after an accepted fire attack. Not exclusive, no reply
void OnUserCreateAreaDotRequest(user::User& user,
                                const CreateAreaDotRequest& request,
                                std::chrono::steady_clock::time_point now);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_EXPLORER_WIZARD_FIRE_POISON_H_
