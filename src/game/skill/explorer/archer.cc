#include "game/skill/explorer/archer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kPercent = 100;
constexpr int32_t kMillisPerSecond = 1000;
// CMob::OnSpecialEffectBySkill 0xAD56F0 u16, the special UOL's start delay
constexpr uint16_t kMortalBlowEffectDelay = 0;
// get_common_ignore_def 0xD2C7E0 reads SharpEyes extra 0 as ignore defense
constexpr size_t kSharpEyesIgnoreDefenseExtra = 0;
// CheckMissByAddEvasionSkill 0x1498630 sends an evaded hit as this damage
constexpr int32_t kEvadedHitDamage = -1;
// GetPDD 0xD0DFFD, GetMDD 0xD0EB8C and GetEVA 0xD0F2A5 read extra 0
constexpr size_t kExtremeArcheryRateExtra = 0;

void HealPercent(user::User& user, const int64_t hp_percent,
                 const int64_t mp_percent) {
  const int64_t hp = int64_t{user.basic_stat().mhp} * hp_percent / kPercent;
  const int64_t mp = int64_t{user.basic_stat().mmp} * mp_percent / kPercent;
  if (hp > 0) {
    user.IncHp(util::ClampToInt32(hp));
  }
  if (mp > 0) {
    user.IncMp(util::ClampToInt32(mp));
  }
}

}  // namespace

bool RollArrowProp(const field::Field& field, const int32_t prop) {
  return field.rng() != nullptr && field.rng()->NextInt(0, kPercent - 1) < prop;
}

void SetHitMobStatus(const user::User& user, const combat::AttackResult& result,
                     const std::span<const mob::MobTemporaryStatEntry> stats,
                     const int32_t prop, const bool bosses) {
  field::Field* field = user.field();
  if (field == nullptr || stats.empty()) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        (!bosses && mob->IsBossMob()) || !RollArrowProp(*field, prop)) {
      continue;
    }
    std::ignore = field->SetMobTemporaryStat(target.mob_id, stats, now);
  }
}

void BurnHitMobs(const user::User& user, const combat::AttackResult& result,
                 const ArrowBurn& burn) {
  field::Field* field = user.field();
  if (field == nullptr || burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const int32_t interval =
      std::max(burn.interval_seconds, 1) * kMillisPerSecond;
  const int32_t duration = burn.time_seconds * kMillisPerSecond;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const int64_t mean = target.damage / std::max(burn.lines, 1);
    std::ignore = field->SetMobBurned(
        target.mob_id,
        mob::BurnedInfo{.character_id = user.character_id(),
                        .skill_id = burn.skill_id,
                        .damage = util::ClampToInt32(
                            std::max<int64_t>(mean * burn.dot / kPercent, 1)),
                        .interval = interval,
                        .end = now + std::chrono::milliseconds(duration),
                        .dot_animation = interval + duration,
                        .dot_count = duration / interval,
                        .super_pos = burn.max_super_pos > 0 ? 1 : 0,
                        .max_super_pos = burn.max_super_pos},
        now);
  }
}

void TryMortalBlow(user::User& user, const wz::SkillLevelData& data,
                   const int32_t skill_id, const combat::AttackResult& result) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead() || data.y() <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  int32_t kills = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (user.field() != field) {
      break;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead() ||
        mob->IsBossMob() || mob->hp() * kPercent >= mob->max_hp() * data.x() ||
        !RollArrowProp(*field, data.y())) {
      continue;
    }
    field->user_pool().Broadcast(
        net::packets::mob_pool::MobSpecialEffectBySkill(target.mob_id, skill_id,
                                                        user.character_id(),
                                                        kMortalBlowEffectDelay),
        nullptr);
    if (field->KillMob(user, target.mob_id, now)) {
      ++kills;
    }
  }
  if (kills > 0 && !user.dead()) {
    HealPercent(user, int64_t{data.z()} * kills, int64_t{data.z()} * kills);
  }
}

