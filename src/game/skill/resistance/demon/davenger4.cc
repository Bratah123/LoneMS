#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/davenger_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kNetherShield = SkillIdValue(SkillId::kDAvenger4NetherShield);
constexpr int32_t kNetherShieldAtom =
    SkillIdValue(SkillId::kUnknownDAvenger4Skill1014);
// FORCE_ATOM_INFO nInc, the forceAtom/3 and forceAtom/4 child of the shield
constexpr int32_t kNetherShieldInc = 3;
// Effect.wz forceAtom/4/info: the type 4 bounce's impact ranges
constexpr int32_t kNetherShieldFirstImpactLow = 35;
constexpr int32_t kNetherShieldFirstImpactHigh = 50;
constexpr int32_t kNetherShieldSecondImpactLow = 5;
constexpr int32_t kNetherShieldSecondImpactHigh = 7;
// CForceAtom::SetDirection2 0x8A3110 flies a type 3 at CForceAtom+52
constexpr int32_t kNetherShieldCastSpeed = 20;
// SetDirection2 steers by CForceAtom+56. The WZ 5-7 orbits the mob
constexpr int32_t kNetherShieldCastSteer = 40;
// FORCE_ATOM_INFO nAngle, the launch direction behind the target
constexpr int32_t kNetherShieldAngleLow = 0;
constexpr int32_t kNetherShieldAngleHigh = 180;
// FORCE_ATOM_INFO nStartDelay and ptStart, which no trace saw set
constexpr int32_t kUnknownNetherShieldStartDelay = 0;
constexpr int32_t kUnknownNetherShieldStartX = 0;
constexpr int32_t kUnknownNetherShieldStartY = 0;
// CForceAtom+228, read only by the type 17 atom
constexpr int32_t kNetherShieldMaxHitCount = 0;
// The shields one cast may send. Skill.wz bulletCount is 2
constexpr size_t kMaxShieldAtoms = 8;

[[nodiscard]] int32_t RollNetherShieldValue(const field::Field& field,
                                            const int32_t low,
                                            const int32_t high) {
  util::Rng* rng = field.rng();
  return rng != nullptr ? rng->NextInt(low, high) : low;
}

[[nodiscard]] combat::ForceAtomInfo MakeShieldAtom(const field::Field& field) {
  return combat::ForceAtomInfo{
      .key = 0,
      .inc = kNetherShieldInc,
      .first_impact = RollNetherShieldValue(field, kNetherShieldFirstImpactLow,
                                            kNetherShieldFirstImpactHigh),
      .second_impact = RollNetherShieldValue(
          field, kNetherShieldSecondImpactLow, kNetherShieldSecondImpactHigh),
      .angle = RollNetherShieldValue(field, kNetherShieldAngleLow,
                                     kNetherShieldAngleHigh),
      .start_delay = kUnknownNetherShieldStartDelay,
      .start_x = kUnknownNetherShieldStartX,
      .start_y = kUnknownNetherShieldStartY,
      .create_time = 0,
      .max_hit_count = kNetherShieldMaxHitCount};
}

// DoActiveSkill_ForceAtomCreate 0x1546C9A takes 31220051's rect when learned
[[nodiscard]] wz::SkillLevelData GetShieldRect(const user::User& user,
                                               const wz::SkillLevelData& data) {
  const stat::LearnedSkill range =
      user.GetLearnedSkill(SkillIdValue(SkillId::kDAvenger4NetherShieldRange));
  return range.learned() ? range.data() : data;
}

[[nodiscard]] bool IsShieldTarget(const user::User& user,
                                  const wz::SkillLevelData& rect,
                                  const mob::Mob& mob) {
  const int64_t reach =
      int64_t{std::max(std::abs(rect.lt_x()), std::abs(rect.rb_x()))} +
      constants::kNetherShieldTargetSlack;
  const int64_t dx = int64_t{mob.x()} - user.position().x;
  const int64_t dy = int64_t{mob.y()} - user.position().y;
  return !mob.dead() && std::abs(dx) <= reach &&
         dy >= int64_t{rect.lt_y()} - constants::kNetherShieldTargetSlack &&
         dy <= int64_t{rect.rb_y()} + constants::kNetherShieldTargetSlack;
}

// Its z hits per shield, plus 31220050's z, which no client code reads
[[nodiscard]] int32_t GetShieldHits(const user::User& user,
                                    const wz::SkillLevelData& data) {
  const stat::LearnedSkill spread =
      user.GetLearnedSkill(SkillIdValue(SkillId::kDAvenger4NetherShieldSpread));
  return std::max(data.z(), 1) + (spread.learned() ? spread.data().z() : 0);
}

