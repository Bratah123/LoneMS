#include <array>
#include <chrono>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"

namespace lonems::game::skill {

LONEMS_ATTACK_HANDLER(SkillId::kMercedes4StaggeringStrikes) {
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kSkillMobStatusActive,
                                        .reason = request.skill_id,
                                        .expire = {}};
  SetHitMobStatus(user, result, std::span(&stun, 1),
                  MobStatusRoll{.prop = skill.prop(),
                                .seconds = skill.time(),
                                .boss_prop = skill.hc_prop(),
                                .boss_seconds = skill.hc_time()});
}

LONEMS_ATTACK_HANDLER(SkillId::kMercedes4LightningEdge) {
  const mob::MobTemporaryStatEntry amplify{
      .stat = mob::MobStatFlag::kAddDamSkill,
      .value = skill.x(),
      .reason = SkillIdValue(SkillId::kMercedes4IshtarRing),
      .expire = {}};
  SetHitMobStatus(user, result, std::span(&amplify, 1),
                  MobStatusRoll{.boss_prop = kSkillPropAlways,
                                .boss_seconds = skill.time()});
}

LONEMS_ATTACK_HANDLER(SkillId::kMercedes4SpikesRoyale) {
  const auto value =
      -skill.y() + LearnedX(user, SkillId::kMercedes4SpikesRoyaleArmorbreak);
  const auto expire =
      field::FieldClock::now() + std::chrono::seconds(skill.time());
  const std::array entries = {
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kPDR,
                                 .value = value,
                                 .reason = request.skill_id,
                                 .expire = expire},
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kMDR,
                                 .value = value,
                                 .reason = request.skill_id,
                                 .expire = expire},
  };
  SetHitMobStatus(user, result, entries, kSkillPropAlways, true);
}

LONEMS_ATTACK_GATE(SkillId::kMercedes4SpikesRoyale) {
  if (user.buffs().temporary_stats().GetValue(
          stat::CharacterTemporaryStat::kFlying) != 0) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "Spikes Royale while flying"};
  }
  return combat::AttackGate{.result = combat::AttackGateResult::kAllow,
                            .reason = {}};
}

LONEMS_SKILL_BUFF(SkillId::kMercedes4AncientWarding,
                  {stat::CharacterTemporaryStat::kDamR, wz::SkillField::kDamR},
                  {stat::CharacterTemporaryStat::kEMHP, wz::SkillField::kEmhp})

LONEMS_SKILL_BUFF(SkillId::kMercedes4ElvishBlessing,
                  {stat::CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad},
                  {stat::CharacterTemporaryStat::kStance, wz::SkillField::kX})

LONEMS_SKILL_HANDLER(SkillId::kMercedes4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kMercedes4HeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kMercedes4HeroicMemories) {
  ApplyEpicAdventure(user, skill, level);
}

}  // namespace lonems::game::skill
