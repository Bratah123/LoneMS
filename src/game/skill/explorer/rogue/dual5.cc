#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// OnKeyDownSkillEnd 0x1503BB0: cost = tKeyDown * x / 600 * MHP / 100
constexpr int64_t kFinalCutFullGauge = 600;
// The SkillValues slot of 4341052 holding its last body attack's millis
constexpr size_t kAsuraLastHitValue = 0;
// The SkillValues slot of 4341002 holding the HP its gate priced
constexpr size_t kFinalCutCostValue = 0;

// The sent hold, never shorter than the server's own hold up to a full gauge
[[nodiscard]] int64_t GetFinalCutKeydown(
    const user::User& user, const combat::AttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  int64_t held = 0;
  if (const std::optional<combat::KeydownHold>& hold = user.keydown_hold();
      hold && hold->skill_id == request.skill_id) {
    held = std::chrono::duration_cast<std::chrono::milliseconds>(
               now - hold->started - constants::kKeydownEndAttackWindow)
               .count();
  }
  return std::max(int64_t{request.keydown},
                  std::clamp<int64_t>(held, 0, kFinalCutFullGauge));
}

[[nodiscard]] int64_t GetFinalCutHpCost(const user::User& user,
                                        const wz::SkillLevelData& data,
                                        const int64_t keydown) {
  return keydown * data.x() / kFinalCutFullGauge * user.basic_stat().mhp /
         util::kPercent;
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kDual5MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kDual5EpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kDual5HeroWill) { CureMobDiseases(user); }

// get_stance_skill_id 0xCDFA90 gives 434 this one. Stance n is prop
LONEMS_SKILL_HANDLER(SkillId::kDual5Thorns) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.prop(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEPAD, data.epad(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_EVENT(SkillId::kDual5ToxicVenom, SkillEvent::kAttackResolved) {
  ApplyToxicVenom(user, skill, level, event.attack_resolved);
}

LONEMS_ATTACK_HANDLER(SkillId::kDual5SuddenRaid) {
  BurnHitMobsOnProp(user, result,
                    SkillBurn{.skill_id = request.skill_id,
                              .lines = std::max<int32_t>(request.hit_count, 1),
                              .dot = skill.dot(),
                              .interval_seconds = skill.dot_interval(),
                              .time_seconds = skill.dot_time(),
                              .max_super_pos = 0,
                              .keep_one_hp = false},
                    {}, skill.prop(), true);
}

// 0x1503BB0 sends the release only while the cost stays below the HP
LONEMS_ATTACK_GATE(SkillId::kDual5FinalCut) {
  const int64_t cost =
      GetFinalCutHpCost(user, skill, GetFinalCutKeydown(user, request, now));
  if (int64_t{user.character_data().character_stat().hp} <= cost) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "the HP cost reaches the user's HP"};
  }
  std::ignore = user.SetSkillValue(request.skill_id, kFinalCutCostValue, cost);
  return {};
}

// Its text: HP for the hold, damage up for time, invincible for v seconds
LONEMS_ATTACK_HANDLER(SkillId::kDual5FinalCut) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  field::Field* field = user.field();
  if (entry == nullptr || field == nullptr) {
    return;
  }
  const int64_t cost =
      user.skill_values().Get(request.skill_id, kFinalCutCostValue);
  std::ignore = user.SetSkillValue(request.skill_id, kFinalCutCostValue, 0);
  if (cost > 0) {
    user.IncHp(-static_cast<int32_t>(cost));
  }
  const int32_t level = user.GetLearnedSkill(request.skill_id).level;
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry invincible =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kSkillMobStatusActive, *entry, level, now);
  const std::chrono::milliseconds invincible_time =
      std::chrono::seconds(std::max(skill.v(), 0));
  invincible.duration_ms = static_cast<int32_t>(invincible_time.count());
  invincible.expire = now + invincible_time;
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kFinalCut, skill.y(),
                             *entry, level, now),
      invincible,
  };
  user.SetTemporaryStat(entries);
  const field::FieldClock::time_point field_now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      break;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead() || mob->IsBossMob() ||
        !RollSkillProp(*field, skill.z())) {
      continue;
    }
    std::ignore = field->KillMob(user, target.mob_id, field_now);
  }
}

// UpdateRepeatSkillEffect draws the clone while WindBreakerFinal r is 4341054
LONEMS_SKILL_HANDLER(SkillId::kDual5BladeClone) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kWindBreakerFinal,
                             data.x(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// TryDoingAsura 0x1526270 body attacks every subTime while Asura n is set
LONEMS_SKILL_HANDLER(SkillId::kDual5AsuraAnger) {
  const stat::TemporaryStatEntry asura =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsura, level, skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&asura, 1));
  std::ignore = user.SetSkillValue(skill.skill_id(), kAsuraLastHitValue, 0);
}

LONEMS_ATTACK_GATE(SkillId::kDual5AsuraAnger) {
  const int64_t now_millis = util::NowSteadyMillis();
  const int64_t last =
      user.skill_values().Get(request.skill_id, kAsuraLastHitValue);
  const int64_t interval =
      int64_t{skill.sub_time()} - constants::kBodyAttackSlack.count();
  if (last != 0 && now_millis - last < interval) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "a body attack within its subTime"};
  }
  std::ignore =
      user.SetSkillValue(request.skill_id, kAsuraLastHitValue, now_millis);
  return {};
}

// DoActiveSkill 0x154B2B0 refuses it with StringPool 6927 without the mirror
LONEMS_SKILL_USE_GATE(SkillId::kDual5MirroredTarget) {
  if (user.temporary_stats().GetValue(CharacterTemporaryStat::kShadowPartner) ==
      0) {
    return std::string_view("no Mirror Image to turn into the decoy");
  }
  return std::nullopt;
}

// Its text: turns the Mirror Image into a decoy
LONEMS_SKILL_HANDLER(SkillId::kDual5MirroredTarget) {
  user.ResetTemporaryStat(
      user.temporary_stats().GetReason(CharacterTemporaryStat::kShadowPartner));
}

// Its text: Shadow Meld also triggers when the decoy is hit
LONEMS_SKILL_EVENT(SkillId::kDual5MirroredTarget, SkillEvent::kSummonedHit) {
  const stat::LearnedSkill meld =
      user.GetLearnedSkill(SkillIdValue(SkillId::kDual4ShadowMeld));
  if (meld.learned()) {
    std::ignore = TriggerShadowMeld(user, *meld.entry, meld.level);
  }
}

}  // namespace lonems::game::skill
