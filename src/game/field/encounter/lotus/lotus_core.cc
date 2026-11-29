#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss/lotus_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/encounter/dazzle.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/fsm_skill_driver.h"
#include "game/field/encounter/lotus/lotus.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/stat/character_temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kLotusCoreLaserSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kLaser);
constexpr int32_t kLotusCoreControlSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kLaserControl);
constexpr int32_t kLotusCoreBotSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kSummon2);
constexpr int32_t kLotusDebrisStunSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kStun);
constexpr int32_t kLotusDebrisStunValue = 1;
constexpr int32_t kLotusLaserSpeedFactor = 2;

[[nodiscard]] const wz::MobSkillInfo* FindLotusCoreSkill(
    const wz::MobTemplate& core, const int32_t skill) {
  const std::span<const wz::MobSkillInfo> skills = core.skills();
  const auto found = std::ranges::find(skills, skill, &wz::MobSkillInfo::skill);
  return found != skills.end() ? &*found : nullptr;
}

[[nodiscard]] std::string_view LotusLaserChangeName(
    const LotusLaserChange change) {
  switch (change) {
    case LotusLaserChange::kReverse:
      return "reverse";
    case LotusLaserChange::kFaster:
      return "faster";
    case LotusLaserChange::kSlower:
      return "slower";
    case LotusLaserChange::kNone:
      break;
  }
  return "none";
}

[[nodiscard]] int32_t LotusRollPercent(util::Rng* rng) {
  return rng == nullptr ? constants::kLotusPercent
                        : rng->NextInt(1, constants::kLotusPercent);
}

}

bool LotusEncounter::PrepareCore(EncounterContext& context) {
  const LotusRoom& room = rooms_.front();
  const wz::MobTemplate& core =
      *wz::MobInfo::Get().GetMobTemplate(room.body_template);
  const wz::MobSkillInfo* laser =
      FindLotusCoreSkill(core, kLotusCoreLaserSkill);
  const wz::MobSkillLevelData* laser_data =
      laser == nullptr ? nullptr
                       : wz::SkillInfo::Get().GetMobSkillLevelData(
                             laser->skill, laser->level);
  if (laser_data == nullptr) {
    FailStart(context, std::format("the Core {} lists no MobSkill {} level",
                                   room.body_template, kLotusCoreLaserSkill));
    return false;
  }
  laser_.skill = laser->skill;
  laser_.level = laser->level;
  laser_.base_step = std::clamp(laser_data->x, 1, pacing_.laser_max_step);
  laser_.step = laser_.base_step;
  for (const int32_t level :
       {pacing_.laser_reverse_level, pacing_.laser_step_low_level,
        pacing_.laser_step_high_level}) {
    const wz::MobSkillLevelData* control =
        wz::SkillInfo::Get().GetMobSkillLevelData(kLotusCoreControlSkill,
                                                  level);
    if (control == nullptr || control->time <= 0) {
      FailStart(context, std::format("MobSkill {}/{} is missing or has no "
                                     "time",
                                     kLotusCoreControlSkill, level));
      return false;
    }
  }
  laser_.roll_period = std::chrono::seconds(
      wz::SkillInfo::Get()
          .GetMobSkillLevelData(kLotusCoreControlSkill,
                                pacing_.laser_reverse_level)
          ->time);
  const wz::MobSkillInfo* bots = FindLotusCoreSkill(core, kLotusCoreBotSkill);
  const wz::MobSkillLevelData* bot_data =
      bots == nullptr ? nullptr
                      : wz::SkillInfo::Get().GetMobSkillLevelData(bots->skill,
                                                                  bots->level);
  if (bot_data == nullptr || bot_data->summons.empty() ||
      bot_data->summons.size() > bot_templates_.size()) {
    FailStart(context,
              std::format("the Core {} needs a MobSkill {} level summoning 1 "
                          "to {} mobs",
                          room.body_template, kLotusCoreBotSkill,
                          bot_templates_.size()));
    return false;
  }
  bot_level_ = bots->level;
  for (const int32_t bot : bot_data->summons) {
    if (wz::MobInfo::Get().GetMobTemplate(bot) == nullptr) {
      FailStart(context, std::format("Mob.wz lacks the bot {}", bot));
      return false;
    }
    bot_templates_[bot_count_++] = bot;
  }
  return true;
}

void LotusEncounter::OnCoreBound(EncounterContext& context,
                                 const FieldClock::time_point now) {
  QueueBodyAction(context, 0,
                  mob::SetSkillSummonLimitAction{.skill_id = kLotusCoreBotSkill,
                                                 .level = bot_level_,
                                                 .limit = pacing_.bot_limit});
  laser_.fallback_at = now + pacing_.laser_fallback;
  next_bot_check_ = now + pacing_.bot_first;
}