bool ToggleOffBuff(user::User& user, const int32_t skill_id) {
  if (std::ranges::none_of(user.temporary_stats().entries(),
                           [skill_id](const stat::TemporaryStatEntry& entry) {
                             return entry.reason == skill_id;
                           })) {
    return false;
  }
  user.ResetTemporaryStat(skill_id);
  return true;
}

void HoldUntilToggledOff(stat::TemporaryStatEntry& entry,
                         const stat::TemporaryStatClock::time_point now) {
  entry.duration_ms = constants::kToggleTermMs;
  entry.expire = now + std::chrono::milliseconds(constants::kToggleTermMs);
}

void ApplyRecklessHunt(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level, const int32_t value,
                       const int32_t rate, const int32_t indie_dam_r) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 2> entries{};
  entries[0] = MakeSkillTemporaryStat(CharacterTemporaryStat::kExtremeArchery,
                                      value, skill, level, now);
  HoldUntilToggledOff(entries[0], now);
  entries[0].extra[kExtremeArcheryRateExtra] = rate;
  entries[0].caster_only = true;
  size_t count = 1;
  if (indie_dam_r > 0) {
    entries[1] = MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                                        indie_dam_r, skill, level, now);
    HoldUntilToggledOff(entries[1], now);
    entries[1].caster_only = true;
    count = 2;
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

void ApplyArrowBooster(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const stat::TemporaryStatEntry booster = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kBooster, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&booster, 1));
}

// TryDoingShootAttack 0x14F2A5B spends no arrow only for its own reason
void ApplySoulArrow(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSoulArrow, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEPAD, data.epad(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// The client adds none of the three hypers itself, so the cast carries them
void ApplySharpEyes(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level, const SkillId persist,
                    const SkillId guardbreak, const SkillId critical_chance) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::LearnedSkill time_hyper =
      user.GetLearnedSkill(SkillIdValue(persist));
  const stat::LearnedSkill defense_hyper =
      user.GetLearnedSkill(SkillIdValue(guardbreak));
  const stat::LearnedSkill rate_hyper =
      user.GetLearnedSkill(SkillIdValue(critical_chance));
  const int32_t rate =
      data.x() + (rate_hyper.learned() ? rate_hyper.data().x() : 0);
  stat::TemporaryStatEntry eyes =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kSharpEyes,
                             (rate << combat::kCriticalPackRateShift) |
                                 (data.y() & combat::kCriticalPackMaxMask),
                             skill, level, stat::TemporaryStatClock::now());
  eyes.extra[kSharpEyesIgnoreDefenseExtra] =
      defense_hyper.learned() ? defense_hyper.data().ignore_mobpdp_r() : 0;
  if (time_hyper.learned()) {
    const int32_t added = util::ClampToInt32(int64_t{time_hyper.data().time()} *
                                             kMillisPerSecond);
    eyes.duration_ms = util::AddWrapped(eyes.duration_ms, added);
    eyes.expire += std::chrono::milliseconds(added);
  }
  user.SetTemporaryStat(std::span(&eyes, 1));
}

// GetAddEvasionBySkill 0xD081C0 reads the reason's x for 312 and 322
void ApplyIllusionStep(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIllusionStep, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kDEX, data.dex(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

void SendDodgeSkillReadyOnEvasion(user::User& user, const int32_t skill_id,
                                  const SkillEventData::MobHitMissed& missed) {
  if (missed.damage != kEvadedHitDamage ||
      missed.page_guard != combat::PageGuard::kNone || missed.guard != 0) {
    return;
  }
  user.SendDodgeSkillReady(skill_id, missed.update_time,
                           std::chrono::steady_clock::now());
}

// DoActiveSkill_BoundJump 0x1548520 jumps on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kArcherDoubleJump8) {}

LONEMS_SKILL_HANDLER(SkillId::kArcherDoubleJump9) {}

LONEMS_SKILL_HANDLER(SkillId::kArcherDoubleJump10) {}

}  // namespace lonems::game::skill
