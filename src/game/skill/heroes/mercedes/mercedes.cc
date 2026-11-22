#include "game/skill/heroes/mercedes/mercedes.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <span>
#include <tuple>

#include "game/combat/add_attack.h"
#include "game/combat/damage_replay.h"
#include "game/constants/job/mercedes_constants.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/stat/character_temporary_stat.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

bool HasIgnisRoar(const user::User& user) {
  return std::ranges::any_of(
      user.buffs().temporary_stats().entries(), [](const auto& entry) {
        return entry.stat == CharacterTemporaryStat::kIndiePAD &&
               entry.reason == SkillIdValue(SkillId::kMercedes3IgnisRoar);
      });
}

void GrantMercedesSkills(user::User& user) {
  for (const SkillId id : constants::kMercedesCreationSkills) {
    const bool tutorial = id == SkillId::kUnknownMercedesJrSkill1166 ||
                          id == SkillId::kUnknownMercedesJrSkill1181;
    if ((!tutorial || JobOf(user) == job::JobId(job::Job::kMercedesJr)) &&
        !user.skills().GetLearnedSkill(SkillIdValue(id)).learned()) {
      std::ignore = user.skills().TeachSkill(SkillIdValue(id), 1, std::nullopt);
    }
  }
}

}  // namespace

LONEMS_JOB_EVENT(job::JobScope::Predicate(&job::IsMercedesJob),
                 job::JobEvent::kJobChanged) {
  GrantMercedesSkills(user);
}

LONEMS_SKILL_EVENT(SkillId::kMercedesJrElvenGrace, SkillEvent::kEnterField) {
  user.skills().ClearSkillValues(SkillIdValue(SkillId::kMercedes2RisingRush));
  user.skills().ClearSkillValues(SkillIdValue(SkillId::kMercedes3IgnisRoar));
}

LONEMS_SKILL_EVENT(SkillId::kMercedesJrElvenGrace, SkillEvent::kDeath) {
  user.skills().ClearSkillValues(SkillIdValue(SkillId::kMercedes2RisingRush));
  user.skills().ClearSkillValues(SkillIdValue(SkillId::kMercedes3IgnisRoar));
  user.combat().ClearFreshMobStatuses();
}

LONEMS_SKILL_EVENT(SkillId::kMercedesJrElvenGrace,
                   SkillEvent::kAttackResolved) {
  if (!job::IsMercedesJob(JobOf(user))) {
    return;
  }
  const auto& attack = event.attack_resolved;
  if (attack.skill_id ==
          SkillIdValue(SkillId::kMercedes2FinalAttackDualBowguns) ||
      attack.skill_id == SkillIdValue(SkillId::kMercedes4AdvancedFinalAttack)) {
    return;
  }
  const auto now = stat::TemporaryStatClock::now();
  const bool linked = combat::TakeAddAttackLink(
      user, SkillIdValue(SkillId::kMercedes2RisingRush), attack.skill_id, now);
  if (linked) {
    const auto roar = user.skills().GetLearnedSkill(
        SkillIdValue(SkillId::kMercedes3IgnisRoar));
    if (roar.learned() && HasIgnisRoar(user)) {
      const auto data = roar.data();
      const int32_t previous = user.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kAddAttackCount);
      std::ignore = user.skills().SetSkillValue(
          roar.entry->skill_id(), kIgnisPreviousStackValue, previous);
      std::ignore = user.skills().SetSkillValue(
          roar.entry->skill_id(), kIgnisPreviousStackDeadline,
          util::SteadyMillis(now + combat::kAddAttackLinkWindow));
      auto entry = MakeSkillTemporaryStat(
          CharacterTemporaryStat::kAddAttackCount,
          std::min(previous + 1, data.y()), *roar.entry, roar.level, now);
      entry.duration_ms = data.sub_time() * util::kMillisPerSecond32;
      entry.expire = now + std::chrono::milliseconds(entry.duration_ms);
      entry.extra[0] = data.y();
      entry.extra[1] = data.x();
      user.buffs().SetTemporaryStat(std::span(&entry, 1));
    }
    for (const SkillId id : constants::kLinkCooltimeCutSkills) {
      user.skills().CutSkillCooltime(SkillIdValue(id),
                                     constants::kLinkCooltimeCut, now);
    }
  }
  combat::NoteAddAttackLink(user, SkillIdValue(SkillId::kMercedes2RisingRush),
                            wz::SkillInfo::Get().GetSkill(attack.skill_id),
                            now);
}

LONEMS_SKILL_EVENT(SkillId::kMercedes3IgnisRoar,
                   SkillEvent::kTemporaryStatEnded) {
  if (!HasIgnisRoar(user)) {
    user.buffs().ResetTemporaryStatByStat(
        CharacterTemporaryStat::kAddAttackCount);
  }
  user.skills().ClearSkillValues(skill.skill_id());
}

LONEMS_REPLAY_VARIANTS(SkillId::kMercedes3IgnisRoar) {
  const int32_t id = SkillIdValue(SkillId::kMercedes3IgnisRoar);
  if (user.skills().skill_values().Get(id, kIgnisPreviousStackDeadline) <
          util::NowSteadyMillis() ||
      !HasIgnisRoar(user) || input.request == nullptr) {
    return;
  }
  const auto previous = static_cast<int32_t>(
      user.skills().skill_values().Get(id, kIgnisPreviousStackValue));
  auto variant = combat::MakeAddAttackCountVariant(input, user, previous);
  variant.proven_skill_id = id;
  variant.check_on_match = true;
  std::ignore = combat::AddReplayVariant(input, variant);
}

}  // namespace lonems::game::skill
