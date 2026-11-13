#include <array>

#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kMechanic4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic4HeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kMechanic4DoubleDown) {
  CastDoubleDown(user, skill, level);
}

// CanReceivePartySkill keeps the party copy to Resistance members
LONEMS_SKILL_HANDLER(SkillId::kMechanic4ForLiberty) {
  ApplyEpicAdventure(user, skill, level);
}

// DoActiveSkill_ForceAtomCreate 0x15468D0 reads BombTime for 35121055's rect
LONEMS_SKILL_HANDLER(SkillId::kMechanic4FullSpread) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kBombTime,
                             skill.GetLevelData(level).x(), skill, level, now)};
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
