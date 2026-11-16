#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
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
  user.SetTemporaryStat(std::span(&stance, 1));
}

}  // namespace

// Regen n is the HP User::HealRegen heals every kRegenHealInterval
LONEMS_SKILL_HANDLER(SkillId::kMichael0Recovery) {
  const stat::TemporaryStatEntry regen = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kRegen, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&regen, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kMichael0KnightWatch) {
  ApplyKnightsWatch(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCommonKnightWatch) {
  ApplyKnightsWatch(user, skill, level);
}

// get_modifed_level 0xD059C0 adds 40 levels for r 50001075, n is the attack %
LONEMS_SKILL_HANDLER(SkillId::kMichael0EmpressPrayer) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kMaxLevelBuff, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

}  // namespace lonems::game::skill
