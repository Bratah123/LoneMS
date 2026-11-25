#include "game/skill/cygnus/night_walker/night_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// 14001021 and 14000027 Skill.wz list, each with its follow-up id
constexpr auto kThrowingStarSkills = std::to_array<SkillId>({
    SkillId::kNightWalkerLuckySeven1020,
    SkillId::kNightWalker2TripleThrow1020,
    SkillId::kNightWalker2TripleThrow1021,
    SkillId::kNightWalker3QuadStar1020,
    SkillId::kNightWalker3QuadStar1021,
    SkillId::kNightWalker3ShadowSpark1022,
    SkillId::kNightWalker3ShadowSpark1023,
    SkillId::kNightWalker4QuintupleStar1001,
    SkillId::kNightWalker4QuintupleStar1002,
});

// 14001021 and the psdSkill children that add their prop, x and dot to it
constexpr std::array<SkillId, 4> kDarkElementalSkills = {
    SkillId::kNightWalkerDarkElemental,
    SkillId::kNightWalker2AdaptiveDarkness,
    SkillId::kNightWalker3AdaptiveDarknessIi,
    SkillId::kNightWalker4AdaptiveDarknessIii,
};

// The bat skills whose prop adds to the conversion roll
constexpr std::array<SkillId, 3> kShadowBatPropSkills = {
    SkillId::kNightWalkerShadowBat,
    SkillId::kNightWalker2BatAffinity,
    SkillId::kNightWalker4BatAffinityIii,
};

// The 14000027 slots: hits toward the next bat, the last Dominion bat
constexpr size_t kShadowBatHitValue = 0;
constexpr size_t kDominionBatValue = 1;

// Shadow Bat's text: one atom heals at most 10% of max HP
constexpr int32_t kBatHealMaxHpRate = 10;
// Effect.wz forceAtom/15/info and forceAtom/16/info impact ranges
constexpr int32_t kBatAtomFirstImpactLow = 35;
constexpr int32_t kBatAtomFirstImpactHigh = 50;
constexpr int32_t kBatBounceFirstImpact = 5;
constexpr int32_t kBatAtomSecondImpactLow = 5;
constexpr int32_t kBatAtomSecondImpactHigh = 7;
// forceAtom/15 and forceAtom/16 atom children, 2 with Bat Affinity III
constexpr int32_t kBatAtomArt = 1;
constexpr int32_t kBatAtomAffinityArt = 2;
// CreateForceAtom 0x8ADE50 flips x by side, so 270 launches at the target
constexpr int32_t kBatAtomAngle = 270;
// FORCE_ATOM_INFO nStartDelay, ptStart and max hits, which a bat never sets
constexpr int32_t kBatAtomStartDelay = 0;
constexpr int32_t kBatAtomStartX = 0;
constexpr int32_t kBatAtomStartY = 0;
constexpr int32_t kBatAtomMaxHitCount = 0;
// The start rect around a bat, as OnCreateForceAtom makes type 16's
constexpr int32_t kBatAtomRectHalf = 10;
// How far the CP 293 point and the next mob may stray past the client's
constexpr int32_t kBatBounceSlack = 200;
// The tallest mob body a CP 293 point may sit on, above the mob's foothold
constexpr int32_t kBatBounceMobBodyHeight = 600;

[[nodiscard]] bool IsThrowingStarSkill(const int32_t skill_id) {
  return std::ranges::contains(kThrowingStarSkills,
                               static_cast<SkillId>(skill_id));
}

[[nodiscard]] int32_t SumLearned(const user::User& user,
                                 const std::span<const SkillId> skills,
                                 int32_t (wz::SkillLevelData::*value)() const) {
  int32_t sum = 0;
  for (const SkillId id : skills) {
    sum += LearnedValue(user, id, value);
  }
  return sum;
}

[[nodiscard]] bool IsDominionSet(const user::User& user) {
  return user.buffs().temporary_stats().GetReason(
             CharacterTemporaryStat::kDominion) == kDominionSkill;
}

[[nodiscard]] bool IsMarked(const field::Field& field, const uint32_t mob_id) {
  const mob::Mob* mob = field.mob_pool().Find(mob_id);
  const mob::MobTemporaryStatEntry* mark =
      mob != nullptr ? mob->GetTemporaryStat(mob::MobStatFlag::kElementDarkness)
                     : nullptr;
  return mark != nullptr && mark->value > 0;
}

