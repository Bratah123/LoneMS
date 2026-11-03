#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// Effect.wz CharacterEff forceAtom/12 has one atom child, 1 (mesoExplosion)
constexpr int32_t kMesoExplosionInc = 1;
// forceAtom/12/info firstImpact and secondImpact, each 3 to 5
constexpr int32_t kMesoExplosionImpactMin = 3;
constexpr int32_t kMesoExplosionImpactMax = 5;
// FORCE_ATOM_INFO nAngle, nStartDelay and ptStart, which no trace saw set
constexpr int32_t kUnknownMesoExplosionAngle = 0;
constexpr int32_t kUnknownMesoExplosionStartDelay = 0;
constexpr int32_t kUnknownMesoExplosionStartX = 0;
constexpr int32_t kUnknownMesoExplosionStartY = 0;
// CForceAtom+228, the hits one meso may land
constexpr int32_t kMesoExplosionMaxHitCount = 1;

[[nodiscard]] int32_t LearnedValue(const user::User& user, const SkillId skill,
                                   int32_t (wz::SkillLevelData::*value)()
                                       const) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(skill));
  return learned.learned() ? (learned.data().*value)() : 0;
}

[[nodiscard]] field::AffectedAreaRect MakeRangeBox(const user::User& user,
                                                   const int32_t range) {
  return field::AffectedAreaRect{.left = user.position().x - range,
                                 .top = user.position().y - range,
                                 .right = user.position().x + range,
                                 .bottom = user.position().y + range};
}

// Up to out.size() live mobs in the box, nearest the user first
[[nodiscard]] size_t FindNearestMobs(const user::User& user,
                                     const field::Field& field,
                                     const field::AffectedAreaRect& box,
                                     const std::span<uint32_t> out) {
  std::array<int64_t, combat::kMaxAttackTargets> distances{};
  const size_t limit = std::min(out.size(), distances.size());
  size_t count = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (limit == 0) {
      break;
    }
    if (mob.dead() ||
        !box.Contains(field::FieldPoint{.x = mob.x(), .y = mob.y()})) {
      continue;
    }
    const int64_t dx = int64_t{mob.x()} - user.position().x;
    const int64_t dy = int64_t{mob.y()} - user.position().y;
    const int64_t distance = (dx * dx) + (dy * dy);
    size_t index = 0;
    while (index < count && distances[index] <= distance) {
      ++index;
    }
    if (index == limit) {
      continue;
    }
    for (size_t move = std::min(count, limit - 1); move > index; --move) {
      distances[move] = distances[move - 1];
      out[move] = out[move - 1];
    }
    distances[index] = distance;
    out[index] = mob.object_id();
    count = std::min(count + 1, limit);
  }
  return count;
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kThiefMasterShadowPartner) {
  ApplyShadowPartner(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kThiefMasterVenom, SkillEvent::kAttackResolved) {
  ApplyVenom(user, skill, level, SkillId::kShadowerToxicVenom,
             event.attack_resolved);
}

LONEMS_SKILL_EVENT(SkillId::kThiefMasterDarkFlare,
                   SkillEvent::kSummonedAllyHit) {
  ReflectAllyHit(user, skill.GetLevelData(level), event.summoned_ally_hit);
}

// DoActiveSkill 0x154E914 sends a cast while PickPocket n is set as CP 230
LONEMS_SKILL_HANDLER(SkillId::kThiefMasterPickpocket) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry pocket =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kPickPocket,
                             skill.GetLevelData(level).x(), skill, level, now);
  HoldUntilToggledOff(pocket, now);
  user.SetTemporaryStat(std::span(&pocket, 1));
}

