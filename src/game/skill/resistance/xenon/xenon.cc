#include "game/skill/resistance/xenon/xenon.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/constants/job/xenon_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kSurplusSupplySourceId =
    SkillIdValue(SkillId::kResHybridJrSupplySurplus);
// FORCE_ATOM_INFO nInc, the one child of Effect.wz forceAtom/5 and /6
constexpr int32_t kXenonAtomInc = 1;
// Effect.wz forceAtom/5 and /6 info: firstImpact and secondImpact ranges
constexpr int32_t kXenonAtomFirstImpactLow = 35;
constexpr int32_t kXenonAtomFirstImpactHigh = 36;
constexpr int32_t kXenonAtomSecondImpactLow = 5;
constexpr int32_t kXenonAtomSecondImpactHigh = 6;
// FORCE_ATOM_INFO ptStart, unread by types 5 and 6, which start at the user
constexpr int32_t kXenonAtomStartX = 0;
constexpr int32_t kXenonAtomStartY = 0;
// CForceAtom+228, read only by the type 17 atom
constexpr int32_t kXenonAtomMaxHitCount = 0;
// Pinpoint Salvo starts its rockets at once
constexpr int32_t kPinpointStartDelay = 0;
// The rockets one cast may send. Skill.wz bulletCount is 4
constexpr size_t kMaxPinpointRockets = 8;
// CForceAtom::SetDirection2 0x8A3110 flies a type 6 at CForceAtom+52
constexpr int32_t kPinpointRocketCastSpeed = 20;
// SetDirection2 steers by CForceAtom+56. The WZ 5-6 orbits the mob
constexpr int32_t kPinpointRocketCastSteer = 40;

[[nodiscard]] int32_t RollXenonAtomValue(const field::Field& field,
                                         const int32_t low,
                                         const int32_t high) {
  util::Rng* rng = field.rng();
  return rng != nullptr && low <= high ? rng->NextInt(low, high) : low;
}

// DoActiveSkill_ForceAtomCreate 0x15468D0 finds the mobs in the level rect
[[nodiscard]] bool IsPinpointTarget(const user::User& user,
                                    const wz::SkillLevelData& data,
                                    const mob::Mob& mob) {
  const int64_t reach =
      int64_t{std::max(std::abs(data.lt_x()), std::abs(data.rb_x()))} +
      constants::kPinpointTargetSlack;
  const int64_t dx = int64_t{mob.x()} - user.position().x;
  const int64_t dy = int64_t{mob.y()} - user.position().y;
  return !mob.dead() && std::abs(dx) <= reach &&
         dy >= int64_t{data.lt_y()} - constants::kPinpointTargetSlack &&
         dy <= int64_t{data.rb_y()} + constants::kPinpointTargetSlack;
}

}  // namespace

int32_t GetSurplusSupply(const user::User& user) {
  return user.buffs().temporary_stats().GetValue(
      CharacterTemporaryStat::kSurplusSupply);
}

int32_t GetSurplusSupplyMax(const int32_t job) {
  if (job == job::JobId(job::Job::kResHybridJr) ||
      job == job::JobId(job::Job::kResHybrid)) {
    return constants::kSurplusSupplyMaxFirstJob;
  }
  if (job == job::JobId(job::Job::kResHybrid2)) {
    return constants::kSurplusSupplyMaxSecondJob;
  }
  if (job == job::JobId(job::Job::kResHybrid3)) {
    return constants::kSurplusSupplyMaxThirdJob;
  }
  if (job == job::JobId(job::Job::kResHybrid4)) {
    return constants::kSurplusSupplyMaxFourthJob;
  }
  return 0;
}