[[nodiscard]] int32_t RollValue(const field::Field& field, const int32_t low,
                                const int32_t high) {
  util::Rng* rng = field.rng();
  return rng != nullptr ? rng->NextInt(low, high) : low;
}

[[nodiscard]] combat::ForceAtomInfo MakeBatAtom(const user::User& user,
                                                const field::Field& field,
                                                const int32_t first_impact) {
  const bool affinity =
      user.skills()
          .GetLearnedSkill(SkillIdValue(SkillId::kNightWalker4BatAffinityIii))
          .learned();
  return combat::ForceAtomInfo{
      .key = 0,
      .inc = affinity ? kBatAtomAffinityArt : kBatAtomArt,
      .first_impact = first_impact,
      .second_impact =
          RollValue(field, kBatAtomSecondImpactLow, kBatAtomSecondImpactHigh),
      .angle = kBatAtomAngle,
      .start_delay = kBatAtomStartDelay,
      .start_x = kBatAtomStartX,
      .start_y = kBatAtomStartY,
      .create_time = 0,
      .max_hit_count = kBatAtomMaxHitCount};
}

// The live targets an accepted attack damaged
[[nodiscard]] combat::AttackResult LiveDamagedTargets(
    const combat::AttackResult& result) {
  combat::AttackResult live;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (target.damage > 0 && !target.killed) {
      live.targets[live.target_count++] = target;
    }
  }
  return live;
}

// Its text: a Mark of Darkness on prop per hit target, stacking to x
size_t ApplyDarknessMarks(const user::User& user,
                          const combat::AttackResult& live,
                          const combat::AttackRequest& request,
                          const bool dominion) {
  field::Field* field = user.field();
  const stat::LearnedSkill elemental =
      user.skills().GetLearnedSkill(kDarkElementalSkill);
  if (field == nullptr || !elemental.learned() ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kElementDarkness) != kDarkElementalSkill) {
    return 0;
  }
  const wz::SkillLevelData data = elemental.data();
  const int32_t prop =
      SumLearned(user, kDarkElementalSkills, &wz::SkillLevelData::prop);
  const int32_t max_stacks = std::max(
      SumLearned(user, kDarkElementalSkills, &wz::SkillLevelData::x), 1);
  const field::FieldClock::time_point now = field::FieldClock::now();
  const field::FieldClock::time_point expire =
      now + std::chrono::seconds(data.dot_time());
  combat::AttackResult marked;
  for (const combat::AttackTargetResult& target : live.target_list()) {
    if (!dominion && !RollSkillProp(*field, prop)) {
      continue;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const mob::MobTemporaryStatEntry* held =
        mob->GetTemporaryStat(mob::MobStatFlag::kElementDarkness);
    const int32_t stacks =
        dominion
            ? max_stacks
            : std::min((held != nullptr ? held->value : 0) + 1, max_stacks);
    const mob::MobTemporaryStatEntry mark{
        .stat = mob::MobStatFlag::kElementDarkness,
        .value = stacks,
        .reason = kDarkElementalSkill,
        .expire = expire};
    if (field->SetMobTemporaryStat(target.mob_id, std::span(&mark, 1), now)) {
      marked.targets[marked.target_count++] = target;
    }
  }
  BurnHitMobs(user, marked,
              SkillBurn{.skill_id = kDarkElementalSkill,
                        .lines = std::max<int32_t>(request.hit_count, 1),
                        .dot = SumLearned(user, kDarkElementalSkills,
                                          &wz::SkillLevelData::dot),
                        .interval_seconds = data.dot_interval(),
                        .time_seconds = data.dot_time(),
                        .max_super_pos = 0,
                        .keep_one_hp = false});
  return marked.target_count;
}

