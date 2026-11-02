#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CTS 335 AdvancedQuiver n, which no client code reads
constexpr int32_t kAdvancedQuiverActive = 1;
// The 3120018 SkillValues slot, its failed rolls since the last success
constexpr size_t kArmorBreakMissesValue = 0;
// 0xD31FEA runs while ArmorPiercing extra 0 is nonzero
constexpr size_t kArmorPiercingActiveExtra = 0;
constexpr int32_t kArmorPiercingActive = 1;

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kBowMasterMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBowMasterEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kBowMasterHeroWill) { CureMobDiseases(user); }

LONEMS_SKILL_HANDLER(SkillId::kBowMasterSharpEyes) {
  ApplySharpEyes(user, skill, level, SkillId::kBowMasterSharpEyesPersist,
                 SkillId::kBowMasterSharpEyesGuardbreak,
                 SkillId::kBowMasterSharpEyesCriticalChance);
}

LONEMS_SKILL_HANDLER(SkillId::kBowMasterIllusionStep) {
  ApplyIllusionStep(user, skill, level);
}

// While it runs the quiver spends no arrow and keeps its mode
LONEMS_SKILL_HANDLER(SkillId::kBowMasterEnchantedQuiver1016) {
  stat::TemporaryStatEntry quiver = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kAdvancedQuiver, kAdvancedQuiverActive, skill,
      level, stat::TemporaryStatClock::now());
  quiver.caster_only = true;
  user.SetTemporaryStat(std::span(&quiver, 1));
}

// Its text: Weapon ATT indiePad, Stance x and boss damage y
LONEMS_SKILL_HANDLER(SkillId::kBowMasterConcentration) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBDR, data.y(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// The server keeps no mob HP recovery, so DebuffHealing is only shown
LONEMS_ATTACK_HANDLER(SkillId::kBowMasterBindingShot) {
  const field::FieldClock::time_point expire =
      field::FieldClock::now() + std::chrono::seconds(skill.time());
  const std::array stats = {
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kSpeed,
                                 .value = skill.s(),
                                 .reason = request.skill_id,
                                 .expire = expire},
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kDebuffHealing,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = expire},
  };
  SetHitMobStatus(user, result, stats, kSkillPropAlways, true);
}

LONEMS_ATTACK_HANDLER(SkillId::kBowMasterGrittyGust) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = skill.attack_count(),
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0});
}

// Its text: prop grows with each failed roll, up to w times. y ms of effect
LONEMS_SKILL_EVENT(SkillId::kBowMasterArmorBreak, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const field::Field* field = user.field();
  if (level <= 0 || result == nullptr || field == nullptr || user.dead() ||
      user.temporary_stats().GetReason(
          CharacterTemporaryStat::kArmorPiercing) == skill.skill_id() ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t misses = std::clamp<int64_t>(
      user.skill_values().Get(skill.skill_id(), kArmorBreakMissesValue), 0,
      data.w());
  if (!RollSkillProp(*field,
                     util::ClampToInt32(int64_t{data.prop()} * (misses + 1)))) {
    std::ignore = user.SetSkillValue(skill.skill_id(), kArmorBreakMissesValue,
                                     std::min<int64_t>(misses + 1, data.w()));
    return;
  }
  user.ClearSkillValues(skill.skill_id());
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry piercing =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kArmorPiercing,
                             kArmorPiercingActive, skill, level, now);
  piercing.duration_ms = data.y();
  piercing.expire = now + std::chrono::milliseconds(data.y());
  piercing.extra[kArmorPiercingActiveExtra] = kArmorPiercingActive;
  piercing.caster_only = true;
  user.SetTemporaryStat(std::span(&piercing, 1));
}

}  // namespace lonems::game::skill