void SetSurplusSupply(user::User& user, const int32_t value) {
  const stat::LearnedSkill source =
      user.skills().GetLearnedSkill(kSurplusSupplySourceId);
  const stat::TemporaryStatEntry* held = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kSurplusSupply);
  const int32_t clamped =
      std::clamp(value, 0, GetSurplusSupplyMax(JobOf(user)));
  if (clamped == 0 || !source.learned()) {
    if (held != nullptr) {
      user.buffs().ResetTemporaryStatByStat(
          CharacterTemporaryStat::kSurplusSupply);
    }
    return;
  }
  if (held != nullptr && held->value == clamped) {
    return;
  }
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kSurplusSupply, clamped, *source.entry,
      source.level, stat::TemporaryStatClock::now());
  entry.duration_ms = 0;
  entry.expire = stat::TemporaryStatClock::time_point::max();
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void ChargeSurplusSupply(user::User& user, const int32_t amount) {
  SetSurplusSupply(user, GetSurplusSupply(user) + amount);
}

combat::ForceAtomInfo MakeXenonForceAtom(const field::Field& field,
                                         const int32_t angle_min,
                                         const int32_t angle_max,
                                         const int32_t start_delay_ms) {
  return combat::ForceAtomInfo{
      .key = 0,
      .inc = kXenonAtomInc,
      .first_impact = RollXenonAtomValue(field, kXenonAtomFirstImpactLow,
                                         kXenonAtomFirstImpactHigh),
      .second_impact = RollXenonAtomValue(field, kXenonAtomSecondImpactLow,
                                          kXenonAtomSecondImpactHigh),
      .angle = RollXenonAtomValue(field, angle_min, angle_max),
      .start_delay = start_delay_ms,
      .start_x = kXenonAtomStartX,
      .start_y = kXenonAtomStartY,
      .create_time = 0,
      .max_hit_count = kXenonAtomMaxHitCount};
}

// powerCon is no buff cost field, so the generic buff plan refuses it
LONEMS_SKILL_BUFF(SkillId::kResHybridCircuitSurge,
                  {CharacterTemporaryStat::kIndiePAD,
                   wz::SkillField::kIndiePad})

// DoActiveSkill_ForceAtomCreate 0x1546DDE sends 1 to mobCount mobs, never 0
LONEMS_SKILL_USE_GATE(SkillId::kResHybridPinpointSalvo) {
  const std::span<const uint32_t> targets = request.target_mobs.list();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (targets.empty() ||
      targets.size() > static_cast<size_t>(std::max(data.mob_count(), 1))) {
    return std::string_view("a Pinpoint Salvo mob list out of range");
  }
  return std::nullopt;
}

// bulletCount rockets over the listed mobs that are still in reach
LONEMS_SKILL_HANDLER(SkillId::kResHybridPinpointSalvo) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  std::array<uint32_t, kMaxSkillTargetMobs> mobs{};
  size_t mob_count = 0;
  for (const uint32_t id : request.target_mobs.list()) {
    const mob::Mob* mob = field->mob_pool().Find(id);
    if (mob == nullptr || !IsPinpointTarget(user, data, *mob) ||
        std::ranges::contains(std::span(mobs).first(mob_count), id)) {
      continue;
    }
    mobs[mob_count++] = id;
  }
  if (mob_count == 0) {
    util::LogDebug("[Skill] {} Pinpoint Salvo: no listed mob left in reach",
                   user.character_id());
    return;
  }
  const size_t rockets =
      std::min(static_cast<size_t>(std::max(data.bullet_count(), 1)),
               kMaxPinpointRockets);
  std::array<uint32_t, kMaxPinpointRockets> targets{};
  std::array<combat::ForceAtomInfo, kMaxPinpointRockets> atoms{};
  for (size_t index = 0; index < rockets; ++index) {
    targets[index] = mobs[index % mob_count];
    atoms[index] = MakeXenonForceAtom(*field, constants::kXenonRocketAngleMin,
                                      constants::kXenonRocketAngleMax,
                                      kPinpointStartDelay);
    atoms[index].first_impact = kPinpointRocketCastSpeed;
    atoms[index].second_impact = kPinpointRocketCastSteer;
  }
  user.force_atom().IssueForceAtomAttacks(
      skill.skill_id(), combat::ForceAtomType::kXenonRocket,
      std::span(targets).first(rockets), std::span(atoms).first(rockets),
      std::chrono::steady_clock::now());
}

}  // namespace lonems::game::skill
