#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/skill/explorer/archer/archer.h"
#include "game/skill/resistance/wild_hunter/wild_hunter.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CUserRemote reads DrawBack's r, so n only marks the toggle on
constexpr int32_t kDrawBackOn = 1;

[[nodiscard]] int32_t LearnedValue(const user::User& user, const SkillId hyper,
                                   int32_t (wz::SkillLevelData::*value)()
                                       const) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(hyper));
  return learned.learned() ? (learned.data().*value)() : 0;
}

}  // namespace

// 33120043 / 44 / 45 add z, mhpR and w, which the client reads from the CTS
LONEMS_SKILL_HANDLER(SkillId::kWildHunter3FelineBerserk) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 4> entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kBeastFormDamageUp,
          data.z() + LearnedValue(user,
                                  SkillId::kWildHunter4FelineBerserkReinforce,
                                  &wz::SkillLevelData::z),
          skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSpeed, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kIndieBooster,
          data.indie_booster() -
              LearnedValue(user, SkillId::kWildHunter4FelineBerserkRapidAttack,
                           &wz::SkillLevelData::w),
          skill, level, now),
  };
  size_t count = 3;
  if (const int32_t max_hp_rate =
          LearnedValue(user, SkillId::kWildHunter4FelineBerserkVitality,
                       &wz::SkillLevelData::mhp_r);
      max_hp_rate > 0) {
    entries[count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kBeastFormMaxHP,
                               max_hp_rate, skill, level, now);
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

// A second cast or CP 230 turns it off
LONEMS_SKILL_HANDLER(SkillId::kWildHunter3Backstep) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry draw_back = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDrawBack, kDrawBackOn, skill, level, now);
  HoldUntilToggledOff(draw_back, now);
  user.SetTemporaryStat(std::span(&draw_back, 1));
}

LONEMS_SKILL_USE_GATE(SkillId::kWildHunter3HuntingAssistantUnit) {
  return CheckHuntingAreaCast(user, skill, request);
}

LONEMS_SKILL_HANDLER(SkillId::kWildHunter3HuntingAssistantUnit) {
  PlaceHuntingArea(user, skill, level, request);
}

}  // namespace lonems::game::skill
