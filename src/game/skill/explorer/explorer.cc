#include "game/skill/explorer/explorer.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

#include "game/mob/mob_skill.h"
#include "game/skill/skill.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

void ApplyMapleWarrior(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const stat::TemporaryStatEntry warrior = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kBasicStatUp, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&warrior, 1));
}

void ApplyEpicAdventure(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMaxDamageOver,
                             data.indie_max_damage_over(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

void CureMobDiseases(user::User& user) {
  while (true) {
    const auto entries = user.temporary_stats().entries();
    const auto disease = std::ranges::find_if(entries, mob::IsMobDiseaseEntry);
    if (disease == entries.end()) {
      return;
    }
    user.ResetTemporaryStat(disease->reason);
  }
}

}  // namespace lonems::game::skill
