#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/area_dot_request.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/beast_tamer/beast_tamer_bear.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Leopard Hide's text: it restores at most 10 % of max HP per attack
constexpr int64_t kLeopardHideMaxHealPercent = 10;

// Macho Incarnate's SkillValues hold the ticket Macho Slam opens
constexpr int32_t kMachoSlamChainKey =
    SkillIdValue(SkillId::kBeastTamer2MachoIncarnate);

// CTemporaryStatView keys the icon by reason, an IndieDamR of 0 adds nothing
constexpr int32_t kBroAttackIconIndieDamR = 0;

[[nodiscard]] bool InSnowLeopardMode(const user::User& user) {
  return GetBeastTamerMode(user.buffs().temporary_stats()) ==
         BeastTamerMode::kSnowLeopard;
}

[[nodiscard]] bool HoldsBroAttackWindow(const user::User& user,
                                        const int32_t skill_id) {
  return std::ranges::any_of(user.buffs().temporary_stats().entries(),
                             [skill_id](const stat::TemporaryStatEntry& entry) {
                               return entry.stat ==
                                          CharacterTemporaryStat::kIndieDamR &&
                                      entry.reason == skill_id;
                             });
}

// get_cooltime_checkskill 0xD03720 gates 112100012 on 112101007's cooltime
void ShareThunderDashCooltime(user::User& user) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int64_t left =
      std::chrono::ceil<std::chrono::seconds>(
          user.skills().SkillCooltimeLeft(
              SkillIdValue(SkillId::kBeastTamer2AdvancedThunderDash), now))
          .count();
  if (left > 0) {
    user.skills().SetSkillCooltime(
        SkillIdValue(SkillId::kBeastTamer2ThunderDash),
        util::ClampToInt32(left), now);
  }
}

}  // namespace

LONEMS_AREA_DOT_REQUEST(SkillId::kBeastTamer2ThunderTrail,
                        {.max_own_areas = constants::kMaxOwnAreaDots,
                         .rect_rule = AreaDotRectRule::kFootholdSegment});

// TryDoingMeleeAttack 0x14E9989 sends the dash's CP 146 before its CP 105
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer2ThunderDash) {
  PlaceBeastAreaDots(user, request,
                     SkillIdValue(SkillId::kBeastTamer2ThunderTrail));
}

LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer2AdvancedThunderDash) {
  ShareThunderDashCooltime(user);
  PlaceBeastAreaDots(user, request,
                     SkillIdValue(SkillId::kBeastTamer2ThunderTrail));
}

// DoActiveAddAttackAfterSkill 0x1557640 sends 112100006 with no cost check
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer2MachoSlam) {
  if (request.area_dot) {
    return;
  }
  combat::OpenAddAttack(user, kMachoSlamChainKey, request.skill_id,
                        combat::kAddAttackLinkWindow);
}

LONEMS_ATTACK_GATE(SkillId::kBeastTamer2MachoIncarnate) {
  return combat::TakeAddAttack(user, kMachoSlamChainKey, request.skill_id, now);
}

// info2 mes stun: prop percent for time s, never a boss (it has no hcProp)
LONEMS_ATTACK_HANDLER(SkillId::kBeastTamer2MachoIncarnate) {
  const mob::MobTemporaryStatEntry stun{.stat = mob::MobStatFlag::kStun,
                                        .value = kSkillMobStatusActive,
                                        .reason = request.skill_id,
                                        .expire = {}};
  SetHitMobStatus(user, result, std::span(&stun, 1),
                  MobStatusRoll{.prop = skill.prop(), .seconds = skill.time()});
}

// Its text: prop percent of attacks heal x percent of the damage
LONEMS_SKILL_EVENT(SkillId::kBeastTamer2LeopardHide,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || attack.result == nullptr || field == nullptr ||
      user.dead() || !InSnowLeopardMode(user)) {
    return;
  }
  const int64_t damage = SumAttackDamage(*attack.result);
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (damage <= 0 || !RollSkillProp(*field, data.prop())) {
    return;
  }
  const int64_t max_hp = user.stat().basic_stat().mhp;
  const int64_t room = max_hp - user.character_data().character_stat().hp;
  const int64_t heal =
      std::min({damage * data.x() / util::kPercent,
                max_hp * kLeopardHideMaxHealPercent / util::kPercent, room});
  if (heal > 0) {
    user.stat().IncHp(util::ClampToInt32(heal));
  }
}

// Its text: z percent per hit mob to die at once, never a boss
LONEMS_SKILL_EVENT(SkillId::kBeastTamer2DeadlyFangs,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  if (level <= 0 || attack.result == nullptr || field == nullptr ||
      !InSnowLeopardMode(user)) {
    return;
  }
  const int32_t chance = skill.GetLevelData(level).z();
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        mob->IsBossMob() || !RollSkillProp(*field, chance)) {
      continue;
    }
    std::ignore = field->KillMob(user, target.mob_id, now);
    if (user.field() != field) {
      return;
    }
  }
}

// DoActiveSkill 0x1553A40 casts it through DoActiveSkill_StatChange
LONEMS_SKILL_BUFF(SkillId::kBeastTamer2BroAttack,
                  {CharacterTemporaryStat::kIndieDamR, kBroAttackIconIndieDamR})

// The baby leopards walk about the mob they appear at
LONEMS_SUMMONED_TYPE(SkillId::kBeastTamer2BroAttack,
                     summoned::MoveAbility::kWalkRandom,
                     summoned::AssistType::kAttack);

// Its text: prop percent of attacks bring a baby leopard for x s
LONEMS_SKILL_EVENT(SkillId::kBeastTamer2BroAttack,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  field::Field* field = user.field();
  if (level <= 0 || attack.result == nullptr || field == nullptr ||
      user.dead() || !InSnowLeopardMode(user) ||
      !HoldsBroAttackWindow(user, skill.skill_id()) ||
      std::cmp_greater_equal(field->summoned_pool().CountOwned(
                                 user.character_id(), skill.skill_id()),
                             constants::kMaxBabyLeopards)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::span<const combat::AttackTargetResult> hits =
      attack.result->target_list();
  const auto target = std::ranges::find_if(
      hits, [field](const combat::AttackTargetResult& hit) {
        const mob::Mob* mob = field->mob_pool().Find(hit.mob_id);
        return hit.damage > 0 && mob != nullptr && !mob->dead();
      });
  if (target == hits.end() || !RollSkillProp(*field, data.prop())) {
    return;
  }
  const mob::Mob* mob = field->mob_pool().Find(target->mob_id);
  if (mob == nullptr) {
    return;
  }
  const summoned::SummonedPosition at{
      .x = mob->x(),
      .y = mob->y(),
      .foothold = static_cast<uint16_t>(std::max<int16_t>(mob->foothold(), 0)),
      .left = user.position().move_action % 2 != 0};
  const summoned::Summoned* leopard =
      user.summoned().AddSummoned(skill, level, at);
  if (leopard == nullptr || user.field() != field) {
    return;
  }
  if (summoned::Summoned* owned = field->summoned_pool().Find(leopard->id())) {
    owned->SetExpire(summoned::SummonedClock::now() +
                     std::chrono::seconds(data.x()));
  }
}

}  // namespace lonems::game::skill
