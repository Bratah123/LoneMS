#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/hayato_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/sengoku/hayato/hayato.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;
using stat::CharacterTemporaryStat;

// 41120010's SkillValues: the pairing state, its steady ms and the hitter
constexpr size_t kCounterStateValue = 0;
constexpr size_t kCounterTimeValue = 1;
constexpr size_t kCounterMobValue = 2;

// SetDamaged 0x150BDE3 sends the counter's CP 105 before its CP 111
enum class CounterattackState : int8_t {
  kNone = 0,
  // A CP 105 came first and waits for the countered CP 111
  kAttackSent = 1,
  // A countered CP 111 came first and waits for the CP 105
  kHitCountered = 2,
  // A CP 105 found no countered CP 111: none more until one comes
  kRefusing = 3,
};

[[nodiscard]] CounterattackState GetCounterState(const user::User& user,
                                                 const int32_t skill_id) {
  return static_cast<CounterattackState>(
      user.skill_values().Get(skill_id, kCounterStateValue));
}

[[nodiscard]] bool IsCounterFresh(const user::User& user,
                                  const int32_t skill_id,
                                  const int64_t now_ms) {
  return now_ms - user.skill_values().Get(skill_id, kCounterTimeValue) <=
         constants::kCounterattackTicketWindow.count();
}

// False when the SkillValues are full, so nothing was kept
[[nodiscard]] bool StoreCounter(user::User& user, const int32_t skill_id,
                                const CounterattackState state,
                                const int64_t now_ms, const uint32_t hitter) {
  return user.SetSkillValue(skill_id, kCounterStateValue,
                            std::to_underlying(state)) &&
         user.SetSkillValue(skill_id, kCounterTimeValue, now_ms) &&
         user.SetSkillValue(skill_id, kCounterMobValue, int64_t{hitter});
}

[[nodiscard]] bool IsLiveMob(const user::User& user, const uint32_t mob_id) {
  const field::Field* field = user.field();
  const mob::Mob* mob =
      field != nullptr ? field->mob_pool().Find(mob_id) : nullptr;
  return mob != nullptr && !mob->dead();
}

[[nodiscard]] AttackGate RefuseCounter(const std::string_view reason) {
  return AttackGate{.result = AttackGateResult::kRefuse, .reason = reason};
}

void StunHitMobs(const user::User& user, const combat::AttackResult& result,
                 const int32_t skill_id, const int32_t prop,
                 const int32_t seconds) {
  if (prop <= 0 || seconds <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(seconds)};
  SetHitMobStatus(user, result, std::span(&stun, 1), prop, false);
}

}  // namespace

// The countered CP 111 and the client's own CP 105 pair up, either first
LONEMS_ATTACK_GATE(SkillId::kHayato4Counterattack) {
  const int32_t id = request.skill_id;
  const int64_t now_ms = util::NowSteadyMillis();
  const CounterattackState state = GetCounterState(user, id);
  const bool fresh = IsCounterFresh(user, id, now_ms);
  if (state == CounterattackState::kHitCountered && fresh) {
    const auto mob_id =
        static_cast<uint32_t>(user.skill_values().Get(id, kCounterMobValue));
    const bool targeted = std::ranges::any_of(
        request.target_list(), [mob_id](const combat::AttackTarget& target) {
          return target.mob_id == mob_id;
        });
    if (!targeted && IsLiveMob(user, mob_id)) {
      return RefuseCounter("the countered mob is not among its targets");
    }
    user.ClearSkillValues(id);
    return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
  }
  if (state == CounterattackState::kAttackSent) {
    if (fresh) {
      return RefuseCounter("a second Counterattack before its countered hit");
    }
    util::LogWarn("[Hayato] {} Counterattack had no countered hit",
                  user.character_id());
    std::ignore =
        StoreCounter(user, id, CounterattackState::kRefusing, now_ms, 0);
    return RefuseCounter("the last Counterattack had no countered hit");
  }
  if (state == CounterattackState::kRefusing) {
    return RefuseCounter("no countered hit since one with none");
  }
  if (!StoreCounter(user, id, CounterattackState::kAttackSent, now_ms, 0)) {
    return RefuseCounter("no room to pair it with its countered hit");
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

// The replay passed is_powerguard_applied 0xCDFF80 for 41120010
LONEMS_SKILL_EVENT(SkillId::kHayato4Counterattack,
                   SkillEvent::kMobHitReflected) {
  const SkillEventData::MobHitReflected& hit = event.mob_hit_reflected;
  if (level <= 0 || hit.skill_id != skill.skill_id() || !hit.countered) {
    return;
  }
  const int32_t id = skill.skill_id();
  const int64_t now_ms = util::NowSteadyMillis();
  const CounterattackState state = GetCounterState(user, id);
  if (state == CounterattackState::kAttackSent) {
    if (IsCounterFresh(user, id, now_ms)) {
      user.ClearSkillValues(id);
      return;
    }
    util::LogWarn("[Hayato] {} Counterattack had no countered hit",
                  user.character_id());
  }
  // Its CP 105 came first and was refused, so it leaves no ticket
  if (state == CounterattackState::kRefusing) {
    user.ClearSkillValues(id);
    return;
  }
  std::ignore = StoreCounter(user, id, CounterattackState::kHitCountered,
                             now_ms, hit.mob_id);
}

// 41120006's t is the percent chance: damage taken -y % for time s
LONEMS_SKILL_EVENT(SkillId::kHayato4Jinsoku, SkillEvent::kMobHitMissed) {
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || user.dead() ||
      event.mob_hit_missed.damage != kEvadedHitDamage ||
      !IsHayatoJob(user.character_data().character_stat().job)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.y() <= 0 || !RollSkillProp(*field, static_cast<int32_t>(data.t()))) {
    return;
  }
  const stat::TemporaryStatEntry reduce =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamageReduce, data.y(),
                             skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&reduce, 1));
}

LONEMS_SKILL_EVENT(SkillId::kHayato4Bloodletter, SkillEvent::kAttackResolved) {
  BleedHitMobs(user, skill, level, event.attack_resolved);
}

// Its text: the Critical Rate rises by prop % for time s after the attack
LONEMS_ATTACK_HANDLER(SkillId::kHayato4HitokiriStrike) {
  const stat::LearnedSkill hitokiri = user.GetLearnedSkill(request.skill_id);
  if (!hitokiri.learned() || hitokiri.data().prop() <= 0 || user.dead()) {
    return;
  }
  const stat::TemporaryStatEntry critical = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieCr, hitokiri.data().prop(), *hitokiri.entry,
      hitokiri.level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&critical, 1));
}

LONEMS_ATTACK_HANDLER(SkillId::kHayato4FalconDive) {
  StunHitMobs(user, result, request.skill_id, skill.sub_prop(), skill.time());
}

LONEMS_SKILL_HANDLER(SkillId::kHayato4IronSkin) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.y(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kHayato4AkatsukiHero) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kHayato4AkatsukiBlossoms) {
  CureMobDiseases(user);
}

LONEMS_SKILL_HANDLER(SkillId::kHayato4GodOfBlades) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieAsrR, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieTerR, data.y(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// IndieDamR and IndieMaxDamageOver, shared with the party's Sengoku members
LONEMS_SKILL_HANDLER(SkillId::kHayato4PrincessVow) {
  ApplyEpicAdventure(user, skill, level);
}

}  // namespace lonems::game::skill
