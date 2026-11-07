#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/wild_hunter/wild_hunter.h"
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

}  // namespace

// SharpEyes n packs the rate over the critical damage, as the archers send it
LONEMS_SKILL_HANDLER(SkillId::kWildHunter4SharpEyes) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatEntry eyes =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSharpEyes,
                             (data.x() << combat::kCriticalPackRateShift) |
                                 (data.y() & combat::kCriticalPackMaxMask),
                             skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&eyes, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kWildHunter4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kWildHunter4HeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kWildHunter4ExtendedMagazine) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieAllStat,
                             data.indie_all_stat(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// The party copy goes only to the Resistance (CanReceivePartySkill)
LONEMS_SKILL_HANDLER(SkillId::kWildHunter4ForLiberty) {
  ApplyEpicAdventure(user, skill, level);
}

// FinalAttackProp has no client reader: PlanFinalAttack adds its n to the roll
LONEMS_SKILL_HANDLER(SkillId::kWildHunter4SilentRampage) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kFinalAttackProp, data.x(),
                             skill, level, now),
  };
  entries[1].caster_only = true;
  user.SetTemporaryStat(entries);
}

LONEMS_ATTACK_HANDLER(SkillId::kWildHunter4ExplodingArrows1155) {
  ShareRampageCooltime(user, request.skill_id);
}

LONEMS_SKILL_USE_GATE(SkillId::kWildHunter4DrillSalvo) {
  return CheckHuntingAreaCast(user, skill, request);
}

LONEMS_SKILL_HANDLER(SkillId::kWildHunter4DrillSalvo) {
  PlaceHuntingArea(user, skill, level, request);
}

}  // namespace lonems::game::skill
