#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/cygnus/cygnus.h"
#include "game/skill/cygnus/night_walker/night_walker.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// ShadowIllusion n, which only the buff icon reads
constexpr int32_t kShadowIllusionActive = 1;
// The 14121003 slot: mobs hit toward the next bat
constexpr size_t kDarkOmenHitValue = 0;

constexpr int32_t kShadowIllusion =
    SkillIdValue(SkillId::kNightWalker4ShadowIllusion1054);
// is_user_clone_summoned_skill 0x8D7DC0: the three Shadow Illusion clones
constexpr std::array<SkillId, 3> kShadowIllusionClones = {
    SkillId::kNightWalker4ShadowIllusion1054,
    SkillId::kNightWalker4ShadowIllusion1055,
    SkillId::kNightWalker4ShadowIllusion1056,
};

void RemoveShadowIllusionClones(user::User& user) {
  for (const SkillId clone : kShadowIllusionClones) {
    std::ignore = user.summoned().RemoveSummoned(
        SkillIdValue(clone), summoned::SummonedLeaveType::kDefault);
  }
}

}  // namespace

// CSummoned::Update 0xD63A60 attacks in place every subTime ms
LONEMS_SUMMONED_TYPE(SkillId::kNightWalker4DarkOmen,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

// Its text: a Shadow Bat per x mobs hit
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kNightWalker4DarkOmen,
                               SkillId::kNightWalker4DarkOmen) {
  const auto hits = static_cast<int64_t>(std::ranges::count_if(
      result.target_list(), [](const combat::AttackTargetResult& target) {
        return target.damage > 0;
      }));
  const int32_t per_bat = std::max(skill.x(), 1);
  const int32_t dark_omen = SkillIdValue(SkillId::kNightWalker4DarkOmen);
  int64_t counted =
      user.skills().skill_values().Get(dark_omen, kDarkOmenHitValue) + hits;
  while (counted >= per_bat) {
    counted -= per_bat;
    if (!SummonShadowBat(user)) {
      break;
    }
  }
  std::ignore = user.skills().SetSkillValue(
      dark_omen, kDarkOmenHitValue, std::min<int64_t>(counted, per_bat - 1));
}

// Its text: binds bosses too, a second off the cooltime per y mobs hit
LONEMS_ATTACK_HANDLER(SkillId::kNightWalker4ShadowStitch) {
  SetHitMobStat(user, result, mob::MobStatFlag::kFreeze, kSkillMobStatusActive,
                request.skill_id, std::chrono::seconds(skill.time()),
                kSkillPropAlways, true);
  const auto hits = static_cast<int32_t>(std::ranges::count_if(
      result.target_list(), [](const combat::AttackTargetResult& target) {
        return target.damage > 0;
      }));
  const int32_t cut = hits / std::max(skill.y(), 1);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const auto left = static_cast<int32_t>(
      std::chrono::ceil<std::chrono::seconds>(
          user.skills().SkillCooltimeLeft(request.skill_id, now))
          .count());
  if (cut > 0 && left > 0) {
    user.skills().SetSkillCooltime(request.skill_id, std::max(left - cut, 0),
                                   now);
  }
}

// TryDoingDominion 0x1497370 reads n as its bat interval in ms
LONEMS_ATTACK_HANDLER(SkillId::kNightWalker4Dominion) {
  const stat::LearnedSkill dominion =
      user.skills().GetLearnedSkill(request.skill_id);
  if (!dominion.learned()) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const wz::SkillEntry& entry = *dominion.entry;
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, entry, dominion.level, now);
  guard.duration_ms = skill.y();
  guard.expire = now + std::chrono::milliseconds(guard.duration_ms);
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDominion, skill.x(),
                             entry, dominion.level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieStance,
                             skill.indie_stance(), entry, dominion.level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCr, skill.indie_cr(),
                             entry, dominion.level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             skill.indie_dam_r(), entry, dominion.level, now),
      guard,
  };
  user.buffs().SetTemporaryStat(entries);
}

// The client sends one cast after CP 506 took 14121055 and 14121056
LONEMS_SUMMONED_CAST(SkillId::kNightWalker4ShadowIllusion1054) {
  summoned::SummonedCast cast;
  std::ignore = user.summoned().RemoveSummoned(
      SkillIdValue(SkillId::kNightWalker3DarkServant),
      summoned::SummonedLeaveType::kDefault);
  RemoveShadowIllusionClones(user);
  for (const SkillId clone : kShadowIllusionClones) {
    cast.skill_ids[cast.count++] = SkillIdValue(clone);
  }
  return cast;
}

LONEMS_SUMMONED_TYPE(SkillId::kNightWalker4ShadowIllusion1054,
                     summoned::MoveAbility::kWalkClone,
                     summoned::AssistType::kNone);
LONEMS_SUMMONED_TYPE(SkillId::kNightWalker4ShadowIllusion1055,
                     summoned::MoveAbility::kWalkClone,
                     summoned::AssistType::kNone);
LONEMS_SUMMONED_TYPE(SkillId::kNightWalker4ShadowIllusion1056,
                     summoned::MoveAbility::kWalkClone,
                     summoned::AssistType::kNone);

LONEMS_SKILL_HANDLER(SkillId::kNightWalker4ShadowIllusion1054) {
  const int32_t servant = SkillIdValue(SkillId::kNightWalker3DarkServant);
  if (user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kShadowServant) == servant) {
    user.buffs().ResetTemporaryStat(servant);
  }
  static constexpr std::array<SkillStat, 1> kRows = {{
      {CharacterTemporaryStat::kShadowIllusion, kShadowIllusionActive},
  }};
  SetSkillStats(user, skill, level, kRows);
}

// is_cancelable_buff_skill 0xC79D20: a CP 230 ends the clones too
LONEMS_SKILL_EVENT(SkillId::kNightWalker4ShadowIllusion1054,
                   SkillEvent::kTemporaryStatEnded) {
  RemoveShadowIllusionClones(user);
}

LONEMS_SKILL_EVENT(SkillId::kNightWalker4ShadowIllusion1054,
                   SkillEvent::kSummonedRemoved) {
  if (user.summoned().FindSummoned(kShadowIllusion) == nullptr &&
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kShadowIllusion) == kShadowIllusion) {
    user.buffs().ResetTemporaryStat(kShadowIllusion);
  }
}

LONEMS_SKILL_HANDLER(SkillId::kNightWalker4GloryOfTheGuardians) {
  ApplyGloryOfTheGuardians(user, skill, level);
}

}  // namespace lonems::game::skill