// Its text: a stack per Mark of Darkness, the duration reset by each
void AddVitalitySiphon(user::User& user, const size_t marks,
                       const bool dominion) {
  const stat::LearnedSkill siphon = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kNightWalker4VitalitySiphon));
  if (!siphon.learned() || marks == 0) {
    return;
  }
  const wz::SkillLevelData data = siphon.data();
  const int32_t max_stacks = std::max(data.x(), 1);
  const stat::TemporaryStatEntry* held = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kSiphonVitality);
  const int32_t before =
      held != nullptr && held->reason == siphon.entry->skill_id() ? held->value
                                                                  : 0;
  const int32_t stacks =
      dominion ? max_stacks
               : static_cast<int32_t>(std::min<int64_t>(
                     before + static_cast<int64_t>(marks), max_stacks));
  const int32_t hp_per_stack =
      data.y() + LearnedX(user, SkillId::kNightWalker4VitalitySiphonExtraPoint);
  const int32_t pdd_per_stack =
      LearnedX(user, SkillId::kNightWalker4VitalitySiphonSteelSkin);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 3> entries{};
  size_t count = 0;
  entries[count++] =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSiphonVitality, stacks,
                             *siphon.entry, siphon.level, now);
  entries[count++] = MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHP,
                                            stacks * hp_per_stack,
                                            *siphon.entry, siphon.level, now);
  if (pdd_per_stack > 0) {
    entries[count++] = MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePDD,
                                              stacks * pdd_per_stack,
                                              *siphon.entry, siphon.level, now);
  }
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
}

// Its text: a bat for every z hits of a Throwing Star skill
void CountShadowBatHit(user::User& user, const wz::SkillLevelData& bat) {
  const int64_t hits =
      user.skills().skill_values().Get(kShadowBatSkill, kShadowBatHitValue) + 1;
  if (hits < std::max(bat.z(), 1)) {
    std::ignore =
        user.skills().SetSkillValue(kShadowBatSkill, kShadowBatHitValue, hits);
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(kShadowBatSkill, kShadowBatHitValue, 0);
  std::ignore = SummonShadowBat(user);
}

[[nodiscard]] const summoned::Summoned* FindOldestShadowBat(
    const user::User& user) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return nullptr;
  }
  const summoned::Summoned* oldest = nullptr;
  for (const summoned::Summoned& summoned : field->summoned_pool().summoned()) {
    if (summoned.owner_id() == user.character_id() &&
        summoned.skill_id() == kShadowBatSkill &&
        (oldest == nullptr || summoned.created() < oldest->created())) {
      oldest = &summoned;
    }
  }
  return oldest;
}

// Its text: one roll per attack, doubled on a marked target
void TryConvertShadowBat(user::User& user, const combat::AttackResult& live,
                         const wz::SkillLevelData& bat) {
  field::Field* field = user.field();
  if (field == nullptr || live.target_count == 0) {
    return;
  }
  const uint32_t target = live.targets[0].mob_id;
  const int32_t prop =
      SumLearned(user, kShadowBatPropSkills, &wz::SkillLevelData::prop);
  const int32_t chance = IsMarked(*field, target) ? prop * 2 : prop;
  const summoned::Summoned* oldest = FindOldestShadowBat(user);
  const mob::Mob* mob = field->mob_pool().Find(target);
  if (oldest == nullptr || mob == nullptr || !RollSkillProp(*field, chance)) {
    return;
  }
  const int32_t x = oldest->x();
  const int32_t y = oldest->y();
  const combat::ForceAtomInfo atom = MakeBatAtom(
      user, *field,
      RollValue(*field, kBatAtomFirstImpactLow, kBatAtomFirstImpactHigh));
  if (!user.summoned().RemoveSummonedById(
          oldest->id(), summoned::SummonedLeaveType::kNoAct)) {
    return;
  }
  user.force_atom().IssueRectForceAtom(
      kShadowBatAtomSkill, combat::ForceAtomType::kNightWalkerBat, target, atom,
      combat::ForceAtomRect{.left = x - kBatAtomRectHalf,
                            .top = y - kBatAtomRectHalf,
                            .right = x + kBatAtomRectHalf,
                            .bottom = y + kBatAtomRectHalf},
      user::UserForceAtom::ForceAtomReward{
          .skill_id = kShadowBatSkill, .value = std::max(bat.mob_count(), 1)},
      std::chrono::steady_clock::now());
}