// The next target CForceAtomMan::Update 0x8AFAB9 found within 31221014 range
[[nodiscard]] bool IsBounceTarget(const user::User& user, const mob::Mob& from,
                                  const mob::Mob& to) {
  if (to.dead()) {
    return false;
  }
  if (&from == &to) {
    return true;
  }
  const stat::LearnedSkill atom = user.GetLearnedSkill(kNetherShieldAtom);
  if (!atom.learned()) {
    return false;
  }
  const int64_t reach =
      int64_t{atom.data().range()} + constants::kNetherShieldBounceSlack;
  const int64_t dx = int64_t{to.x()} - from.x();
  const int64_t dy = int64_t{to.y()} - from.y();
  return dx * dx + dy * dy <= reach * reach;
}

}  // namespace

// DoActiveSkill_ForceAtomCreate 0x15468D0 lists up to mobCount mobs
LONEMS_SKILL_USE_GATE(SkillId::kDAvenger4NetherShield) {
  const field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::span<const uint32_t> targets = request.target_mobs.list();
  if (field == nullptr || targets.empty() ||
      targets.size() > static_cast<size_t>(std::max(data.mob_count(), 1))) {
    return std::string_view("a Nether Shield mob list out of range");
  }
  const wz::SkillLevelData rect = GetShieldRect(user, data);
  for (size_t index = 0; index < targets.size(); ++index) {
    const mob::Mob* mob = field->mob_pool().Find(targets[index]);
    if (mob == nullptr || !IsShieldTarget(user, rect, *mob) ||
        std::ranges::contains(targets.first(index), targets[index])) {
      return std::string_view("a Nether Shield target not in its rect");
    }
  }
  return std::nullopt;
}

// 31221001 atoms never attack, so the shields name 31221014
LONEMS_SKILL_HANDLER(SkillId::kDAvenger4NetherShield) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  std::array<combat::ForceAtomInfo, kMaxShieldAtoms> atoms{};
  const size_t count = std::min(
      static_cast<size_t>(std::max(data.bullet_count(), 1)), atoms.size());
  for (combat::ForceAtomInfo& atom : std::span(atoms).first(count)) {
    atom = MakeShieldAtom(*field);
    atom.first_impact = kNetherShieldCastSpeed;
    atom.second_impact = kNetherShieldCastSteer;
  }
  user.IssueUserForceAtoms(
      kNetherShieldAtom, combat::ForceAtomType::kNetherShield,
      request.target_mobs.list(), std::span(atoms).first(count),
      user::User::ForceAtomReward{.skill_id = kNetherShield,
                                  .value = GetShieldHits(user, data)},
      std::chrono::steady_clock::now());
}

// Each caught shield is one 31221014 hit, then a type 4 bounce if hits remain
LONEMS_SKILL_EVENT(SkillId::kDAvenger4NetherShield,
                   SkillEvent::kForceAtomArrived) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  for (const SkillEventData::ForceAtomArrivedEntry& entry :
       event.force_atom_arrived.entries) {
    field::Field* field = user.field();
    if (field == nullptr) {
      return;
    }
    user.IssueForceAtomPermit(kNetherShieldAtom, entry.target, now);
    const int32_t hits_left = entry.value - 1;
    const mob::Mob* from = field->mob_pool().Find(entry.target);
    const mob::Mob* to = field->mob_pool().Find(entry.next_target);
    if (hits_left <= 0 || from == nullptr || to == nullptr ||
        !IsBounceTarget(user, *from, *to)) {
      continue;
    }
    user.IssueMobForceAtomToMob(
        kNetherShieldAtom, combat::ForceAtomType::kNetherShieldBounce,
        entry.target, entry.next_target, MakeShieldAtom(*field),
        user::User::ForceAtomReward{.skill_id = kNetherShield,
                                    .value = hits_left},
        now);
  }
}

// Its text: PDR and MDR x (negative) for time s, bosses included
LONEMS_ATTACK_HANDLER(SkillId::kDAvenger4NetherSlice) {
  const field::FieldClock::time_point expire =
      field::FieldClock::now() + std::chrono::seconds(skill.time());
  const std::array weakened = {
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kPDR,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = expire},
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kMDR,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = expire},
  };
  SetHitMobStatus(user, result, weakened, kSkillPropAlways, true);
}

// Its text: binds on prop for time s. Not used on bosses
LONEMS_ATTACK_HANDLER(SkillId::kDAvenger4BloodPrison) {
  const mob::MobTemporaryStatEntry bind{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&bind, 1), skill.prop(), false);
}

LONEMS_SKILL_HANDLER(SkillId::kDAvenger4OverwhelmingPower) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kDAvenger4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

// CanReceivePartySkill keeps the party copy to Resistance members
LONEMS_SKILL_HANDLER(SkillId::kDAvenger4ForLiberty) {
  ApplyEpicAdventure(user, skill, level);
}

// CheckConsume reads its reason 31221054 to make every cost free
LONEMS_SKILL_HANDLER(SkillId::kDAvenger4ForbiddenContract) {
  const stat::TemporaryStatEntry damage =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             skill.GetLevelData(level).indie_dam_r(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&damage, 1));
}

}  // namespace lonems::game::skill
