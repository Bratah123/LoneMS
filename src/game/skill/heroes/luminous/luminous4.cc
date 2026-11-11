#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/wizard_thunder_cold.h"
#include "game/skill/heroes/luminous/luminous.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"

namespace lonems::game::skill {

namespace {

// DecodeForLocal 0x446BB0 reads StackBuff's icon count after the stat blocks
constexpr size_t kDarkCrescendoStackExtra = 0;
// sub_D03B50 draws StackBuff's extra count, starting with the first stack
constexpr int32_t kDarkCrescendoInitialStacks = 1;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kLuminous4DarkCrescendo) {
  stat::TemporaryStatEntry crescendo = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kStackBuff,
      kDarkCrescendoInitialStacks * skill.GetLevelData(level).dam_r(), skill,
      level, stat::TemporaryStatClock::now());
  crescendo.extra[kDarkCrescendoStackExtra] = kDarkCrescendoInitialStacks;
  user.SetTemporaryStat(std::span(&crescendo, 1));
}

LONEMS_SKILL_EVENT(SkillId::kLuminous4DarkCrescendo,
                   SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const field::Field* field = user.field();
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(stat::CharacterTemporaryStat::kStackBuff);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (result == nullptr || field == nullptr || held == nullptr ||
      held->reason != skill.skill_id() ||
      held->extra[kDarkCrescendoStackExtra] >= data.x() ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           }) ||
      !RollSkillProp(*field, data.prop())) {
    return;
  }
  stat::TemporaryStatEntry crescendo = *held;
  ++crescendo.extra[kDarkCrescendoStackExtra];
  crescendo.value = crescendo.extra[kDarkCrescendoStackExtra] * data.dam_r();
  user.SetTemporaryStat(std::span(&crescendo, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kLuminous4ArcanePitch) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIgnoreMobpdpR,
                             data.x(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kElementalReset,
                             data.y(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kLuminous4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kLuminous4HeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kLuminous4HeroicMemories) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kLuminous4Equalize) { CastEqualize(user); }

LONEMS_ATTACK_HANDLER(SkillId::kLuminous4Armageddon) {
  const mob::MobTemporaryStatEntry freeze{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(
      user, result, std::span(&freeze, 1),
      MobStatusRoll{.prop = skill.prop(),
                    .seconds = skill.time(),
                    .boss_prop = skill.prop(),
                    .boss_seconds = skill.time() / kBossFreezeDivisor});
}

LONEMS_SKILL_COOLTIME(SkillId::kLuminous4MorningStar1201) {
  return LuminousAttackCooltime(user, skill, level);
}

LONEMS_SKILL_COOLTIME(SkillId::kLuminous4Ender) {
  return LuminousAttackCooltime(user, skill, level);
}

}  // namespace lonems::game::skill