// Its text: x% of the damage back as HP, at most 10% of max HP
void HealFromBatAtom(user::User& user, const combat::AttackResult& result) {
  const int64_t damage = SumAttackDamage(result);
  const int32_t rate =
      SumLearned(user, kShadowBatCapSkills, &wz::SkillLevelData::x);
  if (damage <= 0 || rate <= 0 || user.dead()) {
    return;
  }
  const int64_t cap = int64_t{user.stat().basic_stat().mhp} *
                      kBatHealMaxHpRate / util::kPercent;
  user.stat().IncHp(static_cast<int32_t>(
      std::min(damage * rate / util::kPercent, std::max<int64_t>(cap, 0))));
}

[[nodiscard]] bool IsBounceTarget(
    const field::Field& field,
    const SkillEventData::ForceAtomArrivedEntry& entry, const int32_t range) {
  const mob::Mob* from = field.mob_pool().Find(entry.target);
  const mob::Mob* to = field.mob_pool().Find(entry.next_target);
  if (to == nullptr || to->dead() || entry.next_target == entry.target) {
    return false;
  }
  if (from != nullptr &&
      (std::abs(int64_t{from->x()} - entry.point_x) > kBatBounceSlack ||
       entry.point_y > from->y() + kBatBounceSlack ||
       entry.point_y < from->y() - kBatBounceMobBodyHeight)) {
    return false;
  }
  const int64_t reach = int64_t{range} + kBatBounceSlack;
  const int64_t to_dx = int64_t{to->x()} - entry.point_x;
  const int64_t to_dy = int64_t{to->y()} - entry.point_y;
  return to_dx * to_dx + to_dy * to_dy <= reach * reach;
}

}  // namespace

int32_t GetShadowBatCap(const user::User& user) {
  return SumLearned(user, kShadowBatCapSkills, &wz::SkillLevelData::y);
}

size_t CountShadowBats(const user::User& user) {
  const field::Field* field = user.field();
  return field != nullptr ? field->summoned_pool().CountOwned(
                                user.character_id(), kShadowBatSkill)
                          : 0;
}

bool SummonShadowBat(user::User& user) {
  const stat::LearnedSkill bat = user.skills().GetLearnedSkill(kShadowBatSkill);
  if (!bat.learned() || user.dead() ||
      std::cmp_greater_equal(CountShadowBats(user), GetShadowBatCap(user))) {
    return false;
  }
  const user::FieldPosition& at = user.position();
  return user.summoned().AddSummoned(
             *bat.entry, bat.level,
             summoned::SummonedPosition{.x = at.x,
                                        .y = at.y,
                                        .foothold = at.foothold,
                                        .left = (at.move_action & 1) != 0}) !=
         nullptr;
}

int32_t GetVitalitySiphonAsrR(const user::User& user) {
  const stat::TemporaryStatEntry* siphon = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kSiphonVitality);
  const int32_t per_stack =
      LearnedX(user, SkillId::kNightWalker4VitalitySiphonPreparation);
  if (siphon == nullptr || siphon->value <= 0 || per_stack <= 0) {
    return 0;
  }
  return std::clamp(siphon->value * per_stack, 0, util::kPercent32);
}

// One hook so a mark placed this attack doubles this attack's bat roll
LONEMS_SKILL_EVENT(SkillId::kNightWalkerDarkElemental,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (attack.result == nullptr || attack.request == nullptr || user.dead() ||
      user.field() == nullptr) {
    return;
  }
  if (attack.skill_id == kShadowBatAtomSkill) {
    HealFromBatAtom(user, *attack.result);
    return;
  }
  if (!IsThrowingStarSkill(attack.skill_id)) {
    return;
  }
  const stat::LearnedSkill bat = user.skills().GetLearnedSkill(kShadowBatSkill);
  // A killing hit still counts toward the next bat
  if (bat.learned() &&
      std::ranges::any_of(attack.result->target_list(),
                          [](const combat::AttackTargetResult& target) {
                            return target.damage > 0;
                          })) {
    CountShadowBatHit(user, bat.data());
  }
  const combat::AttackResult live = LiveDamagedTargets(*attack.result);
  if (live.target_count == 0) {
    return;
  }
  const bool dominion = IsDominionSet(user);
  const size_t marks =
      ApplyDarknessMarks(user, live, *attack.request, dominion);
  AddVitalitySiphon(user, marks, dominion);
  if (bat.learned()) {
    TryConvertShadowBat(user, live, bat.data());
  }
}

