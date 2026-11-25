#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kFoxSpiritCast = SkillIdValue(SkillId::kHidden2FoxSpirits9);
constexpr int32_t kFoxSpiritAtom = SkillIdValue(SkillId::kHidden2FoxSpirits10);
constexpr int32_t kFireFoxSpiritCast =
    SkillIdValue(SkillId::kHidden4FireFoxSpirits110);
constexpr int32_t kFireFoxSpiritAtom =
    SkillIdValue(SkillId::kHidden4FireFoxSpirits115);

// The 25100009 SkillValues slot: the steady ms of an attack that may roll
constexpr size_t kFoxSpiritArmedValue = 0;
// The 25100009 SkillValues slot: the recreations its last cast has left
constexpr size_t kFoxSpiritRecreationsValue = 1;
// TryDoingMeleeAttack sends the CP 229 of DoPossesionSkill after its CP 105
constexpr std::chrono::milliseconds kFoxSpiritCastWindow{1000};
// How far past the rect a mob DoActiveSkill_ForceAtomCreate found may move
constexpr int32_t kFoxSpiritTargetSlack = 100;
// CForceAtom::SetDirection2 0x8A3110 flies a type 3 at CForceAtom+52
constexpr int32_t kFoxSpiritSpeed = 20;
// SetDirection2 steers by CForceAtom+56. The WZ 5-7 orbits the mob
constexpr int32_t kFoxSpiritSteer = 40;
// Effect.wz forceAtom/4 info: SetDirection brakes the recreation in turns
constexpr int32_t kFoxSpiritRecreationFirstImpactMin = 35;
constexpr int32_t kFoxSpiritRecreationFirstImpactMax = 50;
constexpr int32_t kFoxSpiritRecreationSecondImpactMin = 5;
constexpr int32_t kFoxSpiritRecreationSecondImpactMax = 7;
// FORCE_ATOM_INFO nAngle, nStartDelay and ptStart, which no trace saw set
constexpr int32_t kUnknownFoxSpiritAngle = 0;
constexpr int32_t kUnknownFoxSpiritStartDelay = 0;
constexpr int32_t kUnknownFoxSpiritStartX = 0;
constexpr int32_t kUnknownFoxSpiritStartY = 0;
// CForceAtom+228, which only a type 17 atom reads
constexpr int32_t kFoxSpiritMaxHitCount = 1;
// The most foxes one cast sends, Skill.wz bulletCount is 1
constexpr size_t kMaxFoxSpirits = 4;

[[nodiscard]] int32_t FoxSpiritAtomOf(const int32_t cast_id) {
  return cast_id == kFireFoxSpiritCast ? kFireFoxSpiritAtom : kFoxSpiritAtom;
}

// DoActiveSkill_ForceAtomCreate 0x15468D0 finds its mobs in the level's rect
[[nodiscard]] bool IsFoxSpiritTarget(const user::User& user,
                                     const wz::SkillLevelData& data,
                                     const mob::Mob& mob) {
  const int64_t reach =
      int64_t{std::max(std::abs(data.lt_x()), std::abs(data.rb_x()))} +
      kFoxSpiritTargetSlack;
  const int64_t dx = int64_t{mob.x()} - user.position().x;
  const int64_t dy = int64_t{mob.y()} - user.position().y;
  return std::abs(dx) <= reach &&
         dy >= int64_t{data.lt_y()} - kFoxSpiritTargetSlack &&
         dy <= int64_t{data.rb_y()} + kFoxSpiritTargetSlack;
}

[[nodiscard]] combat::ForceAtomInfo MakeFoxSpiritAtom(const int32_t inc,
                                                      const int32_t first,
                                                      const int32_t second) {
  return combat::ForceAtomInfo{.key = 0,
                               .inc = inc,
                               .first_impact = first,
                               .second_impact = second,
                               .angle = kUnknownFoxSpiritAngle,
                               .start_delay = kUnknownFoxSpiritStartDelay,
                               .start_x = kUnknownFoxSpiritStartX,
                               .start_y = kUnknownFoxSpiritStartY,
                               .create_time = 0,
                               .max_hit_count = kFoxSpiritMaxHitCount};
}

