#include <array>
#include <chrono>
#include <cstddef>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/magician.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

using stat::CharacterTemporaryStat;

// Its text: a prop roll stuns a normal target for time s
LONEMS_ATTACK_HANDLER(SkillId::kEvan5MagicFlare) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

LONEMS_SKILL_HANDLER(SkillId::kEvan5MagicShield) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 3> entries{};
  size_t count = 0;
  entries[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kMagicShield, data.x(), skill, level, now);
  if (data.pdd() != 0) {
    entries[count++] = MakeSkillTemporaryStat(CharacterTemporaryStat::kPDD,
                                              data.pdd(), skill, level, now);
  }
  if (data.mdd() != 0) {
    entries[count++] = MakeSkillTemporaryStat(CharacterTemporaryStat::kMDD,
                                              data.mdd(), skill, level, now);
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

LONEMS_SKILL_HANDLER(SkillId::kEvan5ElementalDecrease) {
  ApplyElementalDecrease(user, skill, level);
}

}  // namespace lonems::game::skill