// The client tests ElementDarkness n only for nonzero
LONEMS_SKILL_BUFF(SkillId::kNightWalkerDarkElemental,
                  {CharacterTemporaryStat::kElementDarkness,
                   wz::SkillField::kX})

LONEMS_SKILL_HANDLER(SkillId::kNightWalkerDarkSight1023) {
  ApplyDarkSight(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kNightWalkerHaste1022) {
  ApplyHaste(user, skill, level);
}

// DoActiveSkill_BoundJump 0x1548520 jumps on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kNightWalkerShadowJump) {}

// A casterMove rush: the client moves, a CP 229 pays only the cost
LONEMS_SKILL_HANDLER(SkillId::kNightWalkerShadowDodge) {}

// CSummoned::Init 0xD5FE80 needs a flying bat. It never attacks on its own
LONEMS_SUMMONED_TYPE(SkillId::kNightWalkerShadowBat,
                     summoned::MoveAbility::kFly, summoned::AssistType::kNone);

// PrepareActionLayer 0xD4FBA0 draws the highest learned affinity's bat
LONEMS_SUMMONED_LOOK(SkillId::kNightWalkerShadowBat) {
  for (const SkillId affinity : {SkillId::kNightWalker4BatAffinityIii,
                                 SkillId::kNightWalker3BatAffinityIi,
                                 SkillId::kNightWalker2BatAffinity}) {
    if (user.skills().GetLearnedSkill(SkillIdValue(affinity)).learned()) {
      return SkillIdValue(affinity);
    }
  }
  return 0;
}

// TryDoingDominion 0x1497370 summons one more, keeping the bats out
LONEMS_SUMMONED_CAST(SkillId::kNightWalkerShadowBat) {
  summoned::SummonedCast cast;
  cast.skill_ids[cast.count++] = kShadowBatSkill;
  return cast;
}

// TryDoingDominion 0x1497370: every Dominion n ms below the cap
LONEMS_SKILL_USE_GATE(SkillId::kNightWalkerShadowBat) {
  const stat::TemporaryStatEntry* dominion =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kDominion);
  if (dominion == nullptr || dominion->reason != kDominionSkill ||
      dominion->value <= 0) {
    return std::string_view("a passive Shadow Bat outside Dominion");
  }
  const int64_t last =
      user.skills().skill_values().Get(kShadowBatSkill, kDominionBatValue);
  if (last != 0 && util::NowSteadyMillis() - last <
                       dominion->value - kNightWalkerIntervalSlackMs) {
    return std::string_view("a Dominion bat before its interval");
  }
  if (std::cmp_greater_equal(CountShadowBats(user), GetShadowBatCap(user))) {
    return std::string_view("the Shadow Bat cap is reached");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kNightWalkerShadowBat) {
  std::ignore = user.skills().SetSkillValue(kShadowBatSkill, kDominionBatValue,
                                            util::NowSteadyMillis());
}

// Each caught bat is one 14000029 hit, then a type 16 bounce if hits remain
LONEMS_SKILL_EVENT(SkillId::kNightWalkerShadowBat,
                   SkillEvent::kForceAtomArrived) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const stat::LearnedSkill atom_skill =
      user.skills().GetLearnedSkill(kShadowBatAtomSkill);
  for (const SkillEventData::ForceAtomArrivedEntry& entry :
       event.force_atom_arrived.entries) {
    field::Field* field = user.field();
    if (field == nullptr) {
      return;
    }
    user.force_atom().IssueForceAtomPermit(kShadowBatAtomSkill, entry.target,
                                           now);
    const int32_t hits_left = entry.value - 1;
    if (hits_left <= 0 || !atom_skill.learned() ||
        !IsBounceTarget(*field, entry, atom_skill.data().range())) {
      util::LogDebug("[Skill] {} bat atom {} ends at mob {}",
                     user.character_id(), entry.key, entry.target);
      continue;
    }
    user.force_atom().IssueMobPointForceAtom(
        kShadowBatAtomSkill, combat::ForceAtomType::kNightWalkerFromMob,
        entry.target, entry.next_target,
        MakeBatAtom(user, *field, kBatBounceFirstImpact), entry.point_x,
        entry.point_y,
        user::UserForceAtom::ForceAtomReward{.skill_id = kShadowBatSkill,
                                             .value = hits_left},
        now);
  }
}

}  // namespace lonems::game::skill
