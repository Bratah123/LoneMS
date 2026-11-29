#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss/lotus_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/fsm_skill_driver.h"
#include "game/field/encounter/lotus/lotus.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

using net::packets::mob_pool::MobSkillDelayRect;

constexpr int32_t kLotusBeamSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kDelayedAreaLaunch);
constexpr int32_t kLotusBounceSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kBounceAttack);
constexpr int32_t kLotusUltimateSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kSequencedAreaStrike);
constexpr int32_t kLotusPullSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kPullArea);
constexpr int32_t kLotusPlateSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kDebuffArea);
constexpr int32_t kLotusNoSequenceDelay = 0;
constexpr int32_t kLotusUnreadTossParam = 0;
constexpr int32_t kLotusFullTurnDegrees = 360;
constexpr double kLotusHalfTurnDegrees = 180.0;
constexpr int32_t kLotusMsPerSecond = 1000;
constexpr bool kLotusSlabUsesIngArt = true;
constexpr std::string_view kLotusOtherSkillKey = "otherSkill";
constexpr std::string_view kLotusOtherSkillIdKey = "otherSkillID";
constexpr std::string_view kLotusOtherSkillLevelKey = "otherSkillLev";
constexpr std::string_view kLotusAffectedSkillKey = "affectedOtherSkill";
constexpr std::string_view kLotusAffectedSkillIdKey = "affectedOtherSkillID";
constexpr std::string_view kLotusAffectedSkillLevelKey =
    "affectedOtherSkillLev";
constexpr std::string_view kLotusSecondRectStartKey = "lt2";
constexpr std::string_view kLotusSecondRectEndKey = "rb2";
constexpr std::string_view kLotusNoGravityKey = "noGravity";
constexpr std::string_view kLotusKeepOnTouchKey = "notDestroyByCollide";
constexpr std::string_view kLotusLaneCountKey = "areaSequenceRandomSplit";
constexpr std::string_view kLotusSequenceDelayKey = "areaSequenceDelay";
constexpr std::string_view kLotusForceXKey = "forcex";

struct LotusSkillRef {
  int32_t skill = 0;
  int32_t level = 0;
};

[[nodiscard]] const wz::MobSkillLevelData* LotusLevel(const int32_t skill,
                                                      const int32_t level) {
  return wz::SkillInfo::Get().GetMobSkillLevelData(skill, level);
}

[[nodiscard]] std::optional<LotusSkillRef> LotusLinkedSkill(
    const wz::WzProperty& node, const std::string_view id_key,
    const std::string_view level_key) {
  if (!node.valid()) {
    return std::nullopt;
  }
  wz::WzProperty entry = node;
  if (!node[id_key].valid()) {
    entry = node.child_count() > 0 ? node.child(0) : wz::WzProperty();
  }
  const LotusSkillRef linked{.skill = entry.GetInt(id_key, 0),
                             .level = entry.GetInt(level_key, 0)};
  if (linked.skill <= 0 || linked.level <= 0 ||
      LotusLevel(linked.skill, linked.level) == nullptr) {
    return std::nullopt;
  }
  return linked;
}

[[nodiscard]] bool IsLotusSlabLevel(const wz::MobSkillLevelData& data) {
  return data.property[kLotusOtherSkillKey].valid();
}

[[nodiscard]] bool IsLotusDelaySkill(const int32_t skill,
                                     const int32_t level) {
  if (skill == kLotusBeamSkill || skill == kLotusUltimateSkill) {
    return true;
  }
  const wz::MobSkillLevelData* data = LotusLevel(skill, level);
  return skill == kLotusBounceSkill && data != nullptr &&
         IsLotusSlabLevel(*data);
}

[[nodiscard]] FieldClock::duration LotusEntryDelay(
    const wz::MobTemplate& body, const int32_t skill, const int32_t level) {
  for (const wz::MobSkillInfo& entry : body.skills()) {
    if (entry.skill == skill && entry.level == level) {
      return std::chrono::milliseconds(std::max(entry.skill_after, 0));
    }
  }
  return {};
}

[[nodiscard]] FieldClock::duration LotusMs(const int32_t ms) {
  return std::chrono::milliseconds(std::max(ms, 0));
}

[[nodiscard]] int32_t LotusLifetimeMs(const wz::MobSkillLevelData& data) {
  return std::max(data.time, 0) * kLotusMsPerSecond;
}

[[nodiscard]] int32_t LotusPick(util::Rng* rng, const int32_t low,
                                const int32_t high) {
  if (rng == nullptr || high <= low) {
    return low;
  }
  return rng->NextInt(low, high);
}

[[nodiscard]] MobSkillDelayRect LotusRectAt(const wz::MobSkillLevelData& data,
                                            const int32_t x,
                                            const int32_t y) {
  return MobSkillDelayRect{.left = x + data.lt.x,
                           .top = y + data.lt.y,
                           .right = x + data.rb.x,
                           .bottom = y + data.rb.y};
}

