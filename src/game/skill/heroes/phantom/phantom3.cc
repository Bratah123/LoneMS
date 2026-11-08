#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/constants/phantom_constants.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/heroes/phantom/phantom.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
constexpr int32_t kMillisPerSecond = 1000;
constexpr int32_t kRapierWit = SkillIdValue(SkillId::kPhantom3RapierWit1006);

// A learned hyper's x, 0 when it is not learned
[[nodiscard]] int32_t LearnedX(const user::User& user, const SkillId skill_id) {
  const stat::LearnedSkill learned =
      user.GetLearnedSkill(SkillIdValue(skill_id));
  return learned.learned() ? learned.data().x() : 0;
}

}  // namespace

// IsSetReviveOnce 0x40CAD0 reads n. Skill.wz gives no time: it waits for a KO
LONEMS_SKILL_HANDLER(SkillId::kPhantom3FinalFeint) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry revive = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kReviveOnce, level, skill, level, now);
  HoldUntilToggledOff(revive, now);
  user.SetTemporaryStat(std::span(&revive, 1));
}

// Its text: a KO revives with x% of max HP, invincible for y s
LONEMS_SKILL_EVENT(SkillId::kPhantom3FinalFeint, SkillEvent::kHit) {
  if (!event.hit.lethal || event.hit.prevented || level <= 0 ||
      user.temporary_stats().GetReason(CharacterTemporaryStat::kReviveOnce) !=
          skill.skill_id()) {
    return;
  }
  event.hit.prevented = true;
  const wz::SkillLevelData data = skill.GetLevelData(level);
  user.ResetTemporaryStat(skill.skill_id());
  const int64_t max_hp = user.basic_stat().mhp;
  const auto hp =
      static_cast<int32_t>(std::max<int64_t>(max_hp * data.x() / kPercent, 1));
  user.IncHp(hp - user.character_data().character_stat().hp);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now);
  guard.duration_ms = data.y() * kMillisPerSecond;
  guard.expire = now + std::chrono::milliseconds(guard.duration_ms);
  user.SetTemporaryStat(std::span(&guard, 1));
  util::LogInfo("[Skill] {} Final Feint saved a lethal hit of {}",
                user.character_id(), event.hit.damage);
}

// Its text: x elemental and y abnormal resistance, raised by 24120049
LONEMS_SKILL_HANDLER(SkillId::kPhantom3BadLuckWard) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t resistance =
      LearnedX(user, SkillId::kPhantom4BadLuckWardImmunityEnhance);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kIndieMHPR,
          data.indie_mhp_r() +
              LearnedX(user, SkillId::kPhantom4BadLuckWardHyperHealth),
          skill, level, now),
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kIndieMMPR,
          data.indie_mmp_r() +
              LearnedX(user, SkillId::kPhantom4BadLuckWardHyperMana),
          skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR,
                             data.x() + resistance, skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR,
                             data.y() + resistance, skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kPhantom3ClairDeLune) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieACC,
                             data.indie_acc(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_ATTACK_HANDLER(SkillId::kPhantom3RapierWit1006) {
  combat::OpenAddAttack(user, kRapierWit, request.skill_id,
                        constants::kPhantomAddAttackWindow);
}

LONEMS_ATTACK_GATE(SkillId::kPhantom3RapierWit1008) {
  return combat::TakeAddAttack(user, kRapierWit, request.skill_id, now);
}

}  // namespace lonems::game::skill
