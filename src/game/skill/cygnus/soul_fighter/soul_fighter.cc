#include "game/skill/cygnus/soul_fighter/soul_fighter.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// ElementSoul n, which no client code reads beyond the decode
constexpr int32_t kElementSoulActive = 1;
// Soul Element's text: the immobility does not land on bosses
constexpr bool kSoulElementOnBosses = false;

[[nodiscard]] SkillId GetStanceSkill(const Pose pose) {
  return pose == Pose::kFallingMoon ? SkillId::kSoulFighter2FallingMoon
                                    : SkillId::kSoulFighter3RisingSun;
}

[[nodiscard]] bool HoldsReason(const user::User& user, const int32_t reason) {
  return std::ranges::any_of(user.temporary_stats().entries(),
                             [reason](const stat::TemporaryStatEntry& entry) {
                               return entry.reason == reason;
                             });
}

// The Falling Moon half: IndieCr and BuckShot n, the 11101022 level
size_t MakeFallingMoonStats(
    const user::User& user, const wz::SkillEntry& reason_skill,
    const std::span<stat::TemporaryStatEntry, kMaxStanceStats> entries,
    const stat::TemporaryStatClock::time_point now) {
  const stat::LearnedSkill moon =
      user.GetLearnedSkill(SkillIdValue(SkillId::kSoulFighter2FallingMoon));
  if (!moon.learned()) {
    return 0;
  }
  const stat::LearnedSkill master = user.GetLearnedSkill(
      SkillIdValue(SkillId::kSoulFighter4MasterOfTheSword));
  const int32_t critical =
      master.learned() ? master.data().indie_cr() : moon.data().indie_cr();
  size_t count = 0;
  entries[count++] =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCr, critical,
                             reason_skill, moon.level, now);
  entries[count++] =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBuckShot, moon.level,
                             reason_skill, moon.level, now);
  return count;
}

// The Rising Sun half: IndieDamR and IndieBooster, 11120010's once learned
size_t MakeRisingSunStats(
    const user::User& user, const wz::SkillEntry& reason_skill,
    const std::span<stat::TemporaryStatEntry, kMaxStanceStats> entries,
    const stat::TemporaryStatClock::time_point now) {
  const stat::LearnedSkill sun =
      user.GetLearnedSkill(SkillIdValue(SkillId::kSoulFighter3RisingSun));
  if (!sun.learned()) {
    return 0;
  }
  const bool mastered =
      user.GetLearnedSkill(SkillIdValue(SkillId::kSoulFighter4MasterOfTheSword))
          .learned();
  const stat::LearnedSkill master = user.GetLearnedSkill(
      SkillIdValue(SkillId::kSoulFighter4MasterOfTheSwordRisingSun));
  const wz::SkillLevelData data =
      mastered && master.learned() ? master.data() : sun.data();
  size_t count = 0;
  entries[count++] =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), reason_skill, sun.level, now);
  entries[count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndieBooster, data.indie_booster(), reason_skill,
      sun.level, now);
  return count;
}

[[nodiscard]] stat::TemporaryStatEntry MakePoseType(
    const user::User& user, const Pose pose, const PoseChange change,
    const stat::TemporaryStatClock::time_point now) {
  const int32_t stance_id = SkillIdValue(GetStanceSkill(pose));
  const stat::LearnedSkill stance = user.GetLearnedSkill(stance_id);
  const wz::SkillEntry* entry = stance.entry != nullptr
                                    ? stance.entry
                                    : wz::SkillInfo::Get().GetSkill(stance_id);
  stat::TemporaryStatEntry pose_type{};
  if (entry == nullptr) {
    return pose_type;
  }
  pose_type = MakeSkillTemporaryStat(CharacterTemporaryStat::kPoseType,
                                     std::to_underlying(pose), *entry,
                                     std::max(stance.level, 1), now);
  pose_type.extra[stat::kPoseTypeExtra] = std::to_underlying(change);
  HoldUntilToggledOff(pose_type, now);
  return pose_type;
}

}  // namespace

bool IsSoulFighterJob(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kSoulFighter);
}

Pose GetHeldPose(const user::User& user) {
  const stat::TemporaryStats& stats = user.temporary_stats();
  if (!stats.IsSet(CharacterTemporaryStat::kPoseType)) {
    return Pose::kNone;
  }
  const int32_t pose = stats.GetValue(CharacterTemporaryStat::kPoseType);
  if (pose == std::to_underlying(Pose::kFallingMoon)) {
    return Pose::kFallingMoon;
  }
  if (pose == std::to_underlying(Pose::kRisingSun)) {
    return Pose::kRisingSun;
  }
  return Pose::kNone;
}

bool IsEquinoxActive(const user::User& user) {
  return user.temporary_stats().IsSet(CharacterTemporaryStat::kGlimmeringTime);
}

Pose GetOtherPose(const Pose pose) {
  switch (pose) {
    case Pose::kFallingMoon:
      return Pose::kRisingSun;
    case Pose::kRisingSun:
      return Pose::kFallingMoon;
    case Pose::kNone:
      break;
  }
  return Pose::kNone;
}

