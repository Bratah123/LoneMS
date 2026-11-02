#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/wizard_fire_poison.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// MDamageForPvM and GetCounterDamage test FireAura n for nonzero
constexpr int32_t kInfernoAuraActive = 1;
// FORCE_ATOM_INFO nInc, the forceAtom/3/atom child the flame draws
constexpr int32_t kMegiddoFlameInc = 2;
// CForceAtom::SetDirection2 0x8A3110 flies at CForceAtom+52 per update
constexpr int32_t kMegiddoFlameSpeed = 20;
// SetDirection2 steers toward the mob by CForceAtom+56, above the speed
constexpr int32_t kMegiddoFlameSteer = 40;
// FORCE_ATOM_INFO nAngle, nStartDelay and ptStart, which no trace saw set
constexpr int32_t kUnknownMegiddoFlameAngle = 0;
constexpr int32_t kUnknownMegiddoFlameStartDelay = 0;
constexpr int32_t kUnknownMegiddoFlameStartX = 0;
constexpr int32_t kUnknownMegiddoFlameStartY = 0;
// CForceAtom+228, the hits one flame may land
constexpr int32_t kMegiddoFlameMaxHitCount = 1;

[[nodiscard]] int64_t ToMillis(const std::chrono::steady_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

[[nodiscard]] std::optional<field::AffectedAreaRect> MakeEruptionRect(
    const user::User& user, const wz::SkillLevelData& skill, const bool left) {
  return field::MakeSkillRect(
      skill, field::FieldPoint{.x = user.position().x, .y = user.position().y},
      left);
}

// DoActiveSkill_ForceAtomCreate 0x15468D0 finds the mobs in this rect
[[nodiscard]] bool IsMegiddoFlameTarget(const user::User& user,
                                        const wz::SkillLevelData& data,
                                        const mob::Mob& mob) {
  const int64_t reach =
      int64_t{std::max(std::abs(data.lt_x()), std::abs(data.rb_x()))} +
      kMegiddoFlameTargetSlack;
  const int64_t dx = int64_t{mob.x()} - user.position().x;
  const int64_t dy = int64_t{mob.y()} - user.position().y;
  return !mob.dead() && std::abs(dx) <= reach &&
         dy >= int64_t{data.lt_y()} - kMegiddoFlameTargetSlack &&
         dy <= int64_t{data.rb_y()} + kMegiddoFlameTargetSlack;
}

}  // namespace

// DoActiveSkill refuses with StringPool 3553 when GetAreaCount 0x4BC0A0 is 0
LONEMS_ATTACK_GATE(SkillId::kArchmageFirePoisonMystEruption) {
  using combat::AttackGate;
  using combat::AttackGateResult;
  const field::Field* field = user.field();
  const std::optional<field::AffectedAreaRect> rect =
      MakeEruptionRect(user, skill, request.left);
  if (field == nullptr || !rect ||
      std::ranges::none_of(field->affected_area_pool().areas(),
                           [&](const field::AffectedArea& area) {
                             return IsOwnPoisonMistIn(area, user.character_id(),
                                                      *rect);
                           })) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "no own Poison Mist inside its rect"};
  }
  return {};
}

