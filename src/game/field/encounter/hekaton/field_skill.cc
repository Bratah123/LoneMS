#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <variant>

#include "game/constants/boss/hekaton_constants.h"
#include "game/field/encounter/hekaton/hekaton.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill_id.h"
#include "net/packets/field/hekaton_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/field_skill_info.h"

namespace lonems::game::field {

namespace {

namespace hekaton_packet = net::packets::hekaton;
using constants::kHekatonField;

constexpr double kDegreesPerHalfTurn = 180.0;
constexpr double kDegreesPerTurn = 360.0;

[[nodiscard]] bool NeedsTargets(const int32_t skill) {
  return skill == constants::kFieldSkillLockOn ||
         skill == constants::kFieldSkillPillars ||
         skill == constants::kFieldSkillSweep ||
         skill == constants::kFieldSkillLift ||
         skill == constants::kFieldSkillThrowOut;
}

// OnDoHekatonSkill 0x7FDEE0 and LP 408 mode 2 call CMob::DoForcedSkill
[[nodiscard]] bool OrdersHekatonForcedSkill(const int32_t skill) {
  return skill == constants::kFieldSkillLockOn ||
         skill == constants::kFieldSkillPillars ||
         skill == constants::kFieldSkillReverse ||
         skill == constants::kFieldSkillLift ||
         skill == constants::kFieldSkillThrowOut;
}

// UpdateHekatonSkill 0x7FF2F0 turns the box by -angle * pi / 180: y points up
[[nodiscard]] uint16_t SweepAngle(const int32_t from_x, const int32_t from_y,
                                  const int32_t to_x, const int32_t to_y) {
  const double radians = std::atan2(static_cast<double>(from_y - to_y),
                                    static_cast<double>(to_x - from_x));
  double degrees = radians * kDegreesPerHalfTurn / std::numbers::pi;
  if (degrees < 0) {
    degrees += kDegreesPerTurn;
  }
  const auto rounded = static_cast<int32_t>(std::lround(degrees));
  return static_cast<uint16_t>(rounded % static_cast<int32_t>(kDegreesPerTurn));
}

}  // namespace

bool HekatonEncounter::IsHarpooned(const Field& field,
                                   const HekatonPartState& part) {
  const mob::Mob* mob = field.mob_pool().Find(part.mob_id);
  const mob::MobTemporaryStatEntry* freeze =
      mob != nullptr ? mob->GetTemporaryStat(mob::MobStatFlag::kFreeze)
                     : nullptr;
  return freeze != nullptr &&
         freeze->reason ==
             skill::SkillIdValue(skill::SkillId::kEventSealHarpoon);
}

size_t HekatonEncounter::PickTargets(EncounterContext& context,
                                     const std::span<uint32_t> out) {
  const Field* field = ArenaField(context);
  if (field == nullptr || out.empty()) {
    return 0;
  }
  std::array<EncounterUserView, constants::kMaxHekatonRoster> living{};
  size_t count = context.FindLivingUsers(kHekatonField, living);
  const FieldAttackObjPool& objects = field->field_attack_obj_pool();
  const auto boarded = std::ranges::remove_if(
      std::span(living).first(count),
      [&objects](const EncounterUserView& view) {
        return objects.FindBoarded(view.character_id) != nullptr;
      });
  count -= boarded.size();
  const size_t picked = std::min(count, out.size());
  for (size_t i = 0; i < picked; ++i) {
    if (context.rng() != nullptr) {
      const auto swap_with = static_cast<size_t>(context.rng()->NextInt(
          static_cast<int32_t>(i), static_cast<int32_t>(count) - 1));
      std::swap(living[i], living[swap_with]);
    }
    out[i] = living[i].character_id;
  }
  return picked;
}

void HekatonEncounter::NoteSkillCast(const int32_t skill,
                                     const FieldClock::time_point now) {
  const wz::HekatonFieldSkillEntry* entry =
      wz::FieldSkillInfo::Get().Find(skill);
  if (entry == nullptr) {
    return;
  }
  const auto index = static_cast<size_t>(skill - wz::kFirstFieldSkillId);
  hit_until_[index] = std::max(
      hit_until_[index], now + std::chrono::milliseconds(entry->attack_end) +
                             constants::kFieldSkillHitSlack);
}

FieldClock::time_point HekatonEncounter::NextSkillWake() const {
  FieldClock::time_point wake = FieldClock::time_point::max();
  for (const HekatonPartState& part : parts_) {
    if (part.cast) {
      wake = std::min(wake, part.cast->at);
    }
  }
  return wake;
}

void HekatonEncounter::UpdateSkills(EncounterContext& context) {
  if (stage_ != HekatonStage::kFighting) {
    return;
  }
  for (HekatonPartState& part : parts_) {
    if (part.cast && context.now() >= part.cast->at) {
      FireCast(context, part);
    }
  }
  for (size_t row = 0; row < next_cast_.size(); ++row) {
    if (context.now() >= next_cast_[row]) {
      StartCast(context, row);
    }
  }
}

void HekatonEncounter::StartCast(EncounterContext& context, const size_t row) {
  const constants::HekatonSkillRow& schedule =
      constants::kHekatonSkillRows[row];
  HekatonPartState* part = FindPartByTemplate(schedule.caster);
  const Field* field = ArenaField(context);
  const wz::HekatonFieldSkillEntry* entry =
      wz::FieldSkillInfo::Get().Find(schedule.skill);
  if (part == nullptr || field == nullptr || entry == nullptr ||
      part->mob_id == 0 || part->cast ||
      !std::holds_alternative<HekatonPartAlive>(part->phase) ||
      IsHarpooned(*field, *part)) {
    return;
  }
  HekatonCast cast{.row = row,
                   .step = HekatonCastStep::kReady,
                   .at = context.now() + constants::kFieldSkillReadyLead};
  next_cast_[row] = context.now() + schedule.cooldown;
  if (NeedsTargets(schedule.skill)) {
    const auto limit = std::min<size_t>(
        static_cast<size_t>(std::max(entry->target_user_count, 1)),
        cast.targets.size());
    cast.target_count =
        PickTargets(context, std::span(cast.targets).first(limit));
    if (cast.target_count == 0) {
      return;
    }
  }
  part->cast = cast;
  field->user_pool().Broadcast(
      hekaton_packet::HekatonReadySkill(schedule.caster, schedule.skill));
}

void HekatonEncounter::FireCast(EncounterContext& context,
                                HekatonPartState& part) {
  if (!part.cast) {
    return;
  }
  const HekatonCast cast = *part.cast;
  part.cast.reset();
  if (cast.step == HekatonCastStep::kLift) {
    LandLift(context, cast);
    return;
  }
  Field* field = ArenaField(context);
  const constants::HekatonSkillRow& schedule =
      constants::kHekatonSkillRows[cast.row];
  const wz::HekatonFieldSkillEntry* entry =
      wz::FieldSkillInfo::Get().Find(schedule.skill);
  const mob::Mob* caster =
      field != nullptr ? field->mob_pool().Find(part.mob_id) : nullptr;
  if (entry == nullptr || caster == nullptr || caster->dead() ||
      (caster->sealed() && part.template_id != constants::kHekatonCore)) {
    return;
  }
  std::array<hekaton_packet::HekatonSkillPoint, constants::kMaxFieldSkillPoints>
      points{};
  size_t point_count = 0;
  for (const uint32_t target :
       std::span(cast.targets).first(cast.target_count)) {
    const std::optional<UserPosition> at =
        context.GetUserPosition(kHekatonField, target);
    if (at) {
      points[point_count++] = {.x = at->x, .y = at->y, .target_id = target};
    }
  }
  const auto shown = std::span(points).first(point_count);
  const int32_t template_id = part.template_id;
  switch (schedule.skill) {
    case constants::kFieldSkillLockOn:
      field->user_pool().Broadcast(hekaton_packet::HekatonDoSkill(
          template_id, schedule.skill, shown, false));
      break;
    case constants::kFieldSkillPillars:
      for (hekaton_packet::HekatonSkillPoint& point : shown) {
        point.y = caster->y();
      }
      field->user_pool().Broadcast(hekaton_packet::HekatonDoSkill(
          template_id, schedule.skill, shown, false));
      break;
    case constants::kFieldSkillSlam:
      field->user_pool().Broadcast(hekaton_packet::MobOrderAttack(
          template_id, schedule.skill, constants::kFistSlamAttack));
      break;
    case constants::kFieldSkillDoubleSlam:
      field->user_pool().Broadcast(hekaton_packet::MobOrderAttack(
          template_id, schedule.skill, constants::kFistDoubleSlamAttack));
      break;
    case constants::kFieldSkillSweep: {
      if (shown.empty()) {
        return;
      }
      const hekaton_packet::HekatonSkillPoint& aim = shown.front();
      field->user_pool().Broadcast(hekaton_packet::MobOrderSweep(
          template_id, schedule.skill, constants::kFistSweepAttack,
          static_cast<int16_t>(aim.x), static_cast<int16_t>(aim.y),
          SweepAngle(caster->x(), caster->y(), aim.x, aim.y)));
      break;
    }
    case constants::kFieldSkillPull:
      static_cast<void>(context.ForceMobAttack(kHekatonField, part.mob_id,
                                               constants::kHeadPullAttack));
      field->user_pool().Broadcast(hekaton_packet::MobOrderAttack(
          template_id, schedule.skill, constants::kHeadPullAttack));
      break;
    case constants::kFieldSkillReverse:
      field->user_pool().Broadcast(hekaton_packet::MobOrderSkill(
          template_id, schedule.skill, constants::kReverseMobSkill,
          constants::kReverseMobSkillLevel));
      break;
    case constants::kFieldSkillLift:
      field->user_pool().Broadcast(hekaton_packet::HekatonDoSkill(
          template_id, schedule.skill, shown, true));
      part.cast = HekatonCast{
          .row = cast.row,
          .step = HekatonCastStep::kLift,
          .at = context.now() + std::chrono::milliseconds(entry->interval),
          .targets = cast.targets,
          .target_count = cast.target_count};
      break;
    case constants::kFieldSkillThrowOut:
      field->user_pool().Broadcast(hekaton_packet::MobOrderSkill(
          template_id, schedule.skill, constants::kThrowOutMobSkill,
          constants::kThrowOutMobSkillLevel));
      field->user_pool().Broadcast(hekaton_packet::HekatonDoSkill(
          template_id, schedule.skill, shown, true));
      for (const hekaton_packet::HekatonSkillPoint& point : shown) {
        if (HekatonRosterRow* row = FindRoster(point.target_id)) {
          row->thrown_until = context.now() +
                              std::chrono::milliseconds(entry->interval) +
                              constants::kThrowOutSlack;
        }
      }
      break;
    default:
      return;
  }
  if (OrdersHekatonForcedSkill(schedule.skill)) {
    field->ExpectMobForcedSkill(part.mob_id, context.now());
  }
  NoteSkillCast(schedule.skill, context.now());
}

void HekatonEncounter::LandLift(EncounterContext& context,
                                const HekatonCast& cast) {
  Field* field = ArenaField(context);
  if (field == nullptr) {
    return;
  }
  for (const uint32_t target :
       std::span(cast.targets).first(cast.target_count)) {
    user::User* user = field->user_pool().Find(target);
    const wz::Portal* landing = RandomStartPortal(context);
    if (user == nullptr || user->dead() || landing == nullptr ||
        field->field_attack_obj_pool().FindBoarded(target) != nullptr) {
      continue;
    }
    field->TeleportUserInField(*user, static_cast<int16_t>(landing->x),
                               static_cast<int16_t>(landing->y), false);
  }
}

void HekatonEncounter::OnUserFieldSkillHit(EncounterContext& context,
                                           const uint32_t character_id,
                                           const int32_t field_id,
                                           const int32_t skill) {
  const bool debris =
      skill == constants::kFieldSkillDebris && context.now() <= debris_until_;
  const bool known =
      skill >= wz::kFirstFieldSkillId &&
      skill < wz::kFirstFieldSkillId + static_cast<int32_t>(hit_until_.size());
  const bool live =
      debris ||
      (known &&
       context.now() <=
           hit_until_[static_cast<size_t>(skill - wz::kFirstFieldSkillId)]);
  if (!live) {
    util::LogWarn(
        "[Hekaton] unexpected field skill hit: instance {} field {} user {} "
        "skill {}",
        context.instance_id(), field_id, character_id, skill);
  }
}

}  // namespace lonems::game::field
