#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/demon_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/demon/demon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;
using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// The SkillValues of 31121000: until when its 31121010 follow-up is accepted
constexpr size_t kConcussionDeadlineValue = 0;
constexpr int32_t kInfernalConcussion =
    SkillIdValue(SkillId::kDSlayer4InfernalConcussion);
// FindParty 0x1531470 bit of every party slot, slot i is 1 << (5 - i)
constexpr auto kAllPartyMemberBits =
    static_cast<uint8_t>((1U << world::party::kMaxPartyMembers) - 1);
// CheckConsumeForActiveSkill 0x14C1964 only tests InfinityForce n above 0
constexpr int32_t kInfinityForceOn = 1;
// UpdateMetamorphosisEffectChange 0x1459492 tests IgnorePCounter n with r
constexpr int32_t kIgnorePCounterOn = 1;

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

[[nodiscard]] bool HitAny(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

void SetSkillStat(user::User& user, const CharacterTemporaryStat stat,
                  const int32_t value, const wz::SkillEntry& skill,
                  const int32_t level) {
  const stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      stat, value, skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&entry, 1));
}

void HealByLeech(user::User& target, const int64_t dealt,
                 const int32_t percent) {
  const int64_t max_hp = target.basic_stat().mhp;
  const int64_t heal =
      std::min(dealt * percent / kPercent,
               max_hp * constants::kLeechAuraCapPercent / kPercent);
  if (heal > 0) {
    target.IncHp(static_cast<int32_t>(heal));
  }
}

// The resist seconds ShowTimeResist 0xAD46C0 prints, rounded up
[[nodiscard]] uint16_t ResistSeconds(
    const field::FieldClock::duration remaining) {
  const auto seconds =
      std::chrono::ceil<std::chrono::seconds>(remaining).count();
  return static_cast<uint16_t>(
      std::clamp<int64_t>(seconds, 0, std::numeric_limits<uint16_t>::max()));
}

void IncDevilCry(user::User& user) {
  const stat::LearnedSkill cry =
      user.GetLearnedSkill(SkillIdValue(SkillId::kDSlayer4DemonCry));
  if (!cry.learned()) {
    return;
  }
  const stat::TemporaryStatEntry* held =
      user.temporary_stats().Get(CharacterTemporaryStat::kDevilCry);
  const int32_t stacks =
      held != nullptr && held->reason == cry.entry->skill_id()
          ? std::min(held->value + 1, constants::kDevilCryMaxStacks)
          : 1;
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry entry = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDevilCry, stacks, *cry.entry, cry.level, now);
  entry.duration_ms = static_cast<int32_t>(constants::kDevilCryWindow.count());
  entry.expire = now + constants::kDevilCryWindow;
  user.SetTemporaryStat(std::span(&entry, 1));
}

}  // namespace

// CAddAttackAfterSkill fires 31121010 itself after the action (isAuto)
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer4InfernalConcussion) {
  std::ignore = user.SetSkillValue(
      kInfernalConcussion, kConcussionDeadlineValue,
      util::NowSteadyMillis() +
          constants::kInfernalConcussionFollowUpWindow.count());
}

LONEMS_ATTACK_GATE(SkillId::kUnknownDSlayer4Skill1010) {
  const int64_t deadline =
      user.skill_values().Get(kInfernalConcussion, kConcussionDeadlineValue);
  user.ClearSkillValues(kInfernalConcussion);
  if (deadline <= 0 || SteadyMillis(now) > deadline) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "no Infernal Concussion just before"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

// info2 mes slow with mesToBoss: every target, bosses too
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer4DemonImpact) {
  const mob::MobTemporaryStatEntry slow{
      .stat = mob::MobStatFlag::kSpeed,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&slow, 1), skill.prop(), true);
}

// No client code reads ComboDrain n past its decode: the heal is the server's
LONEMS_SKILL_HANDLER(SkillId::kDSlayer4LeechAura) {
  SetSkillStat(user, CharacterTemporaryStat::kComboDrain,
               skill.GetLevelData(level).x(), skill, level);
}

// Its text: x% of the damage to the party in range, at most 50% of max HP
LONEMS_SKILL_EVENT(SkillId::kDSlayer4LeechAura, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const stat::TemporaryStatEntry* drain =
      user.temporary_stats().Get(CharacterTemporaryStat::kComboDrain);
  if (level <= 0 || drain == nullptr || drain->reason != skill.skill_id() ||
      user.dead() || attack.result == nullptr) {
    return;
  }
  int64_t dealt = 0;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    dealt += std::max<int64_t>(target.damage, 0);
  }
  if (dealt <= 0) {
    return;
  }
  const int32_t percent = drain->value;
  std::array<user::User*, world::party::kMaxPartyMembers> members{};
  const size_t count = user.FindAffectedMembers(
      skill.GetLevelData(level), kAllPartyMemberBits, false, members);
  HealByLeech(user, dealt, percent);
  for (user::User* member : std::span(members).first(count)) {
    HealByLeech(*member, dealt, percent);
  }
}