size_t MakeStanceStats(
    const user::User& user, const Pose pose, const int32_t reason,
    const std::span<stat::TemporaryStatEntry, kMaxStanceStats> entries,
    const stat::TemporaryStatClock::time_point now) {
  const wz::SkillEntry* reason_skill = wz::SkillInfo::Get().GetSkill(reason);
  if (reason_skill == nullptr) {
    return 0;
  }
  switch (pose) {
    case Pose::kFallingMoon:
      return MakeFallingMoonStats(user, *reason_skill, entries, now);
    case Pose::kRisingSun:
      return MakeRisingSunStats(user, *reason_skill, entries, now);
    case Pose::kNone:
      break;
  }
  return 0;
}

void ApplyStance(user::User& user, const Pose pose, const PoseChange change) {
  if (pose == Pose::kNone) {
    return;
  }
  const int32_t other = SkillIdValue(GetStanceSkill(GetOtherPose(pose)));
  if (HoldsReason(user, other)) {
    user.ResetTemporaryStat(other);
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, kMaxStanceStats + 1> entries{};
  entries[0] = MakePoseType(user, pose, change, now);
  if (entries[0].reason == 0) {
    return;
  }
  const size_t count =
      1 + MakeStanceStats(user, pose, SkillIdValue(GetStanceSkill(pose)),
                          std::span(entries).subspan<1>(), now);
  for (stat::TemporaryStatEntry& entry : std::span(entries).first(count)) {
    HoldUntilToggledOff(entry, now);
  }
  user.SetTemporaryStat(std::span(entries).first(count));
}

void SetPoseOnly(user::User& user, const Pose pose, const PoseChange change) {
  if (pose == Pose::kNone) {
    return;
  }
  const stat::TemporaryStatEntry pose_type =
      MakePoseType(user, pose, change, stat::TemporaryStatClock::now());
  if (pose_type.reason != 0) {
    user.SetTemporaryStat(std::span(&pose_type, 1));
  }
}

// GetPoseFromSkillID 1 / 2 needs that PoseType, or Equinox's GlimmeringTime
LONEMS_JOB_SKILL_GATE(JobScope::Branch(job::Job::kSoulFighter)) {
  const int32_t pose = GetPoseFromSkillID(skill_id);
  if (pose != std::to_underlying(Pose::kFallingMoon) &&
      pose != std::to_underlying(Pose::kRisingSun)) {
    return std::nullopt;
  }
  if (IsEquinoxActive(user) || std::to_underlying(GetHeldPose(user)) == pose) {
    return std::nullopt;
  }
  return std::string_view("a pose skill without its pose");
}

// Its text: does not stack with Soul Forge, which shares LightOfSpirit
LONEMS_SKILL_HANDLER(SkillId::kSoulFighterHandOfLight) {
  const int32_t forge = SkillIdValue(SkillId::kSoulFighter4SoulForge);
  if (HoldsReason(user, forge)) {
    user.ResetTemporaryStat(forge);
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kLightOfSpirit, data.x(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

LONEMS_SKILL_HANDLER(SkillId::kSoulFighterSoulElement) {
  const stat::TemporaryStatEntry element = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kElementSoul, kElementSoulActive, skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&element, 1));
}

// Its text: prop % immobility for subTime s on each hit while it is held
LONEMS_SKILL_EVENT(SkillId::kSoulFighterSoulElement,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || attack.result == nullptr || user.dead() ||
      attack.skill_id ==
          SkillIdValue(SkillId::kSoulFighter4ImpalingRaysDummy) ||
      user.temporary_stats().GetReason(CharacterTemporaryStat::kElementSoul) !=
          skill.skill_id()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (data.prop() <= 0 || data.sub_time() <= 0) {
    return;
  }
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill.skill_id(),
      .expire =
          field::FieldClock::now() + std::chrono::seconds(data.sub_time())};
  SetHitMobStatus(user, *attack.result, std::span(&stun, 1), data.prop(),
                  kSoulElementOnBosses);
}

// Under Equinox a toggled-off pose ends Equinox and both halves with it
LONEMS_SKILL_EVENT(SkillId::kSoulFighter2FallingMoon,
                   SkillEvent::kTemporaryStatEnded) {
  if (IsEquinoxActive(user) && GetHeldPose(user) == Pose::kNone) {
    user.ResetTemporaryStat(SkillIdValue(SkillId::kSoulFighter4EquinoxCycle));
  }
}

LONEMS_SKILL_EVENT(SkillId::kSoulFighter3RisingSun,
                   SkillEvent::kTemporaryStatEnded) {
  if (IsEquinoxActive(user) && GetHeldPose(user) == Pose::kNone) {
    user.ResetTemporaryStat(SkillIdValue(SkillId::kSoulFighter4EquinoxCycle));
  }
}

}  // namespace lonems::game::skill
