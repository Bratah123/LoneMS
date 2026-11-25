#include "game/skill/explorer/magician/wizard_thunder_cold.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// MobStat +4 aDamagedElemAttr index of the I letter
constexpr size_t kIceElementAttr = 1;
// aDamagedElemAttr value of a mob immune to the element
constexpr int32_t kElemAttrImmune = 1;
// ChillingStep n, which only GetRemainTime and the toggle test for nonzero
constexpr int32_t kChillingStepActive = 1;
// The 2201009 SkillValues slots of a teleport whose tile waits for its landing
constexpr size_t kChillingStepFromXValue = 0;
constexpr size_t kChillingStepFromYValue = 1;
constexpr size_t kChillingStepDeadlineValue = 2;

// Frozen Orb's time is the orb's life in ms, so its freeze time is subTime
[[nodiscard]] std::chrono::seconds GetIceStackTime(
    const int32_t skill_id, const wz::SkillLevelData& data) {
  return std::chrono::seconds(
      skill_id == SkillIdValue(SkillId::kArchmageThunderColdFrozenOrb)
          ? data.sub_time()
          : data.time());
}

[[nodiscard]] bool IsIceImmune(const mob::Mob& mob) {
  return combat::MakeCalcDamageMob(mob.mob_template(), mob.max_hp(), false)
             .damaged_elem_attr[kIceElementAttr] == kElemAttrImmune;
}

[[nodiscard]] field::AffectedAreaRect UniteRects(
    const field::AffectedAreaRect& first,
    const field::AffectedAreaRect& second) {
  return {.left = std::min(first.left, second.left),
          .top = std::min(first.top, second.top),
          .right = std::max(first.right, second.right),
          .bottom = std::max(first.bottom, second.bottom)};
}

// The tile covers the teleport from its start to the landing, padded by lt / rb
void CreateChillingStepArea(user::User& user, const wz::SkillEntry& skill,
                            const int32_t level, const field::FieldPoint from) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead() || level <= 0) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const user::FieldPosition& to = user.position();
  const bool left = (to.move_action & 1) != 0;
  const std::optional<field::AffectedAreaRect> start =
      field::MakeSkillRect(data, from, left);
  const std::optional<field::AffectedAreaRect> end =
      field::MakeSkillRect(data, {.x = to.x, .y = to.y}, left);
  if (!start || !end || data.time() <= 0) {
    return;
  }
  field::AffectedAreaPool& areas = field->affected_area_pool();
  if (areas.CountOwned(user.character_id(), skill.skill_id()) >=
      kMaxChillingStepAreas) {
    if (const std::optional<field::ObjectId> oldest =
            areas.FindOldestOwned(user.character_id(), skill.skill_id())) {
      areas.Remove(*oldest, false, field->user_pool());
    }
  }
  const field::AffectedAreaClock::time_point now =
      field::AffectedAreaClock::now();
  field::AffectedArea area;
  area.owner_id = user.character_id();
  area.skill_id = skill.skill_id();
  area.level = static_cast<uint8_t>(level);
  area.rect = UniteRects(*start, *end);
  area.x = to.x;
  area.y = to.y;
  area.created = now;
  area.expires = now + std::chrono::seconds(data.time());
  std::ignore = areas.Create(area, field->user_pool());
}

}  // namespace

bool IsIceStackSkill(const int32_t skill_id) {
  return std::ranges::contains(kIceStackSkills, skill_id, SkillIdValue);
}