void LotusEncounter::UpdateCore(EncounterContext& context,
                                const FieldClock::time_point now) {
  WatchLaser(context, now);
  if (laser_.started) {
    if (now >= laser_.resume_at) {
      ResumeLaser(context, now);
    }
    if (laser_.pending != LotusLaserChange::kNone && now >= laser_.apply_by) {
      ApplyLaserChange(context, now);
    }
    const bool core_casts_control_itself =
        !rooms_.front()
             .driver.Find(kLotusCoreControlSkill, pacing_.laser_reverse_level)
             .has_value();
    if (!core_casts_control_itself &&
        laser_.pending == LotusLaserChange::kNone &&
        laser_.resume_at == kLotusNever && now >= laser_.next_roll) {
      RollLaser(context, now);
    }
  }
  if (now >= next_bot_check_) {
    CastBots(context, now);
  }
}

void LotusEncounter::WatchLaser(EncounterContext& context,
                                const FieldClock::time_point now) {
  if (laser_.started) {
    return;
  }
  const LotusRoom& room = rooms_.front();
  const Field* field = context.instance().FindField(room.field_id);
  const mob::Mob* core =
      field != nullptr ? field->mob_pool().Find(room.body_id) : nullptr;
  if (core == nullptr || core->dead()) {
    return;
  }
  if (const std::optional<mob::MobLaserState>& laser = core->laser()) {
    laser_.started = true;
    laser_.step = laser->step;
    laser_.increasing = laser->increasing;
    laser_.next_roll = now + laser_.roll_period;
    laser_.fallback_at = kLotusNever;
    util::LogInfo("[Instance {}] lotus: the Core's laser {}/{} runs at step "
                  "{}, first roll in {} s",
                  context.instance_id(), laser->skill, laser->level,
                  laser->step,
                  std::chrono::duration_cast<std::chrono::seconds>(
                      laser_.roll_period)
                      .count());
    return;
  }
  if (now < laser_.fallback_at) {
    return;
  }
  laser_.fallback_at = now + pacing_.laser_fallback;
  util::Rng* rng = context.rng();
  const int32_t angle =
      rng == nullptr
          ? 0
          : rng->NextInt(0, constants::kLotusLaserStartAngles - 1);
  QueueBodyAction(context, 0,
                  mob::StartLaserAction{.skill = laser_.skill,
                                        .level = laser_.level,
                                        .step = laser_.base_step,
                                        .increasing = true,
                                        .angle = angle});
  util::LogInfo("[Instance {}] lotus: the Core has no laser {} ms after it "
                "appeared, the server starts {}/{} at {} degrees",
                context.instance_id(), pacing_.laser_fallback.count(),
                laser_.skill, laser_.level, angle);
}

LotusLaserChange LotusEncounter::PickLaserChange(
    const EncounterContext& context) const {
  if (laser_.step >= pacing_.laser_max_step &&
      laser_.step > laser_.base_step) {
    return LotusLaserChange::kSlower;
  }
  util::Rng* rng = context.rng();
  if (LotusRollPercent(rng) > pacing_.laser_change) {
    return LotusLaserChange::kNone;
  }
  const int32_t kind = LotusRollPercent(rng);
  if (kind <= pacing_.laser_reverse) {
    return LotusLaserChange::kReverse;
  }
  if (kind <= pacing_.laser_reverse + pacing_.laser_faster) {
    return UsableLaserChange(LotusLaserChange::kFaster);
  }
  return UsableLaserChange(LotusLaserChange::kSlower);
}

LotusLaserChange LotusEncounter::UsableLaserChange(
    const LotusLaserChange change) const {
  if (change == LotusLaserChange::kFaster &&
      laser_.step * kLotusLaserSpeedFactor > pacing_.laser_max_step) {
    return LotusLaserChange::kNone;
  }
  if (change == LotusLaserChange::kSlower &&
      laser_.step <= laser_.base_step) {
    return LotusLaserChange::kNone;
  }
  return change;
}

int32_t LotusEncounter::LaserCarrierLevel(const LotusLaserChange change) const {
  if (change == LotusLaserChange::kReverse) {
    return pacing_.laser_reverse_level;
  }
  const int32_t lower = change == LotusLaserChange::kFaster
                            ? laser_.step
                            : laser_.step / kLotusLaserSpeedFactor;
  return lower < laser_.base_step * kLotusLaserSpeedFactor
             ? pacing_.laser_step_low_level
             : pacing_.laser_step_high_level;
}

