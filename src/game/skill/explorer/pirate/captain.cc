#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/pirate/pirate.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kDiceFaces = 6;
constexpr int32_t kFirstEnhancedDiceFace = 4;
constexpr int32_t kLuckyDiceFace = 7;
constexpr int64_t kMillisPerSecond = 1000;
// The 5220014 SkillValues slot, nonzero after Saving Grace waived a cooltime
constexpr size_t kForcedDoubleValue = 0;
// The 5220012 SkillValues slot, the steady ms Pirate's Revenge may fire again
constexpr size_t kRevengeReadyValue = 0;
// 0x154D0AB: Quickdraw may be cast only while QuickDraw n is this
constexpr int32_t kQuickDrawReady = 1;

[[nodiscard]] int32_t LearnedProp(const user::User& user, const SkillId id) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(id));
  return learned.learned() ? learned.data().prop() : 0;
}

// Its text: Addition adds a 7, Enhance makes 4-6 likelier
[[nodiscard]] int32_t RollDoubleDownFace(const field::Field& field,
                                         const int32_t addition_prop,
                                         const int32_t enhance_prop) {
  if (addition_prop > 0 && RollSkillProp(field, addition_prop)) {
    return kLuckyDiceFace;
  }
  return RollDiceFace(field, enhance_prop);
}

[[nodiscard]] int32_t RollOtherFace(const field::Field& field,
                                    const int32_t face) {
  util::Rng* rng = field.rng();
  if (face > kDiceFaces) {
    return rng != nullptr ? rng->NextInt(1, kDiceFaces) : 1;
  }
  int32_t other = rng != nullptr ? rng->NextInt(1, kDiceFaces - 1) : 1;
  if (other >= face) {
    ++other;
  }
  return other;
}

void ShowSkillAffected(user::User& user, const int32_t skill_id,
                       const int32_t level) {
  user.socket().SendPacket(
      net::packets::user::UserEffectLocalSkillAffected(skill_id, level));
  if (const field::Field* field = user.field()) {
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(user.character_id(),
                                                          skill_id, level),
        &user);
  }
}

void ResetGuidedBullet(user::User& user) {
  if (user.temporary_stats().IsSet(CharacterTemporaryStat::kGuidedBullet)) {
    user.ResetTemporaryStat(SkillIdValue(SkillId::kCaptainParrotargetting));
  }
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kCaptainMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCaptainEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kCaptainHeroWill) { CureMobDiseases(user); }

// Its text: on prop two equal dice. The hypers have no client code
LONEMS_SKILL_HANDLER(SkillId::kCaptainDoubleDown) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const int32_t addition =
      LearnedProp(user, SkillId::kCaptainDoubleDownAddition);
  const int32_t enhance = LearnedProp(user, SkillId::kCaptainDoubleDownEnhance);
  const bool forced =
      user.skill_values().Get(skill.skill_id(), kForcedDoubleValue) != 0;
  DiceRoll roll{.first = RollDoubleDownFace(*field, addition, enhance)};
  if (forced) {
    std::ignore =
        user.SetSkillValue(skill.skill_id(), kForcedDoubleValue, int64_t{0});
    if (roll.first < kFirstEnhancedDiceFace) {
      roll.first = RollDiceFace(*field, kSkillPropAlways);
    }
    roll.second = roll.first;
  } else if (RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    roll.second = roll.first;
  } else {
    roll.second = RollDoubleDownFace(*field, addition, enhance);
    if (roll.second == roll.first) {
      roll.second = RollOtherFace(*field, roll.first);
    }
  }
  if (roll.first != roll.second &&
      RollSkillProp(
          *field, LearnedProp(user, SkillId::kCaptainDoubleDownSavingGrace))) {
    user.SetSkillCooltime(skill.skill_id(), 0,
                          std::chrono::steady_clock::now());
    std::ignore =
        user.SetSkillValue(skill.skill_id(), kForcedDoubleValue, int64_t{1});
  }
  CastDice(user, skill, level, roll);
}

// Its text: on prop, IndieDamR for time, at most once per x seconds
LONEMS_SKILL_EVENT(SkillId::kCaptainPirateRevenge, SkillEvent::kHit) {
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || event.hit.prevented ||
      event.hit.damage <= 0) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skill_values().Get(skill.skill_id(), kRevengeReadyValue)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (!RollSkillProp(*field, data.prop())) {
    return;
  }
  std::ignore =
      user.SetSkillValue(skill.skill_id(), kRevengeReadyValue,
                         now_ms + (int64_t{data.x()} * kMillisPerSecond));
  const stat::TemporaryStatEntry revenge = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieDamR, data.indie_dam_r(), skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&revenge, 1));
  ShowSkillAffected(user, skill.skill_id(), level);
}

