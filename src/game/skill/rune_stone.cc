#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/field/rune_stone_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/wizard_fire_poison.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/field/user_rune_stone.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// The rune attack LP 702 cast, at level 1
constexpr int32_t kRuneAttackLevel = 1;
// 80001431's SkillValues: the mean line of the attack, for the area's burn
constexpr size_t kDestructionLineValue = 0;

[[nodiscard]] SkillBurn MakeRuneBurn(const int32_t skill_id,
                                     const wz::SkillLevelData& data,
                                     const int32_t lines) {
  return {.skill_id = skill_id,
          .lines = std::max(lines, 1),
          .dot = data.dot(),
          .interval_seconds = std::max(data.dot_interval(), 1),
          .time_seconds = data.dot_time()};
}

// One attack per liberation, centered on the user's screen
combat::AttackGate GateRuneStoneAttack(
    user::User& user, const combat::AttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (!request.has_attack_point) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no screen center"};
  }
  if (std::abs(request.point_x - user.position().x) >
          constants::kRuneStoneCenterReachX ||
      std::abs(request.point_y - user.position().y) >
          constants::kRuneStoneCenterReachY) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "screen center out of reach"};
  }
  if (!user.rune_stone().TakeRuneStoneAttack(request.skill_id, now)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no rune liberated"};
  }
  user.combat().SetAttackOrigin(
      request.skill_id,
      combat::AttackPoint{.x = request.point_x, .y = request.point_y}, 0);
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace

LONEMS_ATTACK_GATE(SkillId::kCommonLiberateTheCollapsingRune1429) {
  return GateRuneStoneAttack(user, request, now);
}

LONEMS_ATTACK_GATE(SkillId::kCommonLiberateTheDestructiveRune1431) {
  return GateRuneStoneAttack(user, request, now);
}

// The hit mobs burn, and the area at the screen center burns those inside
LONEMS_ATTACK_HANDLER(SkillId::kCommonLiberateTheDestructiveRune1431) {
  field::Field* field = user.field();
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (field == nullptr || user.dead() || entry == nullptr ||
      !request.has_attack_point) {
    return;
  }
  const int32_t lines = std::max<int32_t>(request.hit_count, 1);
  int64_t line_sum = 0;
  int64_t damaged = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (target.damage > 0) {
      line_sum += target.damage / lines;
      ++damaged;
    }
  }
  if (damaged > 0) {
    std::ignore = user.skills().SetSkillValue(
        request.skill_id, kDestructionLineValue, line_sum / damaged);
  }
  BurnHitMobs(user, result, MakeRuneBurn(request.skill_id, skill, lines));
  std::ignore = field->affected_area_pool().CreateSkillArea(
      user.character_id(), *entry, kRuneAttackLevel,
      field::FieldPoint{.x = request.point_x, .y = request.point_y},
      request.left, std::nullopt, std::chrono::steady_clock::now(),
      field->user_pool());
}

LONEMS_AFFECTED_AREA_TICK(SkillId::kCommonLiberateTheDestructiveRune1431) {
  const user::User* owner = field.user_pool().Find(area.owner_id);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (owner == nullptr || owner->dead() || entry == nullptr) {
    return;
  }
  const int64_t line =
      owner->skills().skill_values().Get(area.skill_id, kDestructionLineValue);
  const wz::SkillLevelData data = entry->GetLevelData(area.level);
  const SkillBurn burn = MakeRuneBurn(area.skill_id, data, 1);
  if (line <= 0 || burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const mob::BurnedInfo info = MakeLineBurn(area.owner_id, burn, line, now);
  const auto max_burns = static_cast<size_t>(std::max(data.mob_count(), 1));
  const std::chrono::seconds interval{burn.interval_seconds};
  size_t burned = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (burned >= max_burns) {
      break;
    }
    if (mob.dead() || !area.rect.ContainsMob(mob) ||
        mob.FindBurn(area.owner_id, area.skill_id, now) != nullptr ||
        !field.affected_area_pool().TakeDotHit(area.id, mob.object_id(),
                                               interval, now)) {
      continue;
    }
    std::ignore = field.SetMobBurned(mob.object_id(), info, now);
    ++burned;
  }
}

}  // namespace lonems::game::skill
