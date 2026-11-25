#include <array>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/aran_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/heroes/aran/aran.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Skill.wz gives Combo Judgment no prop, so every hit target is frozen
constexpr int32_t kComboJudgmentFreezeProp = kSkillPropAlways;

}  // namespace

LONEMS_SKILL_BUFF(SkillId::kAran3Might,
                  {CharacterTemporaryStat::kEPAD, wz::SkillField::kEpad},
                  {CharacterTemporaryStat::kEPDD, wz::SkillField::kEpdd},
                  {CharacterTemporaryStat::kEMDD, wz::SkillField::kEmdd})

// The CP 229 paid the HP. LP 608 answers it and clears the exclusive request
LONEMS_SKILL_HANDLER(SkillId::kAran3ComboRecharge) {
  const bool combo_up =
      user.skills()
          .GetLearnedSkill(SkillIdValue(SkillId::kAran4ComboRechargeComboUp))
          .learned();
  const int32_t amount = skill.GetLevelData(level).y() *
                         (combo_up ? constants::kComboRechargeComboUpRate : 1);
  IncComboByComboRecharge(user, amount);
}

// UserSkills::ApplyPartySkill copies both indie stats to the members in range
LONEMS_SKILL_BUFF(SkillId::kAran3MahaBlessing,
                  {CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad},
                  {CharacterTemporaryStat::kIndieMAD,
                   wz::SkillField::kIndieMad})

// Its text: stuns normal monsters on prop for time
LONEMS_ATTACK_HANDLER(SkillId::kAran3RollingSpin6) {
  StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
}

LONEMS_ATTACK_HANDLER(SkillId::kAran3RollingSpin1014) {
  StunHitMobs(user, result, request.skill_id, skill.prop(), skill.time());
}

// Its text: freezes normal monsters and leaves frostbite on every target
LONEMS_ATTACK_HANDLER(SkillId::kAran3ComboJudgment) {
  const mob::MobTemporaryStatEntry freeze{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  BurnHitMobsOnProp(user, result,
                    SkillBurn{.skill_id = request.skill_id,
                              .lines = request.hit_count,
                              .dot = skill.dot(),
                              .interval_seconds = skill.dot_interval(),
                              .time_seconds = skill.dot_time(),
                              .max_super_pos = 0,
                              .keep_one_hp = false},
                    std::span(&freeze, 1), kComboJudgmentFreezeProp, false);
}

}  // namespace lonems::game::skill