// Its text: hit mobs drop mesos on prop, Meso Mastery u and 4220045 add
LONEMS_SKILL_EVENT(SkillId::kThiefMasterPickpocket,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  if (level <= 0 || field == nullptr || field->rng() == nullptr ||
      attack.result == nullptr ||
      combat::IsServerForceAtomSkill(attack.skill_id) ||
      user.temporary_stats().GetReason(CharacterTemporaryStat::kPickPocket) !=
          skill.skill_id()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t prop = std::min<int32_t>(
      data.prop() +
          LearnedValue(user, SkillId::kThiefMasterMesoMastery,
                       &wz::SkillLevelData::u) +
          LearnedValue(user, SkillId::kShadowerMesoExplosionEnhance,
                       &wz::SkillLevelData::prop),
      kSkillPropAlways);
  util::Rng& rng = *field->rng();
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, prop)) {
      continue;
    }
    const int64_t base =
        int64_t{mob->mob_template().level()} * data.x() / kPercent;
    const int64_t meso = base *
                         rng.NextInt(constants::kPickpocketMesoMinRate,
                                     constants::kPickpocketMesoMaxRate) /
                         kPercent;
    std::ignore = field->DropMesoFromMob(
        user, target.mob_id,
        static_cast<int32_t>(
            std::clamp<int64_t>(meso, 1, std::numeric_limits<int32_t>::max())),
        now);
  }
}

// CUserLocal::DoActiveSkill_MesoExplosion 0x15478F0: LP 411 per meso, no mobs
LONEMS_SKILL_HANDLER(SkillId::kThiefMasterMesoExplosion) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const field::AffectedAreaRect box = MakeRangeBox(user, data.range());
  std::array<uint32_t, combat::kMaxAttackTargets> targets{};
  const size_t target_count = FindNearestMobs(
      user, *field, box,
      std::span(targets).first(std::min(
          static_cast<size_t>(std::max(data.mob_count(), 1)), targets.size())));
  if (target_count == 0) {
    util::LogDebug("[Skill] {} Meso Explosion found no mob",
                   user.character_id());
    return;
  }
  const int32_t limit =
      data.bullet_count() + LearnedValue(user,
                                         SkillId::kShadowerMesoExplosionEnhance,
                                         &wz::SkillLevelData::bullet_count);
  const size_t taken =
      field->TakeMesoDrops(user, box, static_cast<size_t>(std::max(limit, 0)),
                           field::FieldClock::now());
  util::Rng& rng = *field->rng();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  for (size_t index = 0; index < taken; ++index) {
    const combat::ForceAtomInfo atom{
        .key = 0,
        .inc = kMesoExplosionInc,
        .first_impact =
            rng.NextInt(kMesoExplosionImpactMin, kMesoExplosionImpactMax),
        .second_impact =
            rng.NextInt(kMesoExplosionImpactMin, kMesoExplosionImpactMax),
        .angle = kUnknownMesoExplosionAngle,
        .start_delay = kUnknownMesoExplosionStartDelay,
        .start_x = kUnknownMesoExplosionStartX,
        .start_y = kUnknownMesoExplosionStartY,
        .create_time = 0,
        .max_hit_count = kMesoExplosionMaxHitCount};
    user.IssueForceAtom(SkillIdValue(SkillId::kUnknownThiefMasterSkill14),
                        combat::ForceAtomType::kMesoExplosion,
                        targets[index % target_count], atom, now);
  }
}

// Its text: pushes x of the mesos in the attack along it, pets skip them
LONEMS_ATTACK_HANDLER(SkillId::kThiefMasterPhaseDash) {
  field::Field* field = user.field();
  if (field == nullptr || skill.x() <= 0) {
    return;
  }
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      skill, field::FieldPoint{.x = user.position().x, .y = user.position().y},
      request.left);
  if (!rect) {
    return;
  }
  std::ignore =
      field->PushMesoDrops(user, *rect, static_cast<size_t>(skill.x()),
                           request.left ? -constants::kPhaseDashPushDistance
                                        : constants::kPhaseDashPushDistance,
                           field::FieldClock::now());
}

}  // namespace lonems::game::skill