[[nodiscard]] int32_t LotusCentreIn(util::Rng* rng,
                                    const wz::MobSkillLevelData& data,
                                    const int32_t left, const int32_t right) {
  const int32_t low = left - data.lt.x;
  const int32_t high = right - data.rb.x;
  if (low > high) {
    return left + ((right - left) / 2);
  }
  return LotusPick(rng, low, high);
}

[[nodiscard]] bool LotusRectHolds(const MobSkillDelayRect& rect,
                                  const int32_t x, const int32_t y) {
  return x >= rect.left - constants::kLotusStrikeRectSlack &&
         x <= rect.right + constants::kLotusStrikeRectSlack &&
         y >= rect.top - constants::kLotusStrikeRectSlack &&
         y <= rect.bottom + constants::kLotusStrikeRectSlack;
}

[[nodiscard]] uint32_t LotusForceWord(const int32_t power,
                                      const int32_t reach) {
  const auto high = static_cast<uint16_t>(
      std::clamp<int32_t>(power, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
  const auto low = static_cast<uint16_t>(
      std::clamp<int32_t>(reach, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
  return (uint32_t{high} << 16U) | uint32_t{low};
}

[[nodiscard]] net::OutPacket LotusSpherePacket(
    const ObjectId mob_id, const int32_t level,
    const wz::MobSkillLevelData& data, const LotusBall& ball,
    const int32_t lifetime_ms) {
  const wz::WzVector growth =
      data.property[kLotusSecondRectStartKey].GetVector();
  const wz::WzVector speed = data.property[kLotusSecondRectEndKey].GetVector();
  const std::array balls{net::packets::mob_pool::BounceAttackBall{
      .ball_id = ball.id, .vx = ball.vx, .vy = ball.vy}};
  return net::packets::mob_pool::BounceAttackBalls(
      mob_id,
      net::packets::mob_pool::BounceAttackBallInfo{
          .skill = kLotusBounceSkill,
          .level = level,
          .x = data.x,
          .y = data.y,
          .balls = balls,
          .friction = data.z,
          .restitution = data.w,
          .lifetime_ms = lifetime_ms,
          .start_delay_ms = 0,
          .no_gravity = data.property.GetInt(kLotusNoGravityKey, 0) != 0,
          .extended = data.property.GetInt(kLotusKeepOnTouchKey, 0) != 0,
          .growth = growth.x,
          .max_scale = growth.y,
          .radius_trim = data.lt.x,
          .spin = speed.y});
}

}

void LotusEncounter::OnBodySkillUsed(EncounterContext& context,
                                     const mob::Mob& mob, const size_t room,
                                     const int32_t skill, const int32_t level) {
  const wz::MobSkillLevelData* data = LotusLevel(skill, level);
  if (data == nullptr) {
    return;
  }
  const FieldClock::time_point now = context.now();
  const int32_t field_id = rooms_[room].field_id;
  const FieldClock::time_point start =
      now + LotusEntryDelay(mob.mob_template(), skill, level);
  const LotusPendingEffect effect{.field_id = field_id,
                                  .mob_id = mob.object_id(),
                                  .skill = skill,
                                  .level = level,
                                  .due = start};
  const FieldClock::duration delay = LotusMs(data->skill_after);
  if (skill == kLotusBeamSkill) {
    if (ClaimDelay(context, mob, field_id, skill, level,
                   start + delay + pacing_.strike_grace)) {
      LotusPendingEffect warning = effect;
      warning.kind = LotusEffectKind::kBeamWarning;
      if (!QueueEffect(context, warning)) {
        FinishDelay(warning);
      }
    }
    return;
  }
  if (skill == kLotusBounceSkill) {
    LotusPendingEffect bounce = effect;
    if (!IsLotusSlabLevel(*data)) {
      bounce.kind = LotusEffectKind::kSphere;
      QueueEffect(context, bounce);
      return;
    }
    if (ClaimDelay(context, mob, field_id, skill, level, start + delay)) {
      bounce.kind = LotusEffectKind::kSlabWarning;
      if (!QueueEffect(context, bounce)) {
        FinishDelay(bounce);
      }
    }
    return;
  }
  if (skill == kLotusUltimateSkill) {
    const int32_t count = std::clamp<int32_t>(
        data->count, 1, static_cast<int32_t>(constants::kMaxLotusDelayRects));
    const FieldClock::duration sequence =
        LotusMs(data->property.GetInt(kLotusSequenceDelayKey, 0));
    if (ClaimDelay(context, mob, field_id, skill, level,
                   start + delay * 2 + sequence * (count - 1) +
                       pacing_.strike_grace)) {
      LotusPendingEffect warning = effect;
      warning.kind = LotusEffectKind::kUltimateWarning;
      if (!QueueEffect(context, warning)) {
        FinishDelay(warning);
      }
    }
    return;
  }
  if (skill == kLotusPullSkill || skill == kLotusPlateSkill) {
    LotusPendingEffect area = effect;
    area.kind = skill == kLotusPullSkill ? LotusEffectKind::kPull
                                         : LotusEffectKind::kPlate;
    QueueEffect(context, area);
  }
}

bool LotusEncounter::ClaimDelay(EncounterContext& context, const mob::Mob& mob,
                                const int32_t field_id, const int32_t skill,
                                const int32_t level,
                                const FieldClock::time_point busy_until) {
  if (DelayRunsFor(mob.object_id(), context.now())) {
    util::LogWarn("[Instance {}] lotus: body {} cast {}/{} while its {}/{} "
                  "delay runs, refused",
                  context.instance_id(), mob.template_id(), skill, level,
                  delay_.skill, delay_.level);
    return false;
  }
  delay_ = LotusDelayCast{.mob_id = mob.object_id(),
                          .field_id = field_id,
                          .skill = skill,
                          .level = level,
                          .steps_left = true,
                          .busy_until = busy_until};
  HoldOtherDelaySkills(context, mob, field_id, skill, level, busy_until);
  return true;
}

bool LotusEncounter::DelayRunsFor(const ObjectId mob_id,
                                  const FieldClock::time_point now) const {
  return delay_.mob_id == mob_id && delay_.steps_left &&
         now < delay_.busy_until + constants::kLotusDelayStepSlack;
}

void LotusEncounter::ExtendDelay(EncounterContext& context,
                                 const LotusPendingEffect& effect,
                                 const FieldClock::time_point busy_until) {
  if (busy_until <= delay_.busy_until) {
    return;
  }
  delay_.busy_until = busy_until;
  const Field* field = context.instance().FindField(effect.field_id);
  const mob::Mob* mob =
      field != nullptr ? field->mob_pool().Find(effect.mob_id) : nullptr;
  if (mob != nullptr) {
    HoldOtherDelaySkills(context, *mob, effect.field_id, effect.skill,
                         effect.level, busy_until);
  }
}

void LotusEncounter::FinishDelay(const LotusPendingEffect& effect) {
  if (delay_.mob_id == effect.mob_id && delay_.skill == effect.skill) {
    delay_.steps_left = false;
  }
}

void LotusEncounter::HoldOtherDelaySkills(
    EncounterContext& context, const mob::Mob& mob, const int32_t field_id,
    const int32_t skill, const int32_t level,
    const FieldClock::time_point busy_until) {
  const auto hold = std::chrono::duration_cast<std::chrono::milliseconds>(
      busy_until - context.now());
  if (hold.count() <= 0) {
    return;
  }
  const std::span<const wz::MobSkillInfo> skills = mob.mob_template().skills();
  for (size_t slot = 0; slot < skills.size(); ++slot) {
    const wz::MobSkillInfo& entry = skills[slot];
    if ((entry.skill == skill && entry.level == level) ||
        !IsLotusDelaySkill(entry.skill, entry.level) ||
        !std::in_range<uint8_t>(slot)) {
      continue;
    }
    if (!context.RunMobAction(
            field_id, mob.object_id(),
            mob::DelaySkillSlotAction{.slot = static_cast<uint8_t>(slot),
                                      .delay = hold})) {
      util::LogWarn("[Instance {}] lotus: the hold of slot {} not queued",
                    context.instance_id(), slot);
    }
  }
}

bool LotusEncounter::QueueEffect(EncounterContext& context,
                                 const LotusPendingEffect& effect) {
  if (effect_count_ == effects_.size()) {
    util::LogWarn("[Instance {}] lotus: {} effects pending, {}/{} dropped",
                  context.instance_id(), effects_.size(), effect.skill,
                  effect.level);
    return false;
  }
  effects_[effect_count_++] = effect;
  return true;
}

void LotusEncounter::DropRoomEffects(const int32_t field_id) {
  const auto removed = std::ranges::remove(
      std::span(effects_).first(effect_count_), field_id,
      &LotusPendingEffect::field_id);
  effect_count_ -= removed.size();
}

FieldClock::time_point LotusEncounter::next_effect_due() const {
  FieldClock::time_point next = kLotusNever;
  for (const LotusPendingEffect& effect :
       std::span(effects_).first(effect_count_)) {
    next = std::min(next, effect.due);
  }
  return next;
}

void LotusEncounter::UpdateEffects(EncounterContext& context,
                                   const FieldClock::time_point now) {
  std::array<LotusPendingEffect, constants::kMaxLotusPendingEffects> due{};
  size_t due_count = 0;
  size_t kept = 0;
  for (size_t index = 0; index < effect_count_; ++index) {
    if (effects_[index].due <= now) {
      due[due_count++] = effects_[index];
    } else {
      effects_[kept++] = effects_[index];
    }
  }
  effect_count_ = kept;
  for (const LotusPendingEffect& effect : std::span(due).first(due_count)) {
    if (!running()) {
      return;
    }
    RunEffect(context, effect, now);
  }
}

void LotusEncounter::RunEffect(EncounterContext& context,
                               const LotusPendingEffect& effect,
                               const FieldClock::time_point now) {
  const wz::MobSkillLevelData* data = LotusLevel(effect.skill, effect.level);
  const std::optional<mob::MobView> body =
      context.GetMob(effect.field_id, effect.mob_id);
  if (data == nullptr || !body || !body->alive) {
    return;
  }
  switch (effect.kind) {
    case LotusEffectKind::kBeamWarning:
      SendBeamWarning(context, effect, *data, now);
      return;
    case LotusEffectKind::kBeamStrike:
      StrikeBeams(context, effect, *data);
      return;
    case LotusEffectKind::kSlabWarning:
      SendSlabWarning(context, effect, *data, now);
      return;
    case LotusEffectKind::kSlabDrop:
      DropSlabs(context, effect, *data, now);
      return;
    case LotusEffectKind::kFloor:
      LayFloor(context, effect, *data);
      return;
    case LotusEffectKind::kSphere:
      LaunchSphere(context, effect, *data, now);
      return;
    case LotusEffectKind::kUltimateWarning:
      SendUltimateWarning(context, effect, *data, now);
      return;
    case LotusEffectKind::kUltimateStrike:
      StrikeUltimate(context, effect, *data, now);
      return;
    case LotusEffectKind::kPull:
      LayPull(context, effect, *data);
      return;
    case LotusEffectKind::kPlate:
      LayPlate(context, effect, *data);
      return;
  }
}

void LotusEncounter::SendBeamWarning(EncounterContext& context,
                                     const LotusPendingEffect& effect,
                                     const wz::MobSkillLevelData& data,
                                     const FieldClock::time_point now) {
  if (delay_.mob_id != effect.mob_id || delay_.skill != effect.skill ||
      !delay_.steps_left) {
    return;
  }
  const ObtacleAtomRainFloor& floor = current_room().rain.floor();
  util::Rng* rng = context.rng();
  std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
  const size_t living = context.FindLivingUsers(effect.field_id, users);
  const size_t count = std::min(static_cast<size_t>(pacing_.beam_count),
                                delay_.rects.size());
  for (size_t index = 0; index < count; ++index) {
    int32_t x = LotusPick(rng, floor.left, floor.right);
    if (index < living) {
      const auto pick = static_cast<size_t>(LotusPick(
          rng, static_cast<int32_t>(index), static_cast<int32_t>(living) - 1));
      std::swap(users[index], users[pick]);
      x = std::clamp<int32_t>(users[index].x, floor.left, floor.right);
    }
    delay_.rects[index] = LotusRectAt(data, x, floor.y);
  }
  delay_.rect_count = count;
  const std::span<const MobSkillDelayRect> rects =
      std::span(delay_.rects).first(count);
  context.Broadcast(effect.field_id,
                    net::packets::mob_pool::MobSkillDelay(
                        effect.mob_id, data.skill_after, effect.skill,
                        effect.level, kLotusNoSequenceDelay, rects));
  LotusPendingEffect strike = effect;
  strike.kind = LotusEffectKind::kBeamStrike;
  strike.due = now + LotusMs(data.skill_after) + pacing_.strike_grace;
  ExtendDelay(context, strike, strike.due);
  if (!QueueEffect(context, strike)) {
    FinishDelay(strike);
  }
}

void LotusEncounter::StrikeBeams(EncounterContext& context,
                                 const LotusPendingEffect& effect,
                                 const wz::MobSkillLevelData& data) {
  if (delay_.mob_id != effect.mob_id || delay_.skill != effect.skill ||
      !delay_.steps_left) {
    return;
  }
  StrikeUsersIn(context, effect.field_id,
                std::span(delay_.rects).first(delay_.rect_count),
                data.fix_dam_r, data.x, effect.mob_id);
  FinishDelay(effect);
}

void LotusEncounter::SendSlabWarning(EncounterContext& context,
                                     const LotusPendingEffect& effect,
                                     const wz::MobSkillLevelData& data,
                                     const FieldClock::time_point now) {
  if (delay_.mob_id != effect.mob_id || delay_.skill != effect.skill ||
      !delay_.steps_left) {
    return;
  }
  const ObtacleAtomRainFloor& floor = current_room().rain.floor();
  util::Rng* rng = context.rng();
  const size_t count = std::clamp<size_t>(
      static_cast<size_t>(std::max(data.count, 1)), 1, delay_.rects.size());
  const int32_t width = floor.right - floor.left;
  for (size_t index = 0; index < count; ++index) {
    const int32_t left =
        floor.left + static_cast<int32_t>(width * static_cast<int64_t>(index) /
                                          static_cast<int64_t>(count));
    const int32_t right =
        floor.left +
        static_cast<int32_t>(width * static_cast<int64_t>(index + 1) /
                             static_cast<int64_t>(count));
    delay_.rects[index] =
        LotusRectAt(data, LotusCentreIn(rng, data, left, right), floor.y);
  }
  delay_.rect_count = count;
  context.Broadcast(effect.field_id,
                    net::packets::mob_pool::MobSkillDelay(
                        effect.mob_id, data.skill_after, effect.skill,
                        effect.level, kLotusNoSequenceDelay,
                        std::span(delay_.rects).first(count)));
  LotusPendingEffect drop = effect;
  drop.kind = LotusEffectKind::kSlabDrop;
  drop.due = now + LotusMs(data.skill_after);
  ExtendDelay(context, drop, drop.due);
  if (!QueueEffect(context, drop)) {
    FinishDelay(drop);
  }
}

void LotusEncounter::DropSlabs(EncounterContext& context,
                               const LotusPendingEffect& effect,
                               const wz::MobSkillLevelData& data,
                               const FieldClock::time_point now) {
  if (delay_.mob_id != effect.mob_id || delay_.skill != effect.skill ||
      !delay_.steps_left || delay_.rect_count == 0) {
    return;
  }
  std::array<uint32_t, constants::kMaxLotusDelayRects> ids{};
  const int32_t lifetime_ms = LotusLifetimeMs(data);
  for (size_t index = 0; index < delay_.rect_count; ++index) {
    ids[index] = NextBallId();
    LotusBall* ball = AddBall(now);
    if (ball == nullptr) {
      util::LogWarn("[Instance {}] lotus: {} balls live, slab {} untracked",
                    context.instance_id(), balls_.size(), ids[index]);
      continue;
    }
    *ball = LotusBall{
        .id = ids[index],
        .kind = LotusBallKind::kSlab,
        .field_id = effect.field_id,
        .mob_id = effect.mob_id,
        .level = effect.level,
        .left = delay_.rects[index].left,
        .right = delay_.rects[index].right,
        .sent_at = now,
        .hittable_until =
            now + pacing_.slab_fall + constants::kLotusHitReportSlack,
        .expires = now + LotusMs(lifetime_ms)};
  }
  context.Broadcast(
      effect.field_id,
      net::packets::mob_pool::BounceAttackDrop(
          effect.mob_id, net::packets::mob_pool::BounceAttackDropInfo{
                             .skill = effect.skill,
                             .level = effect.level,
                             .use_ing_art = kLotusSlabUsesIngArt,
                             .y_offset = data.y,
                             .density = data.x,
                             .friction = data.z,
                             .restitution = data.w,
                             .lifetime_ms = lifetime_ms,
                             .ball_ids = std::span(ids).first(
                                 delay_.rect_count)}));
  FinishDelay(effect);
  LotusPendingEffect floor = effect;
  floor.kind = LotusEffectKind::kFloor;
  floor.due = now + pacing_.slab_fall + pacing_.floor_delay;
  QueueEffect(context, floor);
}

void LotusEncounter::LayFloor(EncounterContext& context,
                              const LotusPendingEffect& effect,
                              const wz::MobSkillLevelData& data) {
  const std::optional<LotusSkillRef> other =
      LotusLinkedSkill(data.property[kLotusOtherSkillKey],
                       kLotusOtherSkillIdKey, kLotusOtherSkillLevelKey);
  const std::optional<mob::MobView> body =
      context.GetMob(effect.field_id, effect.mob_id);
  if (!other || !body) {
    return;
  }
  const wz::MobSkillLevelData& floor_data =
      *LotusLevel(other->skill, other->level);
  const ObtacleAtomRainFloor& floor = current_room().rain.floor();
  int32_t left = body->x - floor_data.lt.x;
  int32_t right = body->x + floor_data.lt.x;
  if (const std::optional<FieldBounds> bounds =
          context.GetFieldBounds(effect.field_id)) {
    left = std::max(left, bounds->left);
    right = std::min(right, bounds->right);
  }
  if (!context.CreateMobArea(EncounterMobArea{
          .field_id = effect.field_id,
          .mob_id = effect.mob_id,
          .skill = other->skill,
          .level = other->level,
          .left = left,
          .top = floor.y - floor_data.lt.y,
          .right = right,
          .bottom = floor.y + constants::kLotusFloorAreaDepth,
          .elem_attr = GetAffectedAreaElement(floor_data.elem_attr),
          .duration = std::chrono::seconds(std::max(floor_data.time, 0))})) {
    util::LogWarn("[Instance {}] lotus: floor {}/{} not queued",
                  context.instance_id(), other->skill, other->level);
  }
}

void LotusEncounter::LaunchSphere(EncounterContext& context,
                                  const LotusPendingEffect& effect,
                                  const wz::MobSkillLevelData& data,
                                  const FieldClock::time_point now) {
  LotusBall* ball = AddBall(now);
  if (ball == nullptr) {
    util::LogWarn("[Instance {}] lotus: {} balls live, sphere {}/{} dropped",
                  context.instance_id(), balls_.size(), effect.skill,
                  effect.level);
    return;
  }
  const int32_t speed = data.property[kLotusSecondRectEndKey].GetVector().x;
  const double radians =
      LotusPick(context.rng(), 0, kLotusFullTurnDegrees - 1) *
      std::numbers::pi / kLotusHalfTurnDegrees;
  const int32_t lifetime_ms = LotusLifetimeMs(data);
  *ball = LotusBall{
      .id = NextBallId(),
      .kind = LotusBallKind::kSphere,
      .field_id = effect.field_id,
      .mob_id = effect.mob_id,
      .level = effect.level,
      .vx = static_cast<int32_t>(std::lround(speed * std::cos(radians))),
      .vy = static_cast<int32_t>(std::lround(speed * std::sin(radians))),
      .sent_at = now,
      .hittable_until =
          now + LotusMs(lifetime_ms) + constants::kLotusHitReportSlack,
      .expires = now + LotusMs(lifetime_ms)};
  context.Broadcast(effect.field_id,
                    LotusSpherePacket(effect.mob_id, effect.level, data, *ball,
                                      lifetime_ms));
}

void LotusEncounter::SendUltimateWarning(EncounterContext& context,
                                         const LotusPendingEffect& effect,
                                         const wz::MobSkillLevelData& data,
                                         const FieldClock::time_point now) {
  if (delay_.mob_id != effect.mob_id || delay_.skill != effect.skill ||
      !delay_.steps_left) {
    return;
  }
  const ObtacleAtomRainFloor& floor = current_room().rain.floor();
  util::Rng* rng = context.rng();
  const size_t count = std::clamp<size_t>(
      static_cast<size_t>(std::max(data.count, 1)), 1, delay_.rects.size());
  const int32_t lanes =
      std::max(data.property.GetInt(kLotusLaneCountKey, 1), 1);
  const int32_t sequence_ms =
      std::max(data.property.GetInt(kLotusSequenceDelayKey, 0), 0);
  const int32_t width = floor.right - floor.left;
  int32_t previous = -1;
  for (size_t index = 0; index < count; ++index) {
    int32_t lane = LotusPick(rng, 0, lanes - 1);
    if (lanes > 1 && lane == previous) {
      lane = (lane + LotusPick(rng, 1, lanes - 1)) % lanes;
    }
    previous = lane;
    const int32_t left =
        floor.left + static_cast<int32_t>(int64_t{width} * lane / lanes);
    const int32_t right =
        floor.left + static_cast<int32_t>(int64_t{width} * (lane + 1) / lanes);
    delay_.rects[index] =
        LotusRectAt(data, LotusCentreIn(rng, data, left, right), floor.y);
  }
  delay_.rect_count = count;
  context.Broadcast(effect.field_id,
                    net::packets::mob_pool::MobSkillDelay(
                        effect.mob_id, data.skill_after, effect.skill,
                        effect.level, sequence_ms,
                        std::span(delay_.rects).first(count)));
  LotusPendingEffect strike = effect;
  strike.kind = LotusEffectKind::kUltimateStrike;
  strike.index = 0;
  strike.due = now + LotusMs(data.skill_after) * 2 + pacing_.strike_grace;
  const FieldClock::time_point last_strike =
      strike.due + LotusMs(sequence_ms) * static_cast<int32_t>(count - 1);
  ExtendDelay(context, strike, last_strike);
  if (!QueueEffect(context, strike)) {
    FinishDelay(strike);
  }
}

void LotusEncounter::StrikeUltimate(
    EncounterContext& context, const LotusPendingEffect& effect,
    const wz::MobSkillLevelData& data,
    [[maybe_unused]] const FieldClock::time_point now) {
  if (delay_.mob_id != effect.mob_id || delay_.skill != effect.skill ||
      !delay_.steps_left || effect.index >= delay_.rect_count) {
    return;
  }
  StrikeUsersIn(context, effect.field_id,
                std::span(delay_.rects).subspan(effect.index, 1),
                data.fix_dam_r, std::nullopt, effect.mob_id);
  if (static_cast<size_t>(effect.index) + 1 >= delay_.rect_count) {
    FinishDelay(effect);
    return;
  }
  LotusPendingEffect next = effect;
  ++next.index;
  next.due =
      effect.due +
      LotusMs(std::max(data.property.GetInt(kLotusSequenceDelayKey, 0), 0));
  ExtendDelay(context, next, next.due);
  if (!QueueEffect(context, next)) {
    FinishDelay(next);
  }
}

void LotusEncounter::LayPull(EncounterContext& context,
                             const LotusPendingEffect& effect,
                             const wz::MobSkillLevelData& data) {
  const std::optional<mob::MobView> body =
      context.GetMob(effect.field_id, effect.mob_id);
  if (!body) {
    return;
  }
  const MobSkillDelayRect rect = LotusRectAt(data, body->x, body->y);
  if (!context.CreateMobArea(EncounterMobArea{
          .field_id = effect.field_id,
          .mob_id = effect.mob_id,
          .skill = effect.skill,
          .level = effect.level,
          .left = rect.left,
          .top = rect.top,
          .right = rect.right,
          .bottom = rect.bottom,
          .elem_attr = GetAffectedAreaElement(data.elem_attr),
          .force = LotusForceWord(data.force,
                                  data.property.GetInt(kLotusForceXKey, 0)),
          .option = body->x,
          .option_flag = true,
          .duration = std::chrono::seconds(std::max(data.time, 0))})) {
    util::LogWarn("[Instance {}] lotus: pull {}/{} not queued",
                  context.instance_id(), effect.skill, effect.level);
  }
}

void LotusEncounter::LayPlate(EncounterContext& context,
                              const LotusPendingEffect& effect,
                              const wz::MobSkillLevelData& data) {
  const std::optional<mob::MobView> body =
      context.GetMob(effect.field_id, effect.mob_id);
  if (!body) {
    return;
  }
  const ObtacleAtomRainFloor& floor = current_room().rain.floor();
  std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
  const size_t living = context.FindLivingUsers(effect.field_id, users);
  int32_t x = body->x;
  if (living > 0) {
    const int32_t pick =
        LotusPick(context.rng(), 0, static_cast<int32_t>(living) - 1);
    x = users[static_cast<size_t>(pick)].x;
  }
  const MobSkillDelayRect rect =
      LotusRectAt(data, std::clamp(x, floor.left, floor.right), floor.y);
  if (!context.CreateMobArea(EncounterMobArea{
          .field_id = effect.field_id,
          .mob_id = effect.mob_id,
          .skill = effect.skill,
          .level = effect.level,
          .left = rect.left,
          .top = rect.top,
          .right = rect.right,
          .bottom = rect.bottom,
          .elem_attr = GetAffectedAreaElement(data.elem_attr),
          .duration = std::chrono::seconds(std::max(data.time, 0))})) {
    util::LogWarn("[Instance {}] lotus: plate {}/{} not queued",
                  context.instance_id(), effect.skill, effect.level);
  }
}

void LotusEncounter::StrikeUsersIn(
    EncounterContext& context, const int32_t field_id,
    const std::span<const MobSkillDelayRect> rects, const int32_t percent,
    const std::optional<int32_t> toss_vy, const ObjectId mob_id) {
  std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
  const size_t living = context.FindLivingUsers(field_id, users);
  for (const EncounterUserView& view : std::span(users).first(living)) {
    if (std::ranges::none_of(rects, [&view](const MobSkillDelayRect& rect) {
          return LotusRectHolds(rect, view.x, view.y);
        })) {
      continue;
    }
    user::User* user = context.instance().FindUser(view.character_id);
    if (user == nullptr || user->dead() || user->field() == nullptr ||
        user->field()->field_id() != field_id) {
      continue;
    }
    if (toss_vy) {
      context.Broadcast(field_id, net::packets::user_pool::UserTossedByMobSkill(
                                      view.character_id, mob_id,
                                      kLotusUnreadTossParam, *toss_vy));
    }
    const int32_t damage = BossPercentDamage(*user, percent);
    if (damage <= 0) {
      continue;
    }
    user->socket().SendPacket(
        net::packets::user::UserEffectLocalIncDecHpEx(-damage));
    user->field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteIncDecHpEx(view.character_id,
                                                       -damage),
        user);
    user->combat().OnHit(damage);
    util::LogDebug("[Instance {}] lotus: a strike of mob {} takes {} from {}",
                   context.instance_id(), mob_id, damage, view.character_id);
  }
}

uint32_t LotusEncounter::NextBallId() {
  const uint32_t id = next_ball_id_;
  next_ball_id_ = next_ball_id_ == std::numeric_limits<uint32_t>::max()
                      ? 1
                      : next_ball_id_ + 1;
  return id;
}

LotusBall* LotusEncounter::AddBall(const FieldClock::time_point now) {
  for (LotusBall& ball : balls_) {
    if (ball.id == 0 || (now > ball.hittable_until && now > ball.expires)) {
      ball = LotusBall{};
      return &ball;
    }
  }
  return nullptr;
}

EncounterSkillObjectHitResult LotusEncounter::HitBySkillObject(
    EncounterContext& context, const EncounterSkillObjectHit& hit) {
  const std::optional<size_t> room = RoomIndexOf(hit.field_id);
  if (hit.skill != kLotusBounceSkill || !room || *room != room_index_ ||
      step_ != LotusStep::kFighting) {
    return {};
  }
  const FieldClock::time_point now = context.now();
  LotusBall* ball = nullptr;
  for (LotusBall& live : balls_) {
    if (live.id != 0 && live.id == hit.param &&
        live.field_id == hit.field_id && live.level == hit.level) {
      ball = &live;
      break;
    }
  }
  const wz::MobSkillLevelData* data = LotusLevel(hit.skill, hit.level);
  if (ball == nullptr || data == nullptr || now > ball->hittable_until) {
    util::LogDebug("[Instance {}] lotus: {} reports {}/{} ball {}, which is "
                   "not live",
                   context.instance_id(), hit.character_id, hit.skill,
                   hit.level, hit.param);
    return {};
  }
  if (ball->kind == LotusBallKind::kSphere) {
    if (!TakeSphereHit(ball->id, hit.character_id, now)) {
      return {};
    }
    return {.accepted = true, .damage_percent = data->fix_dam_r};
  }
  const int32_t centre = ball->left + ((ball->right - ball->left) / 2);
  const int32_t reach =
      ((ball->right - ball->left) / 2) + constants::kLotusSlabColumnSlack;
  if (ball->spent || std::abs(hit.x - centre) > reach) {
    util::LogDebug("[Instance {}] lotus: {} reports slab {} at x {}, spent "
                   "or off its column {} to {}",
                   context.instance_id(), hit.character_id, ball->id, hit.x,
                   ball->left, ball->right);
    return {};
  }
  ball->spent = true;
  if (const std::optional<LotusSkillRef> disease = LotusLinkedSkill(
          data->property[kLotusAffectedSkillKey], kLotusAffectedSkillIdKey,
          kLotusAffectedSkillLevelKey)) {
    const bool ignore_resist =
        LotusLevel(disease->skill, disease->level)->ignore_resist != 0;
    if (!context.ApplyUserDisease(hit.field_id, hit.character_id,
                                  disease->skill, disease->level,
                                  ignore_resist, false)) {
      util::LogWarn("[Instance {}] lotus: slab disease {}/{} on {} not queued",
                    context.instance_id(), disease->skill, disease->level,
                    hit.character_id);
    }
  }
  return {.accepted = true, .damage_percent = data->fix_dam_r};
}

bool LotusEncounter::TakeSphereHit(const uint32_t ball_id,
                                   const uint32_t character_id,
                                   const FieldClock::time_point now) {
  LotusSphereHit* oldest = &sphere_hits_.front();
  for (LotusSphereHit& hit : sphere_hits_) {
    if (hit.ball_id == ball_id && hit.character_id == character_id) {
      if (now - hit.at < pacing_.sphere_rehit) {
        return false;
      }
      hit.at = now;
      return true;
    }
    if (hit.ball_id == 0 || hit.at < oldest->at) {
      oldest = &hit;
    }
  }
  *oldest = LotusSphereHit{
      .ball_id = ball_id, .character_id = character_id, .at = now};
  return true;
}

void LotusEncounter::SendLiveSpheres(EncounterContext& context,
                                     const uint32_t character_id,
                                     const int32_t field_id,
                                     const FieldClock::time_point now) const {
  for (const LotusBall& ball : balls_) {
    if (ball.id == 0 || ball.kind != LotusBallKind::kSphere ||
        ball.field_id != field_id || now >= ball.expires) {
      continue;
    }
    const wz::MobSkillLevelData* data =
        LotusLevel(kLotusBounceSkill, ball.level);
    if (data == nullptr) {
      continue;
    }
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
        ball.expires - now);
    context.SendTo(field_id, character_id,
                   LotusSpherePacket(ball.mob_id, ball.level, *data, ball,
                                     static_cast<int32_t>(left.count())));
  }
}

void LotusEncounter::UpdateBodyFsm(EncounterContext& context,
                                   const FieldClock::time_point now) {
  LotusRoom& room = current_room();
  const std::optional<mob::MobView> body =
      context.GetMob(room.field_id, room.body_id);
  if (!body || !body->alive || body->skill_pending) {
    return;
  }
  for (const FsmSkillSlot& slot : room.driver.slots()) {
    const std::optional<FsmSkillSlot> due =
        room.driver.Due(FsmSkillGate{.skill = slot.skill,
                                     .level = slot.level,
                                     .interval = std::nullopt},
                        *body, now);
    if (!due) {
      continue;
    }
    if (!context.RunMobAction(
            room.field_id, room.body_id,
            mob::CommandSkillAction{.slot = due->slot, .scripted = true})) {
      util::LogWarn("[Instance {}] lotus: FSM cast {}/{} not queued",
                    context.instance_id(), due->skill, due->level);
      return;
    }
    room.driver.MarkCast(due->slot, now);
    util::LogInfo("[Instance {}] lotus: FSM cast {}/{} at {} % HP",
                  context.instance_id(), due->skill, due->level,
                  body->hp_percent);
    return;
  }
}

void LotusEncounter::CastBodySkill(EncounterContext& context,
                                   const uint32_t character_id,
                                   const int32_t skill, const int32_t level) {
  const LotusRoom& room = current_room();
  const Field* field = context.instance().FindField(room.field_id);
  const mob::Mob* body = field != nullptr && room.body_id != 0
                              ? field->mob_pool().Find(room.body_id)
                              : nullptr;
  if (body == nullptr || body->dead() || step_ != LotusStep::kFighting) {
    return;
  }
  const std::span<const wz::MobSkillInfo> skills =
      body->mob_template().skills();
  for (size_t index = 0; index < skills.size(); ++index) {
    if (skills[index].skill != skill || skills[index].level != level) {
      continue;
    }
    const std::optional<mob::MobSkillSlot> slot =
        mob::MakeMobSkillSlot(body->mob_template(), index, true);
    if (!slot || !context.RunMobAction(room.field_id, room.body_id,
                                       mob::CommandSkillAction{
                                           .slot = slot->index,
                                           .scripted = true})) {
      break;
    }
    util::LogInfo("[Instance {}] lotus: {} commands {}/{} of body {}",
                  context.instance_id(), character_id, skill, level,
                  room.body_template);
    return;
  }
  util::LogInfo("[Instance {}] lotus: body {} has no castable {}/{} for {}",
                context.instance_id(), room.body_template, skill, level,
                character_id);
}

}
