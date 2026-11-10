#include "game/skill/cygnus/wind_breaker/wind_breaker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// FORCE_ATOM_INFO nInc: Effect.wz forceAtom/7 atom 1 is triflingWhim
constexpr int32_t kTriflingWhimNormalInc = 1;
// FORCE_ATOM_INFO nInc: Effect.wz forceAtom/7 atom 2 is triflingWhim2
constexpr int32_t kTriflingWhimEnhancedInc = 2;
// FORCE_ATOM_INFO nInc: Effect.wz forceAtom/8 atom 1 is stormBringer
constexpr int32_t kStormBringerInc = 1;
// Effect.wz CharacterEff.img/forceAtom/7 and 8 info firstImpact range
constexpr int32_t kWindAtomFirstImpactMin = 35;
constexpr int32_t kWindAtomFirstImpactMax = 36;
// Effect.wz CharacterEff.img/forceAtom/7 and 8 info secondImpact range
constexpr int32_t kWindAtomSecondImpactMin = 5;
constexpr int32_t kWindAtomSecondImpactMax = 6;
// FORCE_ATOM_INFO nAngle in degrees, a Trifling Wind leaves to either side
constexpr int32_t kTriflingWhimAngleLeft = 0;
constexpr int32_t kTriflingWhimAngleRight = 180;
// FORCE_ATOM_INFO nAngle in degrees of a Storm Bringer atom
constexpr int32_t kStormBringerAngle = 270;
// FORCE_ATOM_INFO ptStart of a Storm Bringer atom, y at random
constexpr int32_t kStormBringerStartX = 35;
constexpr int32_t kStormBringerStartYMin = -100;
constexpr int32_t kStormBringerStartYMax = 49;
// FORCE_ATOM_INFO nStartDelay and Trifling Wind's ptStart, no trace saw set
constexpr int32_t kUnknownWindAtomStartDelay = 0;
constexpr int32_t kUnknownTriflingWhimStartX = 0;
constexpr int32_t kUnknownTriflingWhimStartY = 0;
// CForceAtom+228, the hits one atom may land
constexpr int32_t kWindAtomMaxHitCount = 1;
// Above every tier's x, which ends at 5 atoms an attack
constexpr size_t kMaxTriflingWhimAtoms = 8;
// One atom a mob an attack, until Double Chance's x raises it
constexpr int32_t kTriflingWhimAtomsPerMob = 1;

struct TriflingWhimTarget {
  uint32_t mob_id = 0;
  int32_t atoms = 0;
};

struct TriflingWhimBatch {
  std::array<uint32_t, kMaxTriflingWhimAtoms> targets{};
  std::array<combat::ForceAtomInfo, kMaxTriflingWhimAtoms> atoms{};
  size_t count = 0;
};

// An attack of the user's own that hit, and no atom or splash of the class
[[nodiscard]] bool IsWindAtomSource(
    const user::User& user, const int32_t level,
    const SkillEventData::AttackResolved& attack) {
  const field::Field* field = user.field();
  return level > 0 && attack.result != nullptr && !user.dead() &&
         field != nullptr && field->rng() != nullptr &&
         std::ranges::none_of(kNoAtomSkills,
                              [&attack](const SkillId skill) {
                                return SkillIdValue(skill) == attack.skill_id;
                              }) &&
         std::ranges::any_of(attack.result->target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

// The tier's row when no higher tier is learned
[[nodiscard]] const TriflingWindTier* FindHighestLearnedTier(
    const user::User& user, const wz::SkillEntry& tier) {
  for (const TriflingWindTier& row : kTriflingWindTiers) {
    if (SkillIdValue(row.passive) == tier.skill_id()) {
      return &row;
    }
    if (user.GetLearnedSkill(SkillIdValue(row.passive)).learned()) {
      return nullptr;
    }
  }
  return nullptr;
}

[[nodiscard]] size_t FindTriflingWhimTargets(
    const user::User& user, const field::Field& field,
    const wz::SkillLevelData& data,
    std::array<TriflingWhimTarget, combat::kMaxAttackTargets>& found) {
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, field::FieldPoint{.x = user.position().x, .y = user.position().y},
      IsFacingLeft(user));
  if (!rect) {
    return 0;
  }
  size_t count = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (count == found.size()) {
      break;
    }
    if (!mob.dead() &&
        rect->Contains(field::FieldPoint{.x = mob.x(), .y = mob.y()})) {
      found[count++] = TriflingWhimTarget{.mob_id = mob.object_id()};
    }
  }
  return count;
}

// A random mob that holds fewer atoms than the cap, or none
[[nodiscard]] TriflingWhimTarget* PickTriflingWhimTarget(
    util::Rng& rng, const std::span<TriflingWhimTarget> targets,
    const int32_t cap) {
  const auto open = [cap](const TriflingWhimTarget& target) {
    return target.atoms < cap;
  };
  const auto count = static_cast<int32_t>(std::ranges::count_if(targets, open));
  if (count == 0) {
    return nullptr;
  }
  int32_t skip = rng.NextInt(0, count - 1);
  for (TriflingWhimTarget& target : targets) {
    if (open(target) && skip-- == 0) {
      return &target;
    }
  }
  return nullptr;
}