// sub_D08120 adds x to hits on the marked mob, LP 771 shows the parrot on it
LONEMS_ATTACK_HANDLER(SkillId::kCaptainParrotargetting) {
  field::Field* field = user.field();
  const auto target = std::ranges::find_if(
      result.target_list(), [](const combat::AttackTargetResult& hit) {
        return hit.damage > 0 && !hit.killed;
      });
  if (field == nullptr || target == result.target_list().end()) {
    return;
  }
  const stat::TemporaryStats& temporary = user.temporary_stats();
  if (temporary.IsSet(CharacterTemporaryStat::kGuidedBullet) &&
      std::cmp_equal(temporary.GetExtra(CharacterTemporaryStat::kGuidedBullet,
                                        stat::kGuidedBulletMobExtra),
                     target->mob_id)) {
    return;
  }
  const stat::TemporaryStatEntry mark = stat::MakeGuidedBullet(
      request.skill_id, target->mob_id, user.character_id(),
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&mark, 1));
  const stat::LearnedSkill parrot = user.GetLearnedSkill(request.skill_id);
  field->user_pool().Broadcast(
      net::packets::mob_pool::MobAffectedByUserSkill(
          target->mob_id, request.skill_id, parrot.level),
      nullptr);
}

// CMob::UpdateAffectedSkillList 0xAC2A7C never ends the mark, the server does
LONEMS_SKILL_EVENT(SkillId::kCaptainParrotargetting, SkillEvent::kFieldTick) {
  const stat::TemporaryStats& temporary = user.temporary_stats();
  const field::Field* field = user.field();
  if (field == nullptr ||
      !temporary.IsSet(CharacterTemporaryStat::kGuidedBullet)) {
    return;
  }
  const mob::Mob* mob =
      field->mob_pool().Find(static_cast<uint32_t>(temporary.GetExtra(
          CharacterTemporaryStat::kGuidedBullet, stat::kGuidedBulletMobExtra)));
  if (mob == nullptr || mob->dead()) {
    ResetGuidedBullet(user);
  }
}

// The marked mob's object id means nothing in the field entered
LONEMS_SKILL_EVENT(SkillId::kCaptainParrotargetting, SkillEvent::kEnterField) {
  ResetGuidedBullet(user);
}

LONEMS_SKILL_USE_GATE(SkillId::kCaptainQuickdraw) {
  if (user.temporary_stats().GetValue(CharacterTemporaryStat::kQuickDraw) !=
      kQuickDrawReady) {
    return std::string_view("Quickdraw is not ready");
  }
  return std::nullopt;
}

// 0xD33C57 adds n above 1 to the next skill attack's damage rate
LONEMS_SKILL_HANDLER(SkillId::kCaptainQuickdraw) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry armed = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kQuickDraw, skill.GetLevelData(level).dam_r(),
      skill, level, now);
  HoldUntilToggledOff(armed, now);
  user.SetTemporaryStat(std::span(&armed, 1));
}

// Its text: an attack readies it on prop, the next skill attack spends it
LONEMS_SKILL_EVENT(SkillId::kCaptainQuickdraw, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (level <= 0 || field == nullptr || attack.result == nullptr) {
    return;
  }
  const int32_t quick_draw =
      user.temporary_stats().GetValue(CharacterTemporaryStat::kQuickDraw);
  if (quick_draw > kQuickDrawReady) {
    if (attack.skill_id != 0) {
      user.ResetTemporaryStat(skill.skill_id());
    }
    return;
  }
  const bool hit =
      std::ranges::any_of(attack.result->target_list(),
                          [](const combat::AttackTargetResult& target) {
                            return target.damage > 0;
                          });
  if (quick_draw != 0 || !hit ||
      !RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry ready = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kQuickDraw, kQuickDrawReady, skill, level, now);
  HoldUntilToggledOff(ready, now);
  user.SetTemporaryStat(std::span(&ready, 1));
}

// Its text: damR, ASR x, elemental resistance y, Stance z, EVA eva
LONEMS_SKILL_HANDLER(SkillId::kCaptainJollyRoger) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamR, data.dam_r(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.y(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.z(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEVA, data.eva(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: max HP x%, ASR y, elemental resistance v, damage taken -w%
LONEMS_SKILL_HANDLER(SkillId::kCaptainWhalerPotion) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.y(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.v(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDamageReduce, data.w(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