void LotusEncounter::RollLaser(EncounterContext& context,
                               const FieldClock::time_point now) {
  const LotusLaserChange change = PickLaserChange(context);
  if (change == LotusLaserChange::kNone) {
    laser_.next_roll = now + laser_.roll_period;
    util::LogDebug("[Instance {}] lotus: the laser roll keeps step {}",
                   context.instance_id(), laser_.step);
    return;
  }
  BeginLaserChange(context, change, now);
}

void LotusEncounter::BeginLaserChange(EncounterContext& context,
                                      const LotusLaserChange change,
                                      const FieldClock::time_point now) {
  const LotusRoom& room = rooms_.front();
  laser_.pending = change;
  laser_.pending_level = LaserCarrierLevel(change);
  laser_.apply_by = now + constants::kMobSkillCommandTimeout;
  const std::optional<FsmSkillSlot> slot =
      room.driver.Find(kLotusCoreControlSkill, laser_.pending_level);
  const std::optional<mob::MobView> core =
      context.GetMob(room.field_id, room.body_id);
  const bool commanded =
      slot && core && core->alive && !core->skill_pending &&
      !core_commanded_ &&
      context.RunMobAction(
          room.field_id, room.body_id,
          mob::CommandSkillAction{.slot = slot->slot, .scripted = true});
  core_commanded_ = core_commanded_ || commanded;
  util::LogInfo("[Instance {}] lotus: laser {} at step {}{}",
                context.instance_id(), LotusLaserChangeName(change),
                laser_.step,
                commanded ? std::format(", shown by {}/{}",
                                        kLotusCoreControlSkill,
                                        laser_.pending_level)
                          : std::string(", applied at once"));
  if (!commanded) {
    ApplyLaserChange(context, now);
  }
}

void LotusEncounter::OnLaserControlCast(EncounterContext& context,
                                        const int32_t level,
                                        const FieldClock::time_point now) {
  if (!laser_.started) {
    return;
  }
  if (laser_.pending != LotusLaserChange::kNone &&
      level == laser_.pending_level) {
    ApplyLaserChange(context, now);
    return;
  }
  if (rooms_.front().driver.Find(kLotusCoreControlSkill, level)) {
    util::LogDebug("[Instance {}] lotus: a {}/{} report with no matching "
                   "change pending, ignored",
                   context.instance_id(), kLotusCoreControlSkill, level);
    return;
  }
  if (laser_.pending != LotusLaserChange::kNone ||
      laser_.resume_at != kLotusNever) {
    return;
  }
  const LotusLaserChange change = PickLaserChange(context);
  util::LogDebug("[Instance {}] lotus: the Core cast {}/{} itself, laser {}",
                 context.instance_id(), kLotusCoreControlSkill, level,
                 LotusLaserChangeName(change));
  if (change != LotusLaserChange::kNone) {
    laser_.pending = change;
    ApplyLaserChange(context, now);
  }
}

std::optional<int32_t> LotusEncounter::LaserAngleNow(
    const EncounterContext& context, const FieldClock::time_point now) const {
  const LotusRoom& room = rooms_.front();
  const Field* field = context.instance().FindField(room.field_id);
  const mob::Mob* core =
      field != nullptr ? field->mob_pool().Find(room.body_id) : nullptr;
  if (core == nullptr || core->dead() || !core->laser()) {
    return std::nullopt;
  }
  return core->laser()->AngleAt(now);
}

void LotusEncounter::ApplyLaserChange(EncounterContext& context,
                                      const FieldClock::time_point now) {
  const LotusLaserChange change = laser_.pending;
  laser_.pending = LotusLaserChange::kNone;
  laser_.apply_by = kLotusNever;
  laser_.next_roll = now + laser_.roll_period;
  const std::optional<int32_t> angle = LaserAngleNow(context, now);
  if (!angle || UsableLaserChange(change) == LotusLaserChange::kNone) {
    return;
  }
  int32_t step = laser_.step;
  if (change == LotusLaserChange::kReverse) {
    step = 0;
    laser_.resume_at = now + pacing_.laser_hold;
  } else if (change == LotusLaserChange::kFaster) {
    laser_.step = std::min(laser_.step * kLotusLaserSpeedFactor,
                           pacing_.laser_max_step);
    step = laser_.step;
  } else {
    laser_.step =
        std::max(laser_.step / kLotusLaserSpeedFactor, laser_.base_step);
    step = laser_.step;
  }
  QueueBodyAction(context, 0,
                  mob::LaserMotionAction{.angle = *angle,
                                         .step = step,
                                         .increasing = laser_.increasing});
  util::LogDebug("[Instance {}] lotus: laser {} at {} degrees, step {}",
                 context.instance_id(), LotusLaserChangeName(change), *angle,
                 step);
}