// TryDoingMagicAttack 0x14FAE10 case 4 takes up to min(y, 10) own mists
LONEMS_ATTACK_HANDLER(SkillId::kArchmageFirePoisonMystEruption) {
  field::Field* field = user.field();
  const std::optional<field::AffectedAreaRect> rect =
      MakeEruptionRect(user, skill, request.left);
  if (field == nullptr || !rect) {
    return;
  }
  const size_t cap = std::min(static_cast<size_t>(std::max(skill.y(), 0)),
                              combat::kMaxEruptedAreas);
  const field::AffectedAreaPool& pool = field->affected_area_pool();
  std::array<field::ObjectId, combat::kMaxEruptedAreas> erupted{};
  size_t count = 0;
  const auto take = [&](const field::AffectedArea& area) {
    if (count < cap && IsOwnPoisonMistIn(area, user.character_id(), *rect) &&
        !std::ranges::contains(std::span(erupted).first(count), area.id)) {
      erupted[count++] = area.id;
    }
  };
  if (request.erupted_area_count > 0) {
    for (const uint32_t id : request.erupted_area_list()) {
      if (const field::AffectedArea* area = pool.Find(id)) {
        take(*area);
      }
    }
  } else {
    for (const field::AffectedArea& area : pool.areas()) {
      take(area);
    }
  }
  for (const field::ObjectId id : std::span(erupted).first(count)) {
    field->affected_area_pool().Remove(id, true, field->user_pool());
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int32_t haze = SkillIdValue(SkillId::kArchmageFirePoisonFlameHaze);
  // Its text: an exploded mist resets Flame Haze's cooltime
  if (count > 0 && user.IsSkillCoolingDown(haze, now)) {
    user.SetSkillCooltime(haze, 0, now);
  }
  util::LogDebug("[Skill] {} Myst Eruption exploded {} of {} listed mists",
                 user.character_id(), count, request.erupted_area_count);
}

// DoActiveSkill sends a forced Poison Mist at this target's point next
LONEMS_ATTACK_HANDLER(SkillId::kArchmageFirePoisonFlameHaze) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const combat::AttackTarget* aimed = nullptr;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const std::span<const combat::AttackTarget> sent = request.target_list();
    const auto found =
        std::ranges::find(sent, target.mob_id, &combat::AttackTarget::mob_id);
    if (target.damage > 0 && found != sent.end()) {
      aimed = &*found;
      break;
    }
  }
  std::ignore =
      user.SetSkillValue(request.skill_id, kFlameHazeTimeValue, ToMillis(now));
  std::ignore = user.SetSkillValue(
      request.skill_id, kFlameHazePointValue,
      aimed != nullptr ? PackSkillValuePoint(aimed->x, aimed->y) : 0);
  std::ignore = user.SetSkillValue(request.skill_id, kFlameHazeHasPointValue,
                                   aimed != nullptr ? 1 : 0);
  const field::FieldClock::time_point expire =
      field::FieldClock::now() + std::chrono::seconds(skill.time());
  const std::array stats = {
      mob::MobTemporaryStatEntry{.stat = mob::MobStatFlag::kSpeed,
                                 .value = skill.x(),
                                 .reason = request.skill_id,
                                 .expire = expire},
  };
  BurnHitMobsOnProp(user, result,
                    MakeFirePoisonBurn(user, request.skill_id, skill,
                                       request.hit_count, 0, 0),
                    stats, skill.prop(), true);
}

LONEMS_ATTACK_HANDLER(SkillId::kArchmageFirePoisonParalyze) {
  const stat::LearnedSkill cripple = user.GetLearnedSkill(
      SkillIdValue(SkillId::kArchmageFirePoisonParalyzeCripple));
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  BurnHitMobsOnProp(
      user, result,
      MakeFirePoisonBurn(user, request.skill_id, skill, request.hit_count,
                         cripple.learned() ? cripple.data().dot() : 0, 0),
      std::span(&stun, 1), skill.prop(), false);
}

// TryDoingForceAtomAttack 0x1516350 sends the flame's hit as CP 105
LONEMS_ATTACK_HANDLER(SkillId::kArchmageFirePoisonMegiddoFlameDummy) {
  BurnHitMobsOnProp(user, result,
                    MakeFirePoisonBurn(user, request.skill_id, skill,
                                       request.hit_count, 0, 0),
                    {}, kSkillPropAlways, true);
}

// The CP 229 lists the mobs, LP 411 sends one flame at each
LONEMS_SKILL_HANDLER(SkillId::kArchmageFirePoisonMegiddoFlame) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const auto limit = static_cast<size_t>(std::max(data.mob_count(), 1));
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  size_t issued = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (issued == limit) {
      break;
    }
    if (mob == nullptr || !IsMegiddoFlameTarget(user, data, *mob)) {
      continue;
    }
    const combat::ForceAtomInfo atom{
        .key = 0,
        .inc = kMegiddoFlameInc,
        .first_impact = kMegiddoFlameSpeed,
        .second_impact = kMegiddoFlameSteer,
        .angle = kUnknownMegiddoFlameAngle,
        .start_delay = kUnknownMegiddoFlameStartDelay,
        .start_x = kUnknownMegiddoFlameStartX,
        .start_y = kUnknownMegiddoFlameStartY,
        .create_time = 0,
        .max_hit_count = kMegiddoFlameMaxHitCount};
    user.IssueForceAtom(
        SkillIdValue(SkillId::kArchmageFirePoisonMegiddoFlameDummy),
        kMegiddoFlameForceAtomType, mob_id, atom, now);
    ++issued;
  }
  if (issued == 0) {
    util::LogDebug("[Skill] {} Megiddo Flame found none of its {} mobs",
                   user.character_id(), request.target_mobs.count);
  }
}

// TryDoingRepeatSkill 0x15565A0 attacks every subTime while FireAura is on
LONEMS_SKILL_HANDLER(SkillId::kArchmageFirePoisonInfernoAura) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry aura = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kFireAura, kInfernoAuraActive, skill, level, now);
  HoldUntilToggledOff(aura, now);
  aura.caster_only = true;
  user.SetTemporaryStat(std::span(&aura, 1));
}

}  // namespace lonems::game::skill