// 0x154B010 replaces the cast with 25120110 and needs 25100009 learned
[[nodiscard]] std::optional<std::string_view> CheckFoxSpiritCast(
    const user::User& user, const int32_t cast_id,
    const wz::SkillLevelData& data, const SkillUseRequest& request) {
  const int64_t armed =
      user.skills().skill_values().Get(kFoxSpiritCast, kFoxSpiritArmedValue);
  if (armed == 0 ||
      util::NowSteadyMillis() - armed > kFoxSpiritCastWindow.count()) {
    return std::string_view("no accepted skill attack hit just before it");
  }
  if (cast_id == kFoxSpiritCast &&
      user.skills().GetLearnedSkill(kFireFoxSpiritCast).learned()) {
    return std::string_view("Fire Fox Spirits replaces it");
  }
  if (!user.skills().GetLearnedSkill(kFoxSpiritCast).learned()) {
    return std::string_view("Fox Spirits is not learned");
  }
  const size_t listed = request.target_mobs.count;
  if (listed == 0 || std::cmp_greater(listed, std::max(data.mob_count(), 1))) {
    return std::string_view("its mob list is empty or longer than mobCount");
  }
  return std::nullopt;
}

// LP 411 type 3: bulletCount foxes over the listed mobs, a permit each
void CastFoxSpirits(user::User& user, const int32_t cast_id,
                    const wz::SkillLevelData& data,
                    const SkillUseRequest& request) {
  std::ignore =
      user.skills().SetSkillValue(kFoxSpiritCast, kFoxSpiritArmedValue, 0);
  const field::Field* field = user.field();
  const int32_t atom_id = FoxSpiritAtomOf(cast_id);
  const wz::SkillEntry* atom_skill = wz::SkillInfo::Get().GetSkill(atom_id);
  const stat::LearnedSkill cast = user.skills().GetLearnedSkill(cast_id);
  if (field == nullptr || atom_skill == nullptr || !cast.learned()) {
    return;
  }
  const auto limit = static_cast<size_t>(std::max(data.mob_count(), 1));
  std::array<uint32_t, kMaxSkillTargetMobs> mobs{};
  size_t found = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (found == limit) {
      break;
    }
    // A mob the attack just killed: the client retargets the fox in flight
    if ((mob != nullptr && !mob->dead() &&
         !IsFoxSpiritTarget(user, data, *mob)) ||
        std::ranges::contains(std::span(mobs).first(found), mob_id)) {
      continue;
    }
    mobs[found++] = mob_id;
  }
  if (found == 0) {
    util::LogDebug("[Skill] {} Fox Spirits found none of its {} mobs",
                   user.character_id(), request.target_mobs.count);
    return;
  }
  const wz::SkillLevelData atom = atom_skill->GetLevelData(cast.level);
  const size_t count = std::min(
      static_cast<size_t>(std::max(data.bullet_count(), 1)), kMaxFoxSpirits);
  std::array<uint32_t, kMaxFoxSpirits> targets{};
  std::array<combat::ForceAtomInfo, kMaxFoxSpirits> atoms{};
  for (size_t index = 0; index < count; ++index) {
    targets[index] = mobs[index % found];
    atoms[index] =
        MakeFoxSpiritAtom(atom.y(), kFoxSpiritSpeed, kFoxSpiritSteer);
  }
  user.force_atom().IssueForceAtomAttacks(
      atom_id, combat::ForceAtomType::kFoxSpirit,
      std::span(targets).first(count), std::span(atoms).first(count),
      std::chrono::steady_clock::now());
  int64_t recreations = atom.z();
  if (const stat::LearnedSkill repeated = user.skills().GetLearnedSkill(
          SkillIdValue(SkillId::kHidden4FireFoxSpiritsRepeatedAttackBonus));
      atom_id == kFireFoxSpiritAtom && repeated.learned()) {
    recreations += repeated.data().z();
  }
  std::ignore = user.skills().SetSkillValue(
      kFoxSpiritCast, kFoxSpiritRecreationsValue, recreations);
}

