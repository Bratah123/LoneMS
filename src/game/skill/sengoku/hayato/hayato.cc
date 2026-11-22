#include "game/skill/sengoku/hayato/hayato.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/hayato_constants.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/quest/quest_demand.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The 4001 skills every Hayato holds from creation on
constexpr std::array kHayatoBeginnerSkills = {
    SkillId::kHayatoJrMasterOfBlades,
    SkillId::kHayatoJrKeenEdge,
    SkillId::kHayatoJrShimadaHeart,
    SkillId::kHayatoJrSummerRain,
};
// HandleCtrlKeyDown 0x1506CB8 casts it on the attack key while it is learned
constexpr SkillId kPrologueAttackSkill = SkillId::kUnknownHayatoJrSkill1183;
// 41001001's SkillValues: the steady ms of the last MP the stance took
constexpr size_t kStanceDrainValue = 0;
// CUser_RegisterBattoujutsuStanceLoop draws the stance while 390 n is set
constexpr int32_t kStanceHeldValue = 1;
// TryDoingRepeatSkill 0x15565A0 swings only while 391 n (+0x36C0) is set
constexpr int32_t kAutoAttackHeldValue = 1;
// The stance's entries: 390, 397, IndieCr and 391
constexpr size_t kMaxBattoujutsuStanceStats = 4;

void GrantHayatoBeginnerSkills(user::User& user) {
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (const SkillId id : kHayatoBeginnerSkills) {
    const wz::SkillEntry* entry = skills.GetSkill(SkillIdValue(id));
    if (entry == nullptr || entry->max_level() <= 0 ||
        user.character_data().GetSkillRecord(SkillIdValue(id)) != nullptr) {
      continue;
    }
    std::ignore = user.skills().TeachSkill(SkillIdValue(id), entry->max_level(),
                                           std::nullopt);
  }
}

// The Honnou-ji prologue plays as 4001, so its attack chain goes at 4100
void SyncPrologueAttack(user::User& user) {
  const int32_t id = SkillIdValue(kPrologueAttackSkill);
  const bool learned = user.character_data().GetSkillRecord(id) != nullptr;
  if (user.character_data().character_stat().job !=
      job::JobId(job::Job::kHayatoJr)) {
    if (learned) {
      std::ignore = user.skills().RemoveSkill(id);
    }
    return;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(id);
  if (learned || entry == nullptr || entry->max_level() <= 0) {
    return;
  }
  std::ignore = user.skills().TeachSkill(id, entry->max_level(), std::nullopt);
}

// Npc.wz conditions read the marker, which has no Quest.wz entry
void RepairHayatoMarkerQuest(user::User& user) {
  if (quest::GetQuestState(user.character_data(),
                           constants::kHayatoMarkerQuest) !=
      quest::QuestState::kComplete) {
    user.quests().CompleteQuestWithoutAct(constants::kHayatoMarkerQuest);
  }
}

[[nodiscard]] bool IsStanceSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kHayatoBattoujutsuStance) ||
         skill_id == SkillIdValue(SkillId::kUnknownHayatoJrSkill1186);
}

}  // namespace

int32_t GetStanceSkill(const user::User& user) {
  const int32_t reason = user.buffs().temporary_stats().GetReason(
      CharacterTemporaryStat::kAngelicBursterSoulSeeker);
  return user.buffs().temporary_stats().IsSet(
             CharacterTemporaryStat::kAngelicBursterSoulSeeker) &&
                 IsStanceSkill(reason)
             ? reason
             : 0;
}

bool HasStance(const user::User& user) { return GetStanceSkill(user) != 0; }

int32_t GetStanceAutoAttackSkill(const user::User& user,
                                 const int32_t stance_skill) {
  if (stance_skill == SkillIdValue(SkillId::kUnknownHayatoJrSkill1186)) {
    return stance_skill;
  }
  const int32_t soul = SkillIdValue(SkillId::kHayato3BattoujutsuSoul);
  return user.skills().GetLearnedSkill(soul).learned() ? soul : 0;
}

