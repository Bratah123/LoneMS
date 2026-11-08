#include <array>
#include <cstddef>
#include <cstdint>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/kaiser_constants.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/nova/kaiser/kaiser.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
constexpr int64_t kMillisPerSecond = 1000;
// The SkillValues of 61110006: when the last Self Recovery tick came
constexpr size_t kSelfRecoveryTickValue = 0;

[[nodiscard]] int32_t PercentOf(const int32_t total, const int32_t percent) {
  return static_cast<int32_t>(int64_t{total} * percent / kPercent);
}

// Skill.wz z is the Speed n, subTime its seconds
void SlowWingBeatTargets(const user::User& user,
                         const combat::AttackResult& result,
                         const int32_t skill_id,
                         const wz::SkillLevelData& skill) {
  SlowKaiserTargets(user, result, skill_id, skill.z(), skill.sub_time(),
                    skill.prop(), false);
}

void StunPressureChainTargets(const user::User& user,
                              const combat::AttackResult& result,
                              const int32_t skill_id,
                              const wz::SkillLevelData& skill) {
  StunKaiserTargets(
      user, result, skill_id,
      static_cast<int32_t>(constants::kPressureChainStunTime.count()),
      skill.prop());
}

}  // namespace

LONEMS_SKILL_USE_GATE(SkillId::kKaiser3FinalForm) {
  return CheckKaiserFinalForm(user);
}

// A Skill.wz type 41 teleport: the move comes in the next CP 100
LONEMS_SKILL_HANDLER(SkillId::kKaiser3TransfigurationTeleport) {}

LONEMS_SKILL_HANDLER(SkillId::kKaiser3FinalForm) {
  ApplyKaiserDragonForm(user, skill, level);
}

// Skill.wz asrR and terR for time
LONEMS_SKILL_HANDLER(SkillId::kKaiser3Cursebite1003) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAsrR, data.asr_r(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kTerR, data.ter_r(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kKaiser3Catalyze) {
  const stat::TemporaryStatEntry damage =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             skill.GetLevelData(level).indie_dam_r(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&damage, 1));
}

// Its text: every w seconds x percent of HP and MP, even in combat
LONEMS_SKILL_EVENT(SkillId::kKaiser3SelfRecovery, SkillEvent::kFieldTick) {
  if (level <= 0 || user.dead() || user.field() == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int64_t interval = int64_t{data.w()} * kMillisPerSecond;
  if (interval <= 0 || data.x() <= 0) {
    return;
  }
  const int32_t id = skill.skill_id();
  const int64_t now = util::NowSteadyMillis();
  const int64_t last = user.skill_values().Get(id, kSelfRecoveryTickValue);
  if (last > 0 && now - last < interval) {
    return;
  }
  std::ignore = user.SetSkillValue(id, kSelfRecoveryTickValue, now);
  if (last == 0) {
    return;
  }
  const stat::BasicStat& basic = user.basic_stat();
  user.IncHp(PercentOf(basic.mhp, data.x()));
  user.IncMp(PercentOf(basic.mmp, data.x()));
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3WingBeat1100) {
  SlowWingBeatTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3WingBeat1113) {
  SlowWingBeatTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3WingBeatTransfiguration) {
  SlowWingBeatTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3WingBeat1218) {
  SlowWingBeatTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3PressureChain1101) {
  StunPressureChainTargets(user, result, request.skill_id, skill);
}

LONEMS_ATTACK_HANDLER(SkillId::kKaiser3PressureChain1219) {
  StunPressureChainTargets(user, result, request.skill_id, skill);
}

// Skill.wz x is the Speed n, subTime its seconds, on a prop roll
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kKaiser3StoneDragon1002,
                               SkillId::kKaiser3StoneDragon1002) {
  SlowKaiserTargets(user, result, summoned.skill_id(), skill.x(),
                    skill.sub_time(), skill.prop(), false);
}

LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kKaiser3StoneDragon1220,
                               SkillId::kKaiser3StoneDragon1220) {
  SlowKaiserTargets(user, result, summoned.skill_id(), skill.x(),
                    skill.sub_time(), skill.prop(), false);
}

}  // namespace lonems::game::skill
