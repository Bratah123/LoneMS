#ifndef LONEMS_GAME_SKILL_SENGOKU_KANNA_KANNA_COMBAT_H_
#define LONEMS_GAME_SKILL_SENGOKU_KANNA_KANNA_COMBAT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/combat/combat.h"
#include "game/skill/skill_event.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// CUserLocal::OnSoulBombAttack 0x1544910 stops at 42100007's mobCount 4
inline constexpr size_t kMaxSoulBombPoints = 4;

// The LP 734 the server sent and the CP 107 it allows, in 42100007's values
struct SoulBombTicket {
  // Steady clock milliseconds, 0 once every CP 107 was taken
  int64_t expires_millis = 0;
  std::chrono::milliseconds delay{0};
  // The LP 734s sent whose CP 107 has not come yet. Points are the newest
  uint32_t pending = 0;
  std::array<combat::AttackPoint, kMaxSoulBombPoints> points{};
  size_t count = 0;

  [[nodiscard]] std::span<const combat::AttackPoint> point_list() const {
    return std::span(points).first(count);
  }
};

// Empty when no LP 734 was sent
[[nodiscard]] SoulBombTicket GetSoulBombTicket(const SkillValues& values);

// TryDoingMagicAttack 0x150128A reads only r. n adds to 42001006 (0xD33B90)
inline constexpr int32_t kShikigamiBuffNoDamageR = 0;

// 42001000 and the 42001005 / 42001006 hits its addAttack chain sends
[[nodiscard]] bool IsShikigamiHauntingSkill(int32_t skill_id);
// The Shikigami buff the user holds is this skill (NightLordMark r)
[[nodiscard]] bool HoldsShikigamiBuff(const user::User& user, int32_t skill_id);
// Burning / Frozen / Mighty Shikigami: NightLordMark with r the skill
void CastShikigamiBuff(user::User& user, const wz::SkillEntry& skill,
                       int32_t level, int32_t value);
// The accepted Shikigami Haunting attack of a held buff, else null
[[nodiscard]] const combat::AttackResult* GetShikigamiBuffAttack(
    const user::User& user, int32_t skill_id,
    const SkillEventData::AttackResolved& resolved);

// Foxfire: get_mob_damage_by_powerguard 0xCE03F0's x percent reflect
void ReflectFoxfire(user::User& user, const wz::SkillEntry& skill,
                    int32_t level, const SkillEventData::MobHitReflected& hit);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_SENGOKU_KANNA_KANNA_COMBAT_H_
