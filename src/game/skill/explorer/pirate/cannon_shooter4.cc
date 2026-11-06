#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/cannon_shooter.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CUser::GetSummoned looks the two monkeys up by these ids, one each
constexpr auto kMonkeyMilitia = std::to_array<SkillId>({
    SkillId::kCannonShooter4MonkeyMilitia,
    SkillId::kUnknownCannonShooter4Skill11,
});

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4EpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4HeroWill) {
  CureMobDiseases(user);
}

// 5320043-45 are Militia's hypers: Double Down has none of the Corsair's
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4DoubleDown) {
  CastDoubleDown(user, skill, level);
}

// User::ApplyPartySkill copies the indie stats to the members in range
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4MegaMonkeyMagic) {
  ApplyMonkeyMagic(user, skill, level);
}

// get_stance_skill_id 0xC715B0: Stance n is x, its prop is Counter Crush's
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4PirateSpirit) {
  const stat::TemporaryStatEntry stance = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kStance, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&stance, 1));
}

// ApplyBuckShot reads x and y from the level BuckShot n names
LONEMS_SKILL_HANDLER(SkillId::kCannonShooter4Buckshot) {
  const stat::TemporaryStatEntry buckshot =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBuckShot, level, skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&buckshot, 1));
}

// One cast makes both monkeys, a recast replaces the pair
LONEMS_SUMMONED_CAST(SkillId::kCannonShooter4MonkeyMilitia) {
  summoned::SummonedCast cast;
  for (const SkillId monkey : kMonkeyMilitia) {
    std::ignore = user.RemoveSummoned(SkillIdValue(monkey),
                                      summoned::SummonedLeaveType::kDefault);
    cast.skill_ids[cast.count++] = SkillIdValue(monkey);
  }
  return cast;
}

// Skill.wz gives the monkeys a move action, but they stay where they were cast
LONEMS_SUMMONED_TYPE(SkillId::kCannonShooter4MonkeyMilitia,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kUnknownCannonShooter4Skill11,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

// Its text: stuns non-boss targets on prop for subTime s, the die attack too
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kCannonShooter4AnchorsAweigh,
                               SkillId::kCannonShooter4AnchorsAweigh) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = summoned.skill_id(),
      .expire =
          field::FieldClock::now() + std::chrono::seconds(skill.sub_time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

}  // namespace lonems::game::skill