void LotusEncounter::ResumeLaser(EncounterContext& context,
                                 const FieldClock::time_point now) {
  laser_.resume_at = kLotusNever;
  const std::optional<int32_t> angle = LaserAngleNow(context, now);
  if (!angle) {
    return;
  }
  laser_.increasing = !laser_.increasing;
  QueueBodyAction(context, 0,
                  mob::LaserMotionAction{.angle = *angle,
                                         .step = laser_.step,
                                         .increasing = laser_.increasing});
  util::LogDebug("[Instance {}] lotus: laser turns {} again at {} degrees",
                 context.instance_id(),
                 laser_.increasing ? "counter-clockwise" : "clockwise", *angle);
}

void LotusEncounter::ForceLaserChange(EncounterContext& context,
                                      const LotusLaserChange change) {
  if (room_index_ != 0 || step_ != LotusStep::kFighting || !laser_.started ||
      laser_.pending != LotusLaserChange::kNone ||
      laser_.resume_at != kLotusNever ||
      UsableLaserChange(change) == LotusLaserChange::kNone) {
    util::LogInfo("[Instance {}] lotus: forced laser {} refused at step {}",
                  context.instance_id(), LotusLaserChangeName(change),
                  laser_.step);
    return;
  }
  BeginLaserChange(context, change, context.now());
}

void LotusEncounter::CastBots(EncounterContext& context,
                              const FieldClock::time_point now) {
  next_bot_check_ = now + constants::kLotusPollPeriod;
  if (laser_.started && laser_.pending == LotusLaserChange::kNone &&
      laser_.resume_at == kLotusNever && now >= laser_.next_roll) {
    return;
  }
  const LotusRoom& room = rooms_.front();
  const std::optional<mob::MobView> core =
      context.GetMob(room.field_id, room.body_id);
  if (core_commanded_ || !core || !core->alive || core->skill_pending) {
    return;
  }
  const size_t alive = context.CountMobs(
      room.field_id, std::span(bot_templates_).first(bot_count_));
  if (std::cmp_greater_equal(alive, pacing_.bot_limit)) {
    return;
  }
  const std::optional<FsmSkillSlot> slot = room.driver.Due(
      FsmSkillGate{.skill = kLotusCoreBotSkill,
                   .level = bot_level_,
                   .interval = pacing_.bot_interval},
      *core, now);
  if (!slot) {
    return;
  }
  if (!context.RunMobAction(
          room.field_id, room.body_id,
          mob::CommandSkillAction{.slot = slot->slot, .scripted = true})) {
    util::LogWarn("[Instance {}] lotus: the bot cast not queued",
                  context.instance_id());
    return;
  }
  core_commanded_ = true;
  rooms_.front().driver.MarkCast(slot->slot, now);
  util::LogDebug("[Instance {}] lotus: bots {}/{} commanded, {} alive",
                 context.instance_id(), kLotusCoreBotSkill, bot_level_, alive);
}

FieldClock::time_point LotusEncounter::next_core_due() const {
  if (rooms_.front().body_id == 0 || step_ != LotusStep::kFighting) {
    return kLotusNever;
  }
  return std::min({laser_.started ? kLotusNever : laser_.fallback_at,
                   laser_.next_roll, laser_.apply_by, laser_.resume_at,
                   next_bot_check_});
}

void LotusEncounter::OnObtacleAtomHit(EncounterContext& context,
                                      const uint32_t character_id,
                                      const int32_t field_id,
                                      const uint32_t atom_type) {
  if (!ready_ || !running() || !RoomIndexOf(field_id)) {
    return;
  }
  const std::span<const LotusDebrisKind> kinds =
      std::span(debris_).first(debris_count_);
  const auto kind = std::ranges::find(kinds, atom_type, &LotusDebrisKind::type);
  if (kind == kinds.end() || kind->stun_seconds <= 0) {
    return;
  }
  user::User* user = context.instance().FindUser(character_id);
  if (user == nullptr || user->dead() || user->field() == nullptr ||
      user->field()->field_id() != field_id) {
    return;
  }
  SetEncounterStat(
      *user, stat::CharacterTemporaryStat::kStun, kLotusDebrisStunValue,
      mob::MobSkillReason(kLotusDebrisStunSkill, pacing_.debris_stun_level),
      kind->stun_seconds, context.now());
  util::LogDebug("[Instance {}] lotus: debris {} stuns {} for {} s",
                 context.instance_id(), atom_type, character_id,
                 kind->stun_seconds);
}

}