void ApplyBattoujutsuStance(user::User& user, const wz::SkillEntry& skill,
                            const int32_t level) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t auto_attack = GetStanceAutoAttackSkill(user, skill.skill_id());
  const stat::LearnedSkill soul = user.skills().GetLearnedSkill(
      SkillIdValue(SkillId::kHayato3BattoujutsuSoul));
  const bool soul_crit =
      soul.learned() &&
      skill.skill_id() == SkillIdValue(SkillId::kHayatoBattoujutsuStance);
  const int32_t critical = soul_crit ? soul.data().y() : data.y();
  std::array<stat::TemporaryStatEntry, kMaxBattoujutsuStanceStats> entries{};
  size_t count = 0;
  entries[count] =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAngelicBursterSoulSeeker,
                             kStanceHeldValue, skill, level, now);
  entries[count++].extra[kStanceAutoAttackExtra] = auto_attack;
  if (data.action_speed() != 0) {
    entries[count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIncBooster,
                               data.action_speed(), skill, level, now);
  }
  if (critical > 0) {
    entries[count++] = MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCr,
                                              critical, skill, level, now);
  }
  if (auto_attack != 0) {
    entries[count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kHiddenPossession,
                               kAutoAttackHeldValue, skill, level, now);
  }
  for (stat::TemporaryStatEntry& entry : std::span(entries).first(count)) {
    HoldUntilToggledOff(entry, now);
  }
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
  if (skill.skill_id() == SkillIdValue(SkillId::kHayatoBattoujutsuStance)) {
    std::ignore = user.skills().SetSkillValue(
        skill.skill_id(), kStanceDrainValue, util::NowSteadyMillis());
  }
}

// 41110007's text: the bleed does not stack and leaves the target 1 HP
void BleedHitMobs(const user::User& user, const wz::SkillEntry& skill,
                  const int32_t level,
                  const SkillEventData::AttackResolved& attack) {
  if (level <= 0 || user.dead() || attack.result == nullptr ||
      attack.request == nullptr ||
      !job::IsHayatoJob(user.character_data().character_stat().job)) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const SkillBurn burn{.skill_id = skill.skill_id(),
                       .lines = std::max<int32_t>(attack.request->hit_count, 1),
                       .dot = data.dot(),
                       .interval_seconds = data.dot_interval(),
                       .time_seconds = data.dot_time(),
                       .max_super_pos = 0,
                       .keep_one_hp = true};
  BurnHitMobsOnProp(user, *attack.result, burn, {}, data.prop(), true);
}

LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsHayatoJob),
                 JobEvent::kEnterField) {
  GrantHayatoBeginnerSkills(user);
  SyncPrologueAttack(user);
  RepairHayatoMarkerQuest(user);
}

LONEMS_JOB_EVENT(JobScope::Predicate(&job::IsHayatoJob),
                 JobEvent::kJobChanged) {
  GrantHayatoBeginnerSkills(user);
  SyncPrologueAttack(user);
}

// The client sends CP 230 for a held stance, so a CP 229 is a stray one
LONEMS_SKILL_USE_GATE(SkillId::kUnknownHayatoJrSkill1186) {
  if (HasStance(user)) {
    return std::string_view("the stance is already held");
  }
  return std::nullopt;
}

// DoActiveSkill 0x155289F casts it like 41001001, with no mpCon to drain
LONEMS_SKILL_HANDLER(SkillId::kUnknownHayatoJrSkill1186) {
  ApplyBattoujutsuStance(user, skill, level);
}

// The client never ticks the stance's MP: mpCon every kStanceDrainInterval
LONEMS_SKILL_EVENT(SkillId::kHayatoBattoujutsuStance, SkillEvent::kFieldTick) {
  const int32_t stance = skill.skill_id();
  if (GetStanceSkill(user) != stance) {
    if (user.skills().skill_values().Has(stance)) {
      user.skills().ClearSkillValues(stance);
    }
    return;
  }
  if (user.dead()) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  const int64_t last =
      user.skills().skill_values().Get(stance, kStanceDrainValue);
  if (last == 0) {
    std::ignore =
        user.skills().SetSkillValue(stance, kStanceDrainValue, now_ms);
    return;
  }
  if (now_ms - last < constants::kStanceDrainInterval.count()) {
    return;
  }
  const int32_t cost = level > 0 ? skill.GetLevelData(level).mp_con() : 0;
  if (level <= 0 || user.character_data().character_stat().mp < cost) {
    user.buffs().ResetTemporaryStat(stance);
    user.skills().ClearSkillValues(stance);
    return;
  }
  std::ignore = user.skills().SetSkillValue(stance, kStanceDrainValue, now_ms);
  if (cost > 0) {
    user.stat().IncMp(-cost);
  }
}

// Its text: indieDamR for time after the attack, cancelable by CP 230
LONEMS_ATTACK_HANDLER(SkillId::kHayatoJrSummerRain) {
  const stat::LearnedSkill rain =
      user.skills().GetLearnedSkill(request.skill_id);
  if (!rain.learned() || rain.data().indie_dam_r() <= 0 || user.dead()) {
    return;
  }
  const stat::TemporaryStatEntry damage = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieDamR, rain.data().indie_dam_r(),
      *rain.entry, rain.level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&damage, 1));
}

}  // namespace lonems::game::skill
