#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

void ApplyKnightsWatch(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const stat::TemporaryStatEntry stance =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieStance,
                             skill.GetLevelData(level).indie_stance(), skill,
                             level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&stance, 1));
}

}  // namespace

// Regen n is the HP UserBuffs::HealRegen heals every kRegenHealInterval
LONEMS_SKILL_BUFF(SkillId::kMichael0Recovery,
                  {CharacterTemporaryStat::kRegen, wz::SkillField::kX})

LONEMS_SKILL_HANDLER(SkillId::kMichael0KnightWatch) {
  ApplyKnightsWatch(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCommonKnightWatch) {
  ApplyKnightsWatch(user, skill, level);
}

// get_modifed_level 0xD059C0 adds 40 levels for r 50001075, n is the attack %
LONEMS_SKILL_BUFF(SkillId::kMichael0EmpressPrayer,
                  {CharacterTemporaryStat::kMaxLevelBuff, wz::SkillField::kX})

}  // namespace lonems::game::skill
