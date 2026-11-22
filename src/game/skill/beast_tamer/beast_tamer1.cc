#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>

#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/area_dot_request.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/beast_tamer/beast_tamer_bear.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// SendCreateAreaDotRequest 0x149E800 sends one CP 146 per accepted attack
constexpr int64_t kBeastAreaDotRequestsPerAttack = 1;

// Bear 3.5 Hit's SkillValues hold the ticket Paw Swipe 3 opens
constexpr int32_t kBearPawSwipeChainKey =
    SkillIdValue(SkillId::kBeastTamerBear35Hit);

void StunDeepBreathTargets(const user::User& user,
                           const combat::AttackRequest& request,
                           const wz::SkillLevelData& skill,
                           const combat::AttackResult& result) {
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kSkillMobStatusActive,
                                        .reason = request.skill_id,
                                        .expire = {}};
  SetHitMobStatus(
      user, result, std::span(&stun, 1),
      MobStatusRoll{.prop = skill.prop() > 0 ? skill.prop() : kSkillPropAlways,
                    .seconds = skill.time(),
                    .boss_prop = skill.hc_prop(),
                    .boss_seconds = skill.hc_time()});
}

}  // namespace

void PlaceBeastAreaDots(user::User& user, const combat::AttackRequest& request,
                        const int32_t area_skill_id) {
  const stat::LearnedSkill area = user.skills().GetLearnedSkill(area_skill_id);
  if (request.area_dot || !area.learned()) {
    return;
  }
  const user::FieldPosition& at = user.position();
  const field::FieldPoint point =
      request.has_user_position
          ? field::FieldPoint{.x = request.user_x, .y = request.user_y}
          : field::FieldPoint{.x = at.x, .y = at.y};
  const std::optional<field::AffectedAreaRect> box =
      field::MakeSkillRect(area.data(), point, request.left);
  if (!box) {
    return;
  }
  PlaceHeldAreaDots(user, area_skill_id, *box, kBeastAreaDotRequestsPerAttack,
                    std::chrono::steady_clock::now());
}

// MakeAffectedAreaLayer 0x4C4CC7 draws 112000020's tile when +0x74 is set
LONEMS_AREA_DOT_REQUEST(
    SkillId::kBeastTamerMajesticTrumpet,
    {.max_own_areas = constants::kMaxOwnAreaDots,
     .rect_rule = AreaDotRectRule::kFootholdSegment,
     .option_skill_id = SkillIdValue(SkillId::kBeastTamerBillowingTrumpet)});

// TryDoingMagicAttack 0x15024AB sends CP 146 (0x149E800) before the CP 107
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamerMajesticTrumpet) {
  PlaceBeastAreaDots(user, request, request.skill_id);
}

// info mes stun: time s on a mob, hcProp percent for hcTime s on a boss
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamerDeepBreath) {
  StunDeepBreathTargets(user, request, skill, result);
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamerReallyDeepBreath) {
  StunDeepBreathTargets(user, request, skill, result);
}

// info2 mes lifting: the client lifts the mob, CalcDamage reads the stat
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamerTableFlip) {
  if (skill.time() <= 0) {
    return;
  }
  SetHitMobStat(user, result, mob::MobStatFlag::kLifting, kSkillMobStatusActive,
                request.skill_id, std::chrono::milliseconds(skill.time()),
                kSkillPropAlways, true);
}

// DoActiveAddAttackAfterSkill 0x1557640 sends 112000019 with no cost check
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamerPawSwipe3) {
  if (request.area_dot) {
    return;
  }
  combat::OpenAddAttack(user, kBearPawSwipeChainKey, request.skill_id,
                        combat::kAddAttackLinkWindow);
}

LONEMS_ATTACK_GATE(SkillId::kBeastTamerBear35Hit) {
  return combat::TakeAddAttack(user, kBearPawSwipeChainKey, request.skill_id,
                               now);
}

// Li'l Fort's summon node has no move or fly: it stands where it is cast
LONEMS_SUMMONED_TYPE(SkillId::kBeastTamerLilFort, summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

// Enrage n % 100 caps the targets, n / 100 is the rate PDamageForPvM adds
LONEMS_SKILL_HANDLER(SkillId::kBeastTamerBearAssault) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(
          CharacterTemporaryStat::kEnrage,
          data.x() * combat::kEnrageRateScale + data.mob_count(), skill, level,
          now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCr, data.z(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEnrageCrDamMin, data.y(),
                             skill, level, now),
  };
  user.buffs().SetTemporaryStat(entries);
}

// UpdateBearRebornIcon 0x149EA80 shows it ready in Bear Mode, not cooling down
LONEMS_SKILL_EVENT(SkillId::kBeastTamerBearReborn, SkillEvent::kDeath) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  if (level <= 0 || !user.dead() ||
      GetBeastTamerMode(user.buffs().temporary_stats()) !=
          BeastTamerMode::kBear ||
      user.skills().IsSkillCoolingDown(skill.skill_id(), now)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  user.combat().ReviveInPlace(skill.skill_id(), level,
                              user::kReviveFullHpPercent);
  if (user.dead()) {
    return;
  }
  user.skills().SetSkillCooltime(skill.skill_id(), data.z(), now);
  const stat::TemporaryStatClock::time_point stat_now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, stat_now);
  guard.duration_ms = data.x() * util::kMillisPerSecond32;
  guard.expire = stat_now + std::chrono::milliseconds(guard.duration_ms);
  guard.caster_only = true;
  if (guard.duration_ms > 0) {
    user.buffs().SetTemporaryStat(std::span(&guard, 1));
  }
  util::LogInfo("[Skill] {} Bear Reborn {} revived, cooling down {} s",
                user.character_id(), level, data.z());
}

}  // namespace lonems::game::skill