// Its text: Attack and Defense -x%, Accuracy -x%, EXP and drops +w%
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer4DemonCry) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const field::FieldClock::time_point expire =
      now + std::chrono::seconds(skill.sub_time());
  const auto make = [&](const mob::MobStatFlag status, const int32_t value) {
    return mob::MobTemporaryStatEntry{.stat = status,
                                      .value = value,
                                      .reason = request.skill_id,
                                      .expire = expire,
                                      .extra = {},
                                      .reward_bonus_r = skill.w()};
  };
  const std::array weakened = {
      make(mob::MobStatFlag::kPAD, -skill.x()),
      make(mob::MobStatFlag::kMAD, -skill.x()),
      make(mob::MobStatFlag::kPDR, -skill.x()),
      make(mob::MobStatFlag::kMDR, -skill.x()),
  };
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const auto lost = static_cast<int32_t>(int64_t{mob->mob_template().acc()} *
                                           skill.x() / kPercent);
    const mob::MobTemporaryStatEntry accuracy =
        make(mob::MobStatFlag::kACC, -lost);
    std::ignore = field->SetMobTemporaryStat(target.mob_id, weakened, now);
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&accuracy, 1), now);
  }
  IncDevilCry(user);
}

LONEMS_SKILL_HANDLER(SkillId::kDSlayer4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

// TryDoingRepeatSkill 0x155667F repeats the attack while DevilishPower is set
LONEMS_SKILL_HANDLER(SkillId::kDSlayer4DarkMetamorphosis) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDevilishPower, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamR, data.dam_r(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR,
                             data.indie_mhp_r(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
  const stat::LearnedSkill enhance = user.GetLearnedSkill(
      SkillIdValue(SkillId::kDSlayer4DarkMetamorphosisEnhance));
  if (!enhance.learned()) {
    return;
  }
  const std::chrono::seconds time(enhance.data().y());
  stat::TemporaryStatEntry ignore =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnorePCounter,
                             kIgnorePCounterOn, skill, level, now);
  ignore.duration_ms = static_cast<int32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(time).count());
  ignore.expire = now + time;
  user.SetTemporaryStat(std::span(&ignore, 1));
}

// Its text: binds bosses too. A boss then resists it for a while (LP 791)
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer4BindingDarkness) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry bind{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  combat::AttackResult bound;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->IsBossMob();
    if (boss) {
      const field::FieldClock::time_point end =
          mob->GetTimeResistEnd(request.skill_id);
      if (end > now) {
        field->user_pool().Broadcast(net::packets::mob_pool::MobTimeResist(
            target.mob_id, request.skill_id, ResistSeconds(end - now),
            user.character_id()));
        continue;
      }
    }
    if (!field->SetMobTemporaryStat(target.mob_id, std::span(&bind, 1), now)) {
      continue;
    }
    if (mob::Mob* bound_mob = field->mob_pool().Find(target.mob_id);
        boss && bound_mob != nullptr) {
      bound_mob->SetTimeResist(request.skill_id,
                               now + constants::kBindingDarknessBossResist);
      field->user_pool().Broadcast(net::packets::mob_pool::MobTimeResist(
          target.mob_id, request.skill_id,
          ResistSeconds(constants::kBindingDarknessBossResist),
          user.character_id()));
    }
    if (RollSkillProp(*field, skill.prop())) {
      bound.targets[bound.target_count++] = target;
    }
  }
  BurnHitMobs(user, bound,
              SkillBurn{.skill_id = request.skill_id,
                        .lines = request.hit_count,
                        .dot = skill.dot(),
                        .interval_seconds = skill.dot_interval(),
                        .time_seconds = skill.dot_time(),
                        .max_super_pos = 0,
                        .keep_one_hp = false});
}

// Its text: consumes all remaining Fury, then every Fury skill is free
LONEMS_SKILL_HANDLER(SkillId::kDSlayer4BoundlessRage) {
  SetSkillStat(user, CharacterTemporaryStat::kInfinityForce, kInfinityForceOn,
               skill, level);
  user.IncMp(-user.character_data().character_stat().mp);
}

// Its text: x more Fury absorbed. No client code reads x
LONEMS_ATTACK_HANDLER(SkillId::kDSlayer4CerberusChomp) {
  if (HitAny(result)) {
    IncFury(user, skill.x());
  }
}

// CanReceivePartySkill keeps the party copy to Resistance members
LONEMS_SKILL_HANDLER(SkillId::kDSlayer4ForLiberty) {
  ApplyEpicAdventure(user, skill, level);
}

// get_shadow_parter_skillid 0xD0757A copies each line at n percent
LONEMS_SKILL_HANDLER(SkillId::kDSlayer4BlueBlood) {
  SetSkillStat(user, CharacterTemporaryStat::kShadowPartner,
               skill.GetLevelData(level).x(), skill, level);
}

}  // namespace lonems::game::skill
