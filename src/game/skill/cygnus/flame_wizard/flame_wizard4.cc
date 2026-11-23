#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/combat/grenade.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/skill/cygnus/cygnus.h"
#include "game/skill/cygnus/flame_wizard/flame_wizard.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// A follow-up may come this long after its source's window ends
constexpr std::chrono::milliseconds kFollowUpSlack{1000};

// Burning Conduit's rect is symmetric, so the facing never moves it
constexpr bool kConduitLeft = false;

constexpr int32_t kFlameBarrier =
    SkillIdValue(SkillId::kFlameWizard4FlameBarrier1003);
constexpr int32_t kDragonBlaze =
    SkillIdValue(SkillId::kFlameWizard4DragonBlaze1054);
// get_cooltime_checkskill 0xD03720: both spirits share the key's cooltime
constexpr int32_t kFiresOfCreation =
    SkillIdValue(SkillId::kFlameWizard4FiresOfCreation1004);

[[nodiscard]] std::optional<std::string_view> CheckFlameSpirit(
    const user::User& user) {
  if (user.skills().IsSkillCoolingDown(kFiresOfCreation,
                                       std::chrono::steady_clock::now())) {
    return std::string_view("Fires of Creation is cooling down");
  }
  return std::nullopt;
}

// The spirit's IgnoreDEF y on the caster while it is out
void ApplyFlameSpirit(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  if (user.summoned().FindSummoned(skill.skill_id()) == nullptr) {
    return;
  }
  if (const wz::SkillEntry* key =
          wz::SkillInfo::Get().GetSkill(kFiresOfCreation)) {
    std::ignore = user.skills().TakeSkillCooltime(
        *key, level, std::chrono::steady_clock::now());
  }
  for (const SkillId other : kFlameSpiritSkills) {
    if (SkillIdValue(other) != skill.skill_id() &&
        user.summoned().RemoveSummoned(SkillIdValue(other),
                                       summoned::SummonedLeaveType::kDefault)) {
      user.buffs().ResetTemporaryStat(SkillIdValue(other));
    }
  }
  static constexpr std::array<SkillStat, 1> kRows = {{
      {CharacterTemporaryStat::kIndieIgnoreMobpdpR, wz::SkillField::kY},
  }};
  SetSkillStats(user, skill, level, kRows);
}

void EndFlameSpirit(user::User& user, const wz::SkillEntry& skill) {
  if (user.summoned().FindSummoned(skill.skill_id()) == nullptr) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
  }
}

}  // namespace

// CGrenade::Update 0x8DA3C0 chains it off the live 12121001 every 1000 ms
LONEMS_ATTACK_GATE(SkillId::kFlameWizard4BlazingExtinction11) {
  const std::optional<combat::Grenade> grenade = user.combat().TakeGrenadeChain(
      request.skill_id,
      request.has_attack_point ? std::optional<int32_t>(request.point_x)
                               : std::nullopt,
      now);
  if (!grenade) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no live Blazing Extinction whose chain is due"};
  }
  user.combat().SetAttackOrigin(request.skill_id,
                                {.x = static_cast<int16_t>(grenade->x),
                                 .y = static_cast<int16_t>(grenade->y)},
                                combat::GetGrenadeReachX(*grenade, now));
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard4FiresOfCreation13) {
  return CheckFlameSpirit(user);
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard4FiresOfCreation14) {
  return CheckFlameSpirit(user);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard4FiresOfCreation13) {
  ApplyFlameSpirit(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard4FiresOfCreation14) {
  ApplyFlameSpirit(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard4FiresOfCreation13,
                   SkillEvent::kSummonedRemoved) {
  EndFlameSpirit(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard4FiresOfCreation14,
                   SkillEvent::kSummonedRemoved) {
  EndFlameSpirit(user, skill);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard4BurningConduit) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> earlier =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*earlier, false, field->user_pool());
  }
  std::ignore = pool.CreateSkillArea(
      user.character_id(), skill, level, *request.point, kConduitLeft,
      std::nullopt, field::AffectedAreaClock::now(), field->user_pool());
}

// OnTemporaryStatChanged_FlameWizard 0x1412FD0: one 12120012 per barrier set
LONEMS_SKILL_HANDLER(SkillId::kFlameWizard4FlameBarrier1003) {
  static constexpr std::array<SkillStat, 1> kRows = {{
      {CharacterTemporaryStat::kDamageReduce, wz::SkillField::kX},
  }};
  SetSkillStats(user, skill, level, kRows);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  combat::OpenFollowUpAttack(
      user, kFlameBarrier, SkillIdValue(SkillId::kFlameWizard4FlameBarrier12),
      std::chrono::seconds(data.time()) + kFollowUpSlack);
}

LONEMS_ATTACK_GATE(SkillId::kFlameWizard4FlameBarrier12) {
  return combat::TakeAddAttack(user, kFlameBarrier, request.skill_id, now);
}

// OnKeyDownSkillEnd 0x1503BB0 sends 12121055 with no cost after the hold
LONEMS_ATTACK_HANDLER(SkillId::kFlameWizard4DragonBlaze1054) {
  combat::OpenFollowUpAttack(
      user, kDragonBlaze, SkillIdValue(SkillId::kFlameWizard4DragonBlaze1055),
      std::chrono::seconds(skill.time()) + kFollowUpSlack);
}

LONEMS_ATTACK_GATE(SkillId::kFlameWizard4DragonBlaze1055) {
  return combat::TakeAddAttack(user, kDragonBlaze, request.skill_id, now);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard4GloryOfTheGuardians) {
  ApplyGloryOfTheGuardians(user, skill, level);
}

}  // namespace lonems::game::skill
