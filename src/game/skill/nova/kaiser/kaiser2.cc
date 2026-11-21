#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/nova/kaiser/kaiser.h"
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

// CreateStopForceAtomDummy 0x146E9F0 draws blades only with one angle each
constexpr std::array<int32_t, constants::kMaxStopForceAtomAngles>
    kFlyingSwordAngles{};

// The blades float until CP 406 throws them, so the cast sets no time
void CastFlyingSwords(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  stat::TemporaryStatEntry entry =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStopForceAtomInfo, level,
                             skill, level, stat::TemporaryStatClock::now());
  entry.duration_ms = 0;
  entry.expire = stat::TemporaryStatClock::time_point::max();
  const size_t blades =
      std::min(static_cast<size_t>(std::max(data.bullet_count(), 0)),
               constants::kMaxStopForceAtomAngles);
  stat::StopForceAtom atom;
  atom.idx = data.x();
  atom.count = static_cast<int32_t>(blades);
  atom.weapon_id = combat::WornWeaponItemId(user.character_data());
  std::ignore = atom.SetAngles(std::span(kFlyingSwordAngles).first(blades));
  user.SetStopForceAtom(entry, atom);
}

}  // namespace

// Skill.wz x and indiePad: the Booster steps and the attack it adds
LONEMS_SKILL_HANDLER(SkillId::kKaiser2BlazeOn) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBooster, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser2TempestBlades) {
  CastFlyingSwords(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser3TempestBladesTransfiguration) {
  CastFlyingSwords(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser4AdvancedTempestBlades) {
  CastFlyingSwords(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser4AdvancedTempestBladesTransfiguration) {
  CastFlyingSwords(user, skill, level);
}

// Its text: stuns normal monsters on prop for time
LONEMS_ATTACK_HANDLER(SkillId::kKaiser2PiercingBlaze) {
  StunKaiserTargets(user, result, request.skill_id, skill.time(), skill.prop());
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3PiercingBlaze) {
  StunKaiserTargets(user, result, request.skill_id, skill.time(), skill.prop());
}

}  // namespace lonems::game::skill
