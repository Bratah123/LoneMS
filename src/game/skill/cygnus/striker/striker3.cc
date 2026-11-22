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
LONEMS_SKILL_BUFF(SkillId::kStriker3Seawall,
                  {stat::CharacterTemporaryStat::kAsrR, wz::SkillField::kAsrR},
                  {stat::CharacterTemporaryStat::kTerR, wz::SkillField::kTerR})

// Its text: damage taken -y percent, the cut SetDamaged 0x150D1D5 applies
LONEMS_SKILL_BUFF(SkillId::kStriker3Ironclad,
                  {stat::CharacterTemporaryStat::kIndieDamR,
                   wz::SkillField::kIndieDamR},
                  {stat::CharacterTemporaryStat::kDamageReduce,
                   wz::SkillField::kY})

}  // namespace lonems::game::skill
