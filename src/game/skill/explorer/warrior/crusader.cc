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
#include "game/skill/explorer/warrior/fighter.h"
#include "game/skill/explorer/warrior/spearman.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CheckConsumeForActiveSkill 0x14C14C9 caps the ComboCostInc n it adds
constexpr int32_t kMaxComboCostInc = 8;
// Panic's text: a boss keeps the blindness half as long
constexpr int32_t kBossPanicBlindDivisor = 2;
// Self Recovery's text: its hp and mp come every 4 seconds
constexpr std::chrono::milliseconds kSelfRecoveryInterval{4000};
// The 1110000 SkillValues slot, the steady clock ms of the next heal
constexpr size_t kSelfRecoveryReadyValue = 0;

// ComboCostInc lasts subTime from the last Panic, one orb more per use
void RaiseComboCost(user::User& user, const wz::SkillLevelData& data,
                    const int32_t skill_id) {
  const int32_t raised =
      user.temporary_stats().GetValue(CharacterTemporaryStat::kComboCostInc) +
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
  user.SetTemporaryStat(std::span(&cost, 1));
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
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead()) {
      continue;
    }
    const std::chrono::milliseconds blind_time =
        mob->mob_template().boss() != 0
            ? std::chrono::milliseconds(time) / kBossPanicBlindDivisor
            : std::chrono::milliseconds(time);
    const bool blinded =
        field->rng()->NextInt(0, util::kPercent32 - 1) < data.prop();
    std::ignore = field->SetMobTemporaryStat(target.mob_id, weakened, now);
    if (blinded) {
      const mob::MobTemporaryStatEntry blind =
          make(mob::MobStatFlag::kBlind, data.x(), blind_time);
      std::ignore =
          field->SetMobTemporaryStat(target.mob_id, std::span(&blind, 1), now);
    }
  }
}

}  // namespace

// subProp percent of the hits a user takes charge an orb
LONEMS_SKILL_EVENT(SkillId::kCrusaderComboSynergy, SkillEvent::kHit) {
  const field::Field* field = user.field();
  if (level <= 0 || event.hit.lethal || event.hit.damage <= 0 ||
      field == nullptr || field->rng() == nullptr ||
      field->rng()->NextInt(0, util::kPercent32 - 1) >=
          skill.GetLevelData(level).sub_prop()) {
    return;
  }
  AddComboOrbs(user, 1);
}

// No client code reads 1110000, so its text is the rule
LONEMS_SKILL_EVENT(SkillId::kCrusaderSelfRecovery, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead()) {
    return;
  }
  const int64_t now_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count();
  if (now_ms <
      user.skill_values().Get(skill.skill_id(), kSelfRecoveryReadyValue)) {
    return;
  }
  std::ignore = user.SetSkillValue(skill.skill_id(), kSelfRecoveryReadyValue,
                                   now_ms + kSelfRecoveryInterval.count());
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const character::CharacterStat& stat = user.character_data().character_stat();
  if (const int32_t hp = std::min(data.hp(), user.basic_stat().mhp - stat.hp);
      hp > 0) {
    user.IncHp(hp);
  }
  if (const int32_t mp = std::min(data.mp(), user.basic_stat().mmp - stat.mp);
      mp > 0) {
    user.IncMp(mp);
  }
}

// CheckConsumeForActiveSkill 0x14C146F needs n above y plus ComboCostInc n
LONEMS_ATTACK_HANDLER(SkillId::kCrusaderPanic) {
  const int32_t cost =
      skill.y() + std::min(user.temporary_stats().GetValue(
                               CharacterTemporaryStat::kComboCostInc),
                           kMaxComboCostInc);
  if (GetComboOrbs(user.temporary_stats()) < cost) {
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
