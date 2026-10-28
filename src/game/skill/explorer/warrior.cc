#include <span>

#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// The x% hit reduction near the attacker is passive, CUserLocal::SetDamaged
LONEMS_SKILL_HANDLER(SkillId::kSwordmanIronBody) {
  const stat::TemporaryStatEntry pdd =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePDD,
                             skill.GetLevelData(level).indie_pdd(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&pdd, 1));
}

// DoActiveSkill_BoundJump 0x1548520 jumps on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kSwordmanWarLeap) {}

}  // namespace lonems::game::skill
