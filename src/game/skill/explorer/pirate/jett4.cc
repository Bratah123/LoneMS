#include <array>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/jett_constants.h"
#include "game/item/body_part.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// The deadline of the 5721065 a hitting Starforce Salvo shot armed
constexpr size_t kStrikeforceDeadlineValue = 0;
constexpr int64_t kNoStrikeforceShowdown = 0;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kJett4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kJett4EpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kJett4HeroWill) { CureMobDiseases(user); }

// The Whaler's Potion body: indieMhpR x, asrR y, terR v, damageReduce w
LONEMS_SKILL_HANDLER(SkillId::kJett4BionicMaximizer) {
  SetWhalerPotion(user, skill, level);
}

// get_stance_skill_id 0xC715B0 gives job 572 this id. Its bdR is passive
LONEMS_SKILL_HANDLER(SkillId::kJett4HighGravity) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieAllStat,
                             data.indie_all_stat(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieCr,
                             data.indie_cr(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kStance, data.prop(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Singularity Shock's final attack, after LP 672, carries Starline Two's stun
LONEMS_ATTACK_HANDLER(SkillId::kUnknownJett4Skill1055) {
  StunHitMobsOnHcProp(user, result, request.skill_id, skill);
}

// TryDoingShootAttack 0x14FA7AE arms 5721065 after a hitting gun shot
LONEMS_ATTACK_HANDLER(SkillId::kJett4StarforceSalvo) {
  const int32_t showdown = SkillIdValue(SkillId::kJett4StrikeforceShowdown);
  if (std::ranges::none_of(result.target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           }) ||
      GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) !=
          item::WeaponType::kGun ||
      !user.GetLearnedSkill(showdown).learned()) {
    return;
  }
  std::ignore = user.SetSkillValue(
      showdown, kStrikeforceDeadlineValue,
      util::NowSteadyMillis() + constants::kStrikeforceShowdownWindow.count());
}

// TryDoingDelayedSkill 0x1545AE0 fires it, no cost check, once per armed shot
LONEMS_ATTACK_GATE(SkillId::kJett4StrikeforceShowdown) {
  const int64_t deadline =
      user.skill_values().Get(request.skill_id, kStrikeforceDeadlineValue);
  if (deadline == kNoStrikeforceShowdown ||
      util::SteadyMillis(now) > deadline) {
    return combat::AttackGate{
        .result = combat::AttackGateResult::kRefuse,
        .reason = "no hitting Starforce Salvo shot armed it"};
  }
  std::ignore = user.SetSkillValue(request.skill_id, kStrikeforceDeadlineValue,
                                   kNoStrikeforceShowdown);
  return combat::AttackGate{.result = combat::AttackGateResult::kAllowFree,
                            .reason = {}};
}

}  // namespace lonems::game::skill
