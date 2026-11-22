#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/shade_constants.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/quest/quest_demand.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/heroes/shade/shade.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// IsSetPreReviveOnce 0x40CB20 tests n for nonzero, then r
constexpr int32_t kCloseCallArmed = 1;

constexpr auto kShadeBeginnerSkills = std::to_array<SkillId>({
    SkillId::kHiddenJrFoxTrot,
    SkillId::kHiddenJrSpiritBond1,
});

// UpdateSelfStatChange 0x1496990 arms it every 500 ms until r is set
std::optional<std::string_view> CheckCloseCallArmed(const user::User& user,
                                                    const int32_t skill_id) {
  if (user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kPreReviveOnce) == skill_id) {
    return std::string_view("Close Call is armed already");
  }
  return std::nullopt;
}

void ArmCloseCall(user::User& user, const wz::SkillEntry& skill,
                  const int32_t level) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry armed =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kPreReviveOnce,
                             kCloseCallArmed, skill, level, now);
  HoldUntilToggledOff(armed, now);
  armed.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&armed, 1));
}

// IsSacrosanctity 0x1410410 knows a NotDamaged of r 20050286 or 80000169
void SurviveCloseCall(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level, SkillEventData::Hit& hit) {
  if (!hit.lethal || hit.prevented || level <= 0 || HoldsSpiritWard(user) ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kPreReviveOnce) != skill.skill_id()) {
    return;
  }
  const field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || !RollSkillProp(*field, data.prop())) {
    return;
  }
  hit.prevented = true;
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now);
  guard.duration_ms = data.y() * util::kMillisPerSecond32;
  guard.expire = now + std::chrono::milliseconds(guard.duration_ms);
  guard.caster_only = true;
  if (guard.duration_ms > 0) {
    user.buffs().SetTemporaryStat(std::span(&guard, 1));
  }
  util::LogInfo("[Skill] {} Close Call {} survived a lethal hit of {}",
                user.character_id(), skill.skill_id(), hit.damage);
}

}  // namespace

void OpenShadeChain(user::User& user, const int32_t skill_id) {
  combat::OpenAddAttack(user, kShadeChainKey, skill_id, kShadeChainWindow);
}

combat::AttackGate TakeShadeChain(
    user::User& user, const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) {
  return combat::TakeAddAttack(user, kShadeChainKey, skill_id, now);
}

bool HoldsSpiritWard(const user::User& user) {
  const stat::TemporaryStatEntry* ward =
      user.buffs().temporary_stats().Get(CharacterTemporaryStat::kSpiritGuard);
  return ward != nullptr && ward->value > 0 &&
         ward->reason == SkillIdValue(SkillId::kHidden4SpiritWard);
}

// TryRegisterTeleport 0x14D15AA moves the user, the CP 229 pays the cost
LONEMS_SKILL_HANDLER(SkillId::kHiddenJrFoxTrot) {
  if (quest::GetQuestState(user.character_data(),
                           constants::kShadeFoxTrotLessonQuest) ==
          quest::QuestState::kPerform &&
      user.character_data().GetQuest(constants::kShadeFoxTrotUsedRecord) !=
          constants::kShadeFoxTrotUsedValue) {
    user.quests().SetQuestRecord(constants::kShadeFoxTrotUsedRecord,
                                 constants::kShadeFoxTrotUsedValue);
  }
  SkillEventData teleported;
  teleported.teleported = {.skill_id = skill.skill_id(),
                           .from_x = user.position().x,
                           .from_y = user.position().y};
  RunSkillEvents(user, SkillEvent::kTeleported, teleported);
}

// Its text: x% of max HP back for every attack that hits
LONEMS_SKILL_EVENT(SkillId::kHiddenJrSpiritBond1, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || user.dead() || attack.result == nullptr ||
      IsShadeFoxAtomSkill(attack.skill_id) || !IsShadeJob(JobOf(user)) ||
      std::ranges::none_of(attack.result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           })) {
    return;
  }
  const int64_t max_hp = user.stat().basic_stat().mhp;
  const int64_t missing = max_hp - user.character_data().character_stat().hp;
  const auto heal = static_cast<int32_t>(std::clamp<int64_t>(
      max_hp * skill.GetLevelData(level).x() / util::kPercent, 0, missing));
  if (heal > 0) {
    user.stat().IncHp(heal);
  }
}

LONEMS_SKILL_USE_GATE(SkillId::kHiddenJrCloseCall) {
  return CheckCloseCallArmed(user, skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kHiddenJrCloseCall) {
  ArmCloseCall(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kHiddenJrCloseCall, SkillEvent::kHit) {
  SurviveCloseCall(user, skill, level, event.hit);
}

LONEMS_SKILL_USE_GATE(SkillId::kCommonCloseCall) {
  return CheckCloseCallArmed(user, skill.skill_id());
}

LONEMS_SKILL_HANDLER(SkillId::kCommonCloseCall) {
  ArmCloseCall(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kCommonCloseCall, SkillEvent::kHit) {
  SurviveCloseCall(user, skill, level, event.hit);
}

// Fox Trot and Spirit Bond 1 past 38004, or for a Shade made off the line
LONEMS_JOB_EVENT(job::JobScope::Predicate(IsShadeJob),
                 job::JobEvent::kEnterField) {
  const auto& character = user.character_data();
  const bool lesson_open =
      quest::GetQuestState(character, constants::kShadeFoxGodQuest) !=
          quest::QuestState::kComplete &&
      quest::GetQuestState(character, constants::kShadeLineFirstQuest) !=
          quest::QuestState::kNone;
  if (JobOf(user) == job::JobId(job::Job::kHiddenJr) || lesson_open) {
    return;
  }
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (const SkillId id : kShadeBeginnerSkills) {
    const wz::SkillEntry* entry = skills.GetSkill(SkillIdValue(id));
    if (entry == nullptr || entry->max_level() <= 0 ||
        user.character_data().GetSkillRecord(SkillIdValue(id)) != nullptr) {
      continue;
    }
    std::ignore = user.skills().TeachSkill(SkillIdValue(id), entry->max_level(),
                                           std::nullopt);
  }
}

}  // namespace lonems::game::skill
