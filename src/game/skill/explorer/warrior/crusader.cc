#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/character/character_stat.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/fighter.h"
#include "game/skill/explorer/warrior/spearman.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CheckConsumeForActiveSkill 0x14C14C9 caps the ComboCostInc n it adds
constexpr int32_t kMaxComboCostInc = 8;
// Panic's text: a boss keeps the blindness half as long
constexpr int32_t kBossPanicBlindDivisor = 2;

// ComboCostInc lasts subTime from the last Panic, one orb more per use
void RaiseComboCost(user::User& user, const wz::SkillLevelData& data,
                    const int32_t skill_id) {
  const int32_t raised = user.buffs().temporary_stats().GetValue(
                             CharacterTemporaryStat::kComboCostInc) +
                         1;
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const int32_t duration_ms = data.sub_time() * util::kMillisPerSecond32;
  const stat::TemporaryStatEntry cost{
      .stat = CharacterTemporaryStat::kComboCostInc,
      .value = std::min(raised, kMaxComboCostInc),
      .reason = skill_id,
      .duration_ms = duration_ms,
      .expire = now + std::chrono::milliseconds(duration_ms),
      .start = now,
      .extra = stat::GetResetTemporaryStatExtra(
          CharacterTemporaryStat::kComboCostInc)};
  user.buffs().SetTemporaryStat(std::span(&cost, 1));
}

// PDamageForMvP 0xD11842 reads the PAD and MAD n of 1111003 as a percent
void DebuffPanicTargets(const user::User& user,
                        const combat::AttackResult& result,
                        const wz::SkillLevelData& data,
                        const int32_t skill_id) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const std::chrono::seconds time(data.time());
  const auto make = [&](const mob::MobStatFlag stat, const int32_t value,
                        const std::chrono::milliseconds duration) {
    return mob::MobTemporaryStatEntry{.stat = stat,
                                      .value = value,
                                      .reason = skill_id,
                                      .expire = now + duration};
  };
  const std::array weakened = {make(mob::MobStatFlag::kPAD, data.z(), time),
                               make(mob::MobStatFlag::kMAD, data.z(), time)};
  ForEachLiveHitMob(
      *field, result, HitDamage::kAny,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        const std::chrono::milliseconds blind_time =
            mob.mob_template().boss() != 0
                ? std::chrono::milliseconds(time) / kBossPanicBlindDivisor
                : std::chrono::milliseconds(time);
        const bool blinded = RollSkillProp(*field, data.prop());
        std::ignore = field->SetMobTemporaryStat(target.mob_id, weakened, now);
        if (blinded) {
          const mob::MobTemporaryStatEntry blind =
              make(mob::MobStatFlag::kBlind, data.x(), blind_time);
          std::ignore = field->SetMobTemporaryStat(target.mob_id,
                                                   std::span(&blind, 1), now);
        }
      });
}

}  // namespace

// subProp percent of the hits a user takes charge an orb
LONEMS_SKILL_EVENT(SkillId::kCrusaderComboSynergy, SkillEvent::kHit) {
  const field::Field* field = user.field();
  if (level <= 0 || event.hit.lethal || event.hit.damage <= 0 ||
      field == nullptr ||
      !RollSkillProp(*field, skill.GetLevelData(level).sub_prop())) {
    return;
  }
  AddComboOrbs(user, 1);
}

LONEMS_SKILL_EVENT(SkillId::kCrusaderSelfRecovery, SkillEvent::kFieldTick) {
  TickSelfRecovery(user, skill, level);
}

// CheckConsumeForActiveSkill 0x14C146F needs n above y plus ComboCostInc n
LONEMS_ATTACK_HANDLER(SkillId::kCrusaderPanic) {
  const int32_t cost =
      skill.y() + std::min(user.buffs().temporary_stats().GetValue(
                               CharacterTemporaryStat::kComboCostInc),
                           kMaxComboCostInc);
  if (GetComboOrbs(user.buffs().temporary_stats()) < cost) {
    util::LogWarn("[Skill] {} used Panic below {} orbs", user.character_id(),
                  cost);
    return;
  }
  SpendComboOrbs(user, cost);
  RaiseComboCost(user, skill, request.skill_id);
  DebuffPanicTargets(user, result, skill, request.skill_id);
}

LONEMS_ATTACK_HANDLER(SkillId::kCrusaderShout) {
  StunAttackTargets(user, result, request.skill_id, skill.prop(),
                    std::chrono::seconds(skill.time()));
}

}  // namespace lonems::game::skill