// A fox's hit sends a type 4 fox from that mob, the cast's z times
void RecreateFoxSpirit(user::User& user, const int32_t atom_id,
                       const combat::AttackResult& result) {
  field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  int64_t left = user.skills().skill_values().Get(kFoxSpiritCast,
                                                  kFoxSpiritRecreationsValue);
  const wz::SkillEntry* atom_skill = wz::SkillInfo::Get().GetSkill(atom_id);
  const stat::LearnedSkill cast = user.skills().GetLearnedSkill(
      atom_id == kFireFoxSpiritAtom ? kFireFoxSpiritCast : kFoxSpiritCast);
  if (rng == nullptr || left <= 0 || atom_skill == nullptr || !cast.learned()) {
    return;
  }
  const int32_t inc = atom_skill->GetLevelData(cast.level).y();
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (left <= 0) {
      break;
    }
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    user.force_atom().IssueMobForceAtomToMob(
        atom_id, combat::ForceAtomType::kFoxSpiritRecreation, target.mob_id,
        target.mob_id,
        MakeFoxSpiritAtom(inc,
                          rng->NextInt(kFoxSpiritRecreationFirstImpactMin,
                                       kFoxSpiritRecreationFirstImpactMax),
                          rng->NextInt(kFoxSpiritRecreationSecondImpactMin,
                                       kFoxSpiritRecreationSecondImpactMax)),
        user::UserForceAtom::ForceAtomReward{.skill_id = kFoxSpiritCast,
                                             .value = 0},
        now);
    user.force_atom().IssueForceAtomPermit(atom_id, target.mob_id, now);
    --left;
  }
  std::ignore = user.skills().SetSkillValue(kFoxSpiritCast,
                                            kFoxSpiritRecreationsValue, left);
}

}  // namespace

// DoPossesionSkill 0x154B010 rolls after a skill melee with a line above 0
LONEMS_SKILL_EVENT(SkillId::kHidden2FoxSpirits9, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  const combat::AttackRequest* request = event.attack_resolved.request;
  const int32_t job = JobOf(user);
  if (level <= 0 || result == nullptr || request == nullptr ||
      request->type != combat::AttackType::kMelee || request->skill_id == 0 ||
      request->area_dot || request->box_attack ||
      request->non_target_force_atom ||
      combat::IsForceAtomAttackSkill(request->skill_id) ||
      (!job::IsJobBranch(job, job::Job::kHidden1) &&
       job != job::JobId(job::Job::kHiddenJr)) ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(
      kFoxSpiritCast, kFoxSpiritArmedValue, util::NowSteadyMillis());
}

LONEMS_SKILL_USE_GATE(SkillId::kHidden2FoxSpirits9) {
  return CheckFoxSpiritCast(user, kFoxSpiritCast, skill.GetLevelData(level),
                            request);
}

LONEMS_SKILL_USE_GATE(SkillId::kHidden4FireFoxSpirits110) {
  return CheckFoxSpiritCast(user, kFireFoxSpiritCast, skill.GetLevelData(level),
                            request);
}

LONEMS_SKILL_HANDLER(SkillId::kHidden2FoxSpirits9) {
  CastFoxSpirits(user, kFoxSpiritCast, skill.GetLevelData(level), request);
}

LONEMS_SKILL_HANDLER(SkillId::kHidden4FireFoxSpirits110) {
  CastFoxSpirits(user, kFireFoxSpiritCast, skill.GetLevelData(level), request);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden2FoxSpirits10) {
  RecreateFoxSpirit(user, kFoxSpiritAtom, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kHidden4FireFoxSpirits115) {
  RecreateFoxSpirit(user, kFireFoxSpiritAtom, result);
}

}  // namespace lonems::game::skill
