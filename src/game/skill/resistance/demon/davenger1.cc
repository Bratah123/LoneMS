#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/skill/resistance/demon/davenger.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

// DoActiveSkill 0x154C7F1 refuses below the cap and sends nothing
LONEMS_SKILL_USE_GATE(SkillId::kDAvengerOverloadRelease) {
  if (GetOverload(user) < GetOverloadCap(user)) {
    return std::string_view("Overload below its cap");
  }
  return std::nullopt;
}

// Its text: max HP up, x% of it restored, Overload back to 0
LONEMS_SKILL_HANDLER(SkillId::kDAvengerOverloadRelease) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry max_hp = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kIndieMHPR, data.indie_mhp_r(), skill,
      level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&max_hp, 1));
  SetOverload(user, 0);
  user.skills().ClearSkillValues(SkillIdValue(SkillId::kDSlayerJrExceed));
  const int64_t heal =
      int64_t{user.stat().basic_stat().mhp} * data.x() / util::kPercent;
  if (heal > 0 && !user.dead()) {
    user.stat().IncHp(static_cast<int32_t>(heal));
  }
}

}  // namespace lonems::game::skill
