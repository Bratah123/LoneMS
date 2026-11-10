#include <array>

#include "game/combat/attack_handler.h"
#include "game/skill/cygnus/striker/striker.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

LONEMS_ATTACK_GATE(SkillId::kStriker3Gale) {
  return CheckLightningSpendGate(user, skill);
}

LONEMS_SKILL_COOLTIME(SkillId::kStriker3Gale) {
  return GetLightningSpendCooltime(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kStriker3Gale) {
  SpendLightningStacksIntoDamage(user, request, skill);
}

// UpdateRepeatSkillEffect 0x14611BC draws it while AsrR r is 15111023
LONEMS_SKILL_HANDLER(SkillId::kStriker3Seawall) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kAsrR, data.asr_r(),
                             skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kTerR, data.ter_r(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: damage taken -y percent, the cut SetDamaged 0x150D1D5 applies
LONEMS_SKILL_HANDLER(SkillId::kStriker3Ironclad) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kDamageReduce,
                             data.y(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
