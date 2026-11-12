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
#include "game/combat/combat.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/nova/a_burster/a_burster.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kSoulSeekerCast =
    SkillIdValue(SkillId::kABurster3SoulSeeker1100);
constexpr int32_t kSoulSeekerOrb =
    SkillIdValue(SkillId::kABurster3SoulSeeker1007);

// DoActiveSkill_ForceAtomCreate 0x15468D0 finds its mobs in the level's rect
[[nodiscard]] bool IsSoulSeekerTarget(const user::User& user,
                                      const wz::SkillLevelData& data,
                                      const mob::Mob& mob) {
  const int64_t reach =
      int64_t{std::max(std::abs(data.lt_x()), std::abs(data.rb_x()))} +
      constants::kSoulSeekerTargetSlack;
  const int64_t dx = int64_t{mob.x()} - user.position().x;
  const int64_t dy = int64_t{mob.y()} - user.position().y;
  return !mob.dead() && std::abs(dx) <= reach &&
         dy >= int64_t{data.lt_y()} - constants::kSoulSeekerTargetSlack &&
         dy <= int64_t{data.rb_y()} + constants::kSoulSeekerTargetSlack;
}

[[nodiscard]] combat::ForceAtomInfo MakeSoulSeekerOrb(util::Rng& rng) {
  return combat::ForceAtomInfo{
      .key = 0,
      .inc = constants::kSoulSeekerInc,
      .first_impact = rng.NextInt(constants::kSoulSeekerFirstImpactMin,
                                  constants::kSoulSeekerFirstImpactMax),
      .second_impact = rng.NextInt(constants::kSoulSeekerSecondImpactMin,
                                   constants::kSoulSeekerSecondImpactMax),
      .angle = constants::kUnknownSoulSeekerAngle,
      .start_delay = constants::kUnknownSoulSeekerStartDelay,
      .start_x = constants::kUnknownSoulSeekerStartX,
      .start_y = constants::kUnknownSoulSeekerStartY,
      .create_time = 0,
      .max_hit_count = constants::kSoulSeekerMaxHitCount};
}

}  // namespace

void IssueSoulSeekerOrbs(user::User& user, const int32_t orb_skill_id,
                         const int32_t orbs,
                         const std::span<const uint32_t> mobs) {
  field::Field* field = user.field();
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  if (rng == nullptr || mobs.empty() || orbs <= 0) {
    return;
  }
  const size_t count =
      std::min(static_cast<size_t>(orbs), constants::kMaxSoulSeekerOrbs);
  std::array<uint32_t, constants::kMaxSoulSeekerOrbs> targets{};
  std::array<combat::ForceAtomInfo, constants::kMaxSoulSeekerOrbs> atoms{};
  for (size_t index = 0; index < count; ++index) {
    targets[index] = mobs[index % mobs.size()];
    atoms[index] = MakeSoulSeekerOrb(*rng);
    atoms[index].first_impact = constants::kSoulSeekerCastSpeed;
    atoms[index].second_impact = constants::kSoulSeekerCastSteer;
  }
  user.IssueForceAtomAttacks(orb_skill_id, combat::ForceAtomType::kSoulSeeker,
                             std::span(targets).first(count),
                             std::span(atoms).first(count),
                             std::chrono::steady_clock::now());
}

// The client lists min(found, mobCount) mobs and sends nothing for none
LONEMS_SKILL_USE_GATE(SkillId::kABurster3SoulSeeker1100) {
  const size_t listed = request.target_mobs.count;
  if (listed == 0 ||
      std::cmp_greater(listed,
                       std::max(skill.GetLevelData(level).mob_count(), 1))) {
    return std::string_view("its mob list is empty or longer than mobCount");
  }
  return std::nullopt;
}

// LP 411 type 3: bulletCount orbs over the listed mobs, a permit each
LONEMS_SKILL_HANDLER(SkillId::kABurster3SoulSeeker1100) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const auto limit = static_cast<size_t>(std::max(data.mob_count(), 1));
  std::array<uint32_t, kMaxSkillTargetMobs> mobs{};
  size_t found = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (found == limit) {
      break;
    }
    if (mob == nullptr || !IsSoulSeekerTarget(user, data, *mob) ||
        std::ranges::contains(std::span(mobs).first(found), mob_id)) {
      continue;
    }
    mobs[found++] = mob_id;
  }
  if (found == 0) {
    util::LogDebug("[Skill] {} Soul Seeker found none of its {} mobs",
                   user.character_id(), request.target_mobs.count);
    return;
  }
  IssueSoulSeekerOrbs(user, kSoulSeekerOrb, data.bullet_count(),
                      std::span(mobs).first(found));
  std::ignore = user.SetSkillValue(
      kSoulSeekerCast, constants::kSoulSeekerRecreationsValue, data.z());
  RollSoulRecharge(user, kSoulSeekerCast);
}

// An orb hit rolls s for a type 4 orb from that mob, z times per cast
LONEMS_ATTACK_HANDLER(SkillId::kABurster3SoulSeeker1007) {
  field::Field* field = user.field();
  int64_t left = user.skill_values().Get(
      kSoulSeekerCast, constants::kSoulSeekerRecreationsValue);
  const stat::LearnedSkill seeker = user.GetLearnedSkill(kSoulSeekerCast);
  util::Rng* rng = field != nullptr ? field->rng() : nullptr;
  if (rng == nullptr || left <= 0 || !seeker.learned()) {
    return;
  }
  int32_t prop = seeker.data().s();
  if (const stat::LearnedSkill make_up = user.GetLearnedSkill(
          SkillIdValue(SkillId::kABurster4SoulSeekerMakeUp));
      make_up.learned()) {
    prop += make_up.data().prop();
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (left <= 0) {
      break;
    }
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, prop)) {
      continue;
    }
    user.IssueMobForceAtomToMob(
        kSoulSeekerOrb, combat::ForceAtomType::kSoulSeekerRecreation,
        target.mob_id, target.mob_id, MakeSoulSeekerOrb(*rng),
        user::User::ForceAtomReward{.skill_id = kSoulSeekerCast, .value = 0},
        now);
    user.IssueForceAtomPermit(kSoulSeekerOrb, target.mob_id, now);
    --left;
  }
  std::ignore = user.SetSkillValue(
      kSoulSeekerCast, constants::kSoulSeekerRecreationsValue, left);
}

// info2 mes lifting: the client lifts the mob, CalcDamage reads the stat
LONEMS_ATTACK_HANDLER(SkillId::kABurster3HeavenlyCrash) {
  if (skill.time() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry lifting{
      .stat = mob::MobStatFlag::kLifting,
      .value = constants::kHeavenlyCrashLiftingActive,
      .reason = request.skill_id,
      .expire =
          field::FieldClock::now() + std::chrono::milliseconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&lifting, 1), kSkillPropAlways, true);
}

LONEMS_SKILL_HANDLER(SkillId::kABurster3DragonWhistle) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndiePAD, skill.GetLevelData(level).indie_pad(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

// get_stance_skill_id 0xC715B0 gives 6511 / 6512 this stance skill
LONEMS_SKILL_HANDLER(SkillId::kABurster3IronBlossom) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kStance, skill.GetLevelData(level).prop(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

}  // namespace lonems::game::skill