bool AddIceStack(field::Field& field, const uint32_t mob_id,
                 const int32_t skill_id, const wz::SkillLevelData& data,
                 const field::FieldClock::time_point now) {
  const mob::Mob* mob = field.mob_pool().Find(mob_id);
  const std::chrono::seconds time = GetIceStackTime(skill_id, data);
  if (mob == nullptr || mob->dead() || time.count() <= 0 || IsIceImmune(*mob)) {
    return false;
  }
  const mob::MobTemporaryStatEntry* slow =
      mob->GetTemporaryStat(mob::MobStatFlag::kSpeed);
  const int32_t held =
      slow != nullptr && slow->expire > now && IsIceStackSkill(slow->reason)
          ? slow->extra[mob::kIceCountExtra]
          : 0;
  const int32_t count = std::clamp(held + 1, 1, constants::kMaxIceStacks);
  mob::MobTemporaryStatEntry stack{
      .stat = mob::MobStatFlag::kSpeed,
      .value = std::max(data.v(), data.s() * count),
      .reason = skill_id,
      .expire = now + time};
  stack.extra[mob::kIceCountExtra] = count;
  return field.SetMobTemporaryStat(mob_id, std::span(&stack, 1), now);
}

void AddIceStacks(const user::User& user, const int32_t skill_id,
                  const wz::SkillLevelData& data,
                  const combat::AttackResult& result) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      return;
    }
    if (!target.killed && target.damage > 0) {
      std::ignore = AddIceStack(*field, target.mob_id, skill_id, data, now);
    }
  }
}

LONEMS_ATTACK_HANDLER(SkillId::kWizardThunderColdColdBeam) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// The CP 109 hits of its tiles, after the generic area checks
LONEMS_ATTACK_HANDLER(SkillId::kWizardThunderColdChillingStep) {
  AddIceStacks(user, request.skill_id, skill, result);
}

// DoActiveSkill 0x154B2B0 sends CP 230 instead while ChillingStep n is set
LONEMS_SKILL_HANDLER(SkillId::kWizardThunderColdChillingStep) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry step =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kChillingStep,
                             kChillingStepActive, skill, level, now);
  HoldUntilToggledOff(step, now);
  step.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&step, 1));
}

// The client never makes the tile: prop on each teleport while the toggle runs
LONEMS_SKILL_EVENT(SkillId::kWizardThunderColdChillingStep,
                   SkillEvent::kTeleported) {
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead() ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kChillingStep) != skill.skill_id() ||
      !RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(skill.skill_id(), kChillingStepFromXValue,
                                  event.teleported.from_x) &&
      user.skills().SetSkillValue(skill.skill_id(), kChillingStepFromYValue,
                                  event.teleported.from_y) &&
      user.skills().SetSkillValue(
          skill.skill_id(), kChillingStepDeadlineValue,
          util::NowSteadyMillis() + kChillingStepLandingWait.count());
}

// The move path after the CP 229 brings the landing, so the tile waits for it
LONEMS_SKILL_EVENT(SkillId::kWizardThunderColdChillingStep,
                   SkillEvent::kFieldTick) {
  if (!user.skills().skill_values().Has(skill.skill_id())) {
    return;
  }
  const int64_t deadline = user.skills().skill_values().Get(
      skill.skill_id(), kChillingStepDeadlineValue);
  const field::FieldPoint from{
      .x = static_cast<int32_t>(user.skills().skill_values().Get(
          skill.skill_id(), kChillingStepFromXValue)),
      .y = static_cast<int32_t>(user.skills().skill_values().Get(
          skill.skill_id(), kChillingStepFromYValue))};
  const bool landed =
      user.position().x != from.x || user.position().y != from.y;
  if (deadline != 0 && !landed && util::NowSteadyMillis() < deadline) {
    return;
  }
  user.skills().ClearSkillValues(skill.skill_id());
  if (deadline != 0) {
    CreateChillingStepArea(user, skill, level, from);
  }
}

// A teleport whose landing never came before a field change makes no tile
LONEMS_SKILL_EVENT(SkillId::kWizardThunderColdChillingStep,
                   SkillEvent::kEnterField) {
  if (user.skills().skill_values().Has(skill.skill_id())) {
    user.skills().ClearSkillValues(skill.skill_id());
  }
}

}  // namespace lonems::game::skill
