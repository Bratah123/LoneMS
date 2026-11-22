#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned_handler.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Its text: Phoenix stuns for 1 second
constexpr std::chrono::seconds kPhoenixStunTime{1};

}  // namespace

LONEMS_SKILL_EVENT(SkillId::kRangerMortalBlow, SkillEvent::kAttackResolved) {
  if (level > 0 && event.attack_resolved.result != nullptr) {
    TryMortalBlow(user, skill.GetLevelData(level), skill.skill_id(),
                  *event.attack_resolved.result);
  }
}

LONEMS_SKILL_EVENT(SkillId::kRangerEvasionBoost, SkillEvent::kMobHitMissed) {
  if (level > 0) {
    SendDodgeSkillReadyOnEvasion(user, skill.skill_id(), event.mob_hit_missed);
  }
}

// CUIStatDetail::GetAbnormalityStateResistantTotal: x per stack, x * n <= 100
LONEMS_SKILL_EVENT(SkillId::kRangerFocusedFury, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (level <= 0 || result == nullptr || user.dead() ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.damage > 0;
                           }) ||
      user.skills().IsSkillCoolingDown(skill.skill_id(),
                                       std::chrono::steady_clock::now())) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.x() <= 0) {
    return;
  }
  const stat::TemporaryStatEntry* held = user.buffs().temporary_stats().Get(
      CharacterTemporaryStat::kBowMasterConcentration);
  const int32_t stacks =
      held != nullptr && held->reason == skill.skill_id() ? held->value : 0;
  const int32_t raised = std::min(stacks + 1, util::kPercent32 / data.x());
  stat::TemporaryStatEntry next = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBowMasterConcentration, raised, skill, level,
      stat::TemporaryStatClock::now());
  next.caster_only = true;
  user.buffs().SetTemporaryStat(std::span(&next, 1));
  // DecodeForRemote skips the stat, so the field sees each stack as a cast
  if (raised > stacks && user.field() != nullptr) {
    user.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillUse(
            user.character_id(), skill.skill_id(),
            user.character_data().character_stat().level, level, {}),
        &user);
  }
}

// Its text: resisting a status ends the stacks and starts the cooltime
LONEMS_SKILL_EVENT(SkillId::kRangerFocusedFury, SkillEvent::kDiseaseResisted) {
  if (level <= 0 || user.buffs().temporary_stats().GetReason(
                        CharacterTemporaryStat::kBowMasterConcentration) !=
                        skill.skill_id()) {
    return;
  }
  user.buffs().ResetTemporaryStat(skill.skill_id());
  user.skills().SetSkillCooltime(skill.skill_id(),
                                 skill.GetLevelData(level).cooltime(),
                                 std::chrono::steady_clock::now());
  util::LogDebug("[Skill] {} Focused Fury ended by resisting mob skill {}",
                 user.character_id(), event.disease_resisted.mob_skill_id);
}

// SecondaryStat::GetPAD 0xD0C610 adds n, GetPDD / GetMDD scale by 100 - extra 0
LONEMS_SKILL_HANDLER(SkillId::kRangerRecklessHuntBow) {
  if (ToggleOffBuff(user, skill.skill_id())) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  ApplyRecklessHunt(user, skill, level, data.pad_x(), data.x(),
                    data.indie_dam_r());
}

LONEMS_ATTACK_HANDLER(SkillId::kRangerFlameSurge) {
  BurnHitMobs(user, result,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = skill.attack_count(),
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0});
}

LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kRangerPhoenix,
                               SkillId::kRangerPhoenix) {
  SetHitMobStat(user, result, mob::MobStatFlag::kStun, kSkillMobStatusActive,
                summoned.skill_id(), kPhoenixStunTime, skill.prop(), false);
}

}  // namespace lonems::game::skill