[[nodiscard]] combat::ForceAtomInfo MakeTriflingWhimAtom(util::Rng& rng,
                                                         const int32_t inc) {
  return combat::ForceAtomInfo{
      .key = 0,
      .inc = inc,
      .first_impact =
          rng.NextInt(kWindAtomFirstImpactMin, kWindAtomFirstImpactMax),
      .second_impact =
          rng.NextInt(kWindAtomSecondImpactMin, kWindAtomSecondImpactMax),
      .angle = rng.NextInt(0, 1) == 0 ? kTriflingWhimAngleLeft
                                      : kTriflingWhimAngleRight,
      .start_delay = kUnknownWindAtomStartDelay,
      .start_x = kUnknownTriflingWhimStartX,
      .start_y = kUnknownTriflingWhimStartY,
      .create_time = 0,
      .max_hit_count = kWindAtomMaxHitCount};
}

[[nodiscard]] combat::ForceAtomInfo MakeStormBringerAtom(util::Rng& rng) {
  return combat::ForceAtomInfo{
      .key = 0,
      .inc = kStormBringerInc,
      .first_impact =
          rng.NextInt(kWindAtomFirstImpactMin, kWindAtomFirstImpactMax),
      .second_impact =
          rng.NextInt(kWindAtomSecondImpactMin, kWindAtomSecondImpactMax),
      .angle = kStormBringerAngle,
      .start_delay = kUnknownWindAtomStartDelay,
      .start_x = kStormBringerStartX,
      .start_y = rng.NextInt(kStormBringerStartYMin, kStormBringerStartYMax),
      .create_time = 0,
      .max_hit_count = kWindAtomMaxHitCount};
}

void IssueTriflingWhimBatch(user::User& user, const SkillId skill,
                            TriflingWhimBatch& batch) {
  if (batch.count == 0) {
    return;
  }
  user.IssueForceAtomAttacks(SkillIdValue(skill),
                             combat::ForceAtomType::kTriflingWhim,
                             std::span(batch.targets).first(batch.count),
                             std::span(batch.atoms).first(batch.count),
                             std::chrono::steady_clock::now());
}

}  // namespace

void IssueTriflingWindAtoms(user::User& user, const wz::SkillEntry& tier,
                            const int32_t level,
                            const SkillEventData::AttackResolved& attack) {
  if (!IsWindAtomSource(user, level, attack)) {
    return;
  }
  const TriflingWindTier* row = FindHighestLearnedTier(user, tier);
  const field::Field* field = user.field();
  if (row == nullptr) {
    return;
  }
  const wz::SkillLevelData data = tier.GetLevelData(level);
  std::array<TriflingWhimTarget, combat::kMaxAttackTargets> found{};
  const std::span<TriflingWhimTarget> targets = std::span(found).first(
      FindTriflingWhimTargets(user, *field, data, found));
  if (targets.empty()) {
    return;
  }
  util::Rng& rng = *field->rng();
  const int32_t prop =
      data.prop() + LearnedValue(user,
                                 SkillId::kWindBreaker4TriflingWindEnhance,
                                 &wz::SkillLevelData::prop);
  const int32_t cap =
      std::max(kTriflingWhimAtomsPerMob,
               LearnedX(user, SkillId::kWindBreaker4TriflingWindDoubleChance));
  const auto rolls = std::min(static_cast<size_t>(std::max(data.x(), 0)),
                              kMaxTriflingWhimAtoms);
  TriflingWhimBatch normal;
  TriflingWhimBatch enhanced;
  for (size_t roll = 0; roll < rolls; ++roll) {
    if (!RollSkillProp(*field, prop)) {
      continue;
    }
    TriflingWhimTarget* target = PickTriflingWhimTarget(rng, targets, cap);
    if (target == nullptr) {
      break;
    }
    ++target->atoms;
    const bool strong = RollSkillProp(*field, data.sub_prop());
    TriflingWhimBatch& batch = strong ? enhanced : normal;
    batch.targets[batch.count] = target->mob_id;
    batch.atoms[batch.count] = MakeTriflingWhimAtom(
        rng, strong ? kTriflingWhimEnhancedInc : kTriflingWhimNormalInc);
    ++batch.count;
  }
  IssueTriflingWhimBatch(user, row->passive, normal);
  IssueTriflingWhimBatch(user, row->enhanced_atom, enhanced);
}

void IssueStormBringerAtoms(user::User& user, const wz::SkillEntry& skill,
                            const int32_t level,
                            const SkillEventData::AttackResolved& attack) {
  const stat::TemporaryStatEntry* buff =
      user.temporary_stats().Get(CharacterTemporaryStat::kStormBringer);
  if (buff == nullptr || buff->reason != skill.skill_id() ||
      !IsWindAtomSource(user, level, attack)) {
    return;
  }
  const field::Field* field = user.field();
  const int32_t prop = skill.GetLevelData(level).prop();
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, prop)) {
      continue;
    }
    user.IssueForceAtom(skill.skill_id(), combat::ForceAtomType::kStormBringer,
                        target.mob_id, MakeStormBringerAtom(*field->rng()),
                        std::chrono::steady_clock::now());
  }
}

LONEMS_SKILL_HANDLER(SkillId::kWindBreakerStormElemental) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kCygnusElementSkill,
                             constants::kCygnusElementActive, skill, level,
                             now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_EVENT(SkillId::kWindBreaker2TriflingWindI22,
                   SkillEvent::kAttackResolved) {
  IssueTriflingWindAtoms(user, skill, level, event.attack_resolved);
}

LONEMS_SKILL_EVENT(SkillId::kWindBreaker3TriflingWindIi22,
                   SkillEvent::kAttackResolved) {
  IssueTriflingWindAtoms(user, skill, level, event.attack_resolved);
}

LONEMS_SKILL_EVENT(SkillId::kWindBreaker4TriflingWindIii3,
                   SkillEvent::kAttackResolved) {
  IssueTriflingWindAtoms(user, skill, level, event.attack_resolved);
}

}  // namespace lonems::game::skill
