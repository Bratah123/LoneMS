#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/constants/summoned_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/wizard_fire_poison.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/client_socket.h"
#include "net/packets/summoned/summoned_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kPercent = 100;
constexpr int32_t kFlameHazeSkill =
    SkillIdValue(SkillId::kArchmageFirePoisonFlameHaze);
constexpr int32_t kViralSlimeSkill =
    SkillIdValue(SkillId::kMageFirePoisonViralSlime);
// CSummoned::OnAttackDone 0xD47380 switches a stuck slime to these
constexpr summoned::SummonedType kViralSlimeStuckType{
    .move_ability = summoned::MoveAbility::kSmart,
    .assist_type = summoned::AssistType::kAttackEx2};
// A split slime wanders around the dead mob instead of following its owner
constexpr summoned::SummonedType kViralSlimeSplitType{
    .move_ability = summoned::MoveAbility::kWalkRandom,
    .assist_type = summoned::AssistType::kAttack};
// CSummoned::OnAttackDone 0xD474BD finds no mob 0, so it draws no Miss
constexpr uint32_t kNoMissMob = 0;
// The slimes one dead mob's slime splits into
constexpr int32_t kViralSlimeSplitCount = 2;
// Each split slime starts this far to its side, facing away from the other
constexpr int16_t kViralSlimeSplitSpreadX = 30;

[[nodiscard]] int64_t ToMillis(const std::chrono::steady_clock::time_point at) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             at.time_since_epoch())
      .count();
}

[[nodiscard]] bool IsNear(const field::FieldPoint a, const field::FieldPoint b,
                          const int32_t slack) {
  return std::abs(int64_t{a.x} - b.x) <= slack &&
         std::abs(int64_t{a.y} - b.y) <= slack;
}

// The forced point is the Flame Haze target's, or the user's when it missed
[[nodiscard]] bool IsForcedMistPointValid(
    const user::User& user, const combat::AttackRequest& request) {
  const field::FieldPoint point{.x = request.mist_x, .y = request.mist_y};
  if (IsNear(point, {.x = user.position().x, .y = user.position().y},
             constants::kForcedMistSlack)) {
    return true;
  }
  const SkillValues& values = user.skill_values();
  return values.Get(kFlameHazeSkill, kFlameHazeHasPointValue) != 0 &&
         IsNear(point,
                UnpackSkillValuePoint(
                    values.Get(kFlameHazeSkill, kFlameHazePointValue)),
                constants::kForcedMistSlack);
}

[[nodiscard]] int64_t EstimateMeanLineDamage(const user::User& user) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return 0;
  }
  const wz::FieldTemplate& map = field->field_template();
  const combat::MaxDamageArgs args = combat::MakeMaxDamageArgs(
      user.character_data(), user.passive_skill_data(), user.secondary_stat(),
      map.field_id(), map.field_type(),
      GetDragonFury(user.client_calc_damage_values().applied()));
  const combat::DamageRange range = combat::GetMaxDamage(
      user.character_data(), user.basic_stat(), user.secondary_stat(),
      user.passive_skill_data(), user.temporary_stats(), args);
  return (int64_t{range.min} + range.max) / 2;
}

// A mist cast that hit nothing: the stat window's mean line times its damage
[[nodiscard]] int64_t EstimateMistLineDamage(const user::User& user,
                                             const int32_t level) {
  const wz::SkillEntry* mist = wz::SkillInfo::Get().GetSkill(
      SkillIdValue(SkillId::kMageFirePoisonPoisonMist));
  if (mist == nullptr) {
    return 0;
  }
  return EstimateMeanLineDamage(user) *
         std::max(mist->GetLevelData(level).damage(), 1) / kPercent;
}

[[nodiscard]] bool HasOwnBurn(const mob::Mob& mob, const uint32_t owner_id,
                              const int32_t skill_id,
                              const std::chrono::steady_clock::time_point now) {
  return std::ranges::any_of(
      mob.burned_infos(), [&](const mob::BurnedInfo& burn) {
        return burn.character_id == owner_id && burn.skill_id == skill_id &&
               burn.end > now;
      });
}

}  // namespace

// DoActiveSkill sends the forced mist after a Flame Haze with no MP check
LONEMS_ATTACK_GATE(SkillId::kMageFirePoisonPoisonMist) {
  using combat::AttackGate;
  using combat::AttackGateResult;
  if (!request.has_mist_point || !request.mist_forced) {
    return {};
  }
  const int64_t haze_at =
      user.skill_values().Get(kFlameHazeSkill, kFlameHazeTimeValue);
  if (haze_at == 0 ||
      ToMillis(now) - haze_at > constants::kFlameHazeMistWindow.count()) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason =
                          "a forced Poison Mist with no Flame Haze "
                          "just before"};
  }
  if (!IsForcedMistPointValid(user, request)) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason =
                          "a forced Poison Mist point away from the "
                          "user and the Flame Haze target"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_ATTACK_HANDLER(SkillId::kMageFirePoisonPoisonMist) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const bool forced = request.has_mist_point && request.mist_forced;
  const field::FieldPoint point =
      forced
          ? field::FieldPoint{.x = request.mist_x, .y = request.mist_y}
          : field::FieldPoint{.x = user.position().x, .y = user.position().y};
  if (forced) {
    user.ClearSkillValues(kFlameHazeSkill);
  }
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(skill, point, request.left);
  const int32_t level = user.GetLearnedSkill(request.skill_id).level;
  if (!rect || level <= 0) {
    util::LogWarn("[Skill] {} Poison Mist level {} made no mist",
                  user.character_id(), level);
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  const auto cap = static_cast<size_t>(GetMaxOwnPoisonMists(user));
  while (pool.CountOwned(user.character_id(), request.skill_id) >= cap) {
    const std::optional<field::ObjectId> oldest =
        pool.FindOldestOwned(user.character_id(), request.skill_id);
    if (!oldest) {
      break;
    }
    pool.Remove(*oldest, false, field->user_pool());
  }
  field::AffectedArea area;
  area.owner_id = user.character_id();
  area.skill_id = request.skill_id;
  area.level = static_cast<uint8_t>(std::min(
      level, static_cast<int32_t>(std::numeric_limits<uint8_t>::max())));
  area.rect = *rect;
  area.x = static_cast<int16_t>(point.x);
  area.y = static_cast<int16_t>(point.y);
  area.created = now;
  area.expires = now + std::chrono::seconds(skill.time());
  std::ignore = pool.Create(area, field->user_pool());

  SkillBurn burn = MakePoisonMistBurn(user, level);
  burn.lines = std::max<int32_t>(request.hit_count, 1);
  BurnHitMobs(user, result, burn);
  int64_t line_sum = 0;
  int64_t damaged = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    if (target.damage > 0) {
      line_sum += target.damage / burn.lines;
      ++damaged;
    }
  }
  std::ignore = user.SetSkillValue(
      request.skill_id, kPoisonMistLineDamageValue,
      damaged > 0 ? line_sum / damaged : EstimateMistLineDamage(user, level));
}

// The owner's mist burn lands on each mob inside without one of it running
LONEMS_AFFECTED_AREA_TICK(SkillId::kMageFirePoisonPoisonMist) {
  const user::User* owner = field.user_pool().Find(area.owner_id);
  if (owner == nullptr || owner->dead()) {
    return;
  }
  const int64_t stored =
      owner->skill_values().Get(area.skill_id, kPoisonMistLineDamageValue);
  const int64_t line =
      stored > 0 ? stored : EstimateMistLineDamage(*owner, area.level);
  const SkillBurn burn = MakePoisonMistBurn(*owner, area.level);
  if (line <= 0 || burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const mob::BurnedInfo info = MakeLineBurn(area.owner_id, burn, line, now);
  for (size_t index = 0; index < field.mob_pool().size(); ++index) {
    const mob::Mob& mob = field.mob_pool().mobs()[index];
    if (mob.dead() ||
        !area.rect.Contains(field::FieldPoint{.x = mob.x(), .y = mob.y()}) ||
        HasOwnBurn(mob, area.owner_id, area.skill_id, now)) {
      continue;
    }
    std::ignore = field.SetMobBurned(mob.object_id(), info, now);
  }
}

namespace {

// Its Skill.wz has no damage, so the dot runs over the stat window's mean line
void InfectMob(user::User& user, field::Field& field,
               const wz::SkillLevelData& skill, const uint32_t mob_id) {
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const mob::Mob* mob = field.mob_pool().Find(mob_id);
  if (mob == nullptr || mob->dead() ||
      HasOwnBurn(*mob, user.character_id(), kViralSlimeSkill, now)) {
    return;
  }
  const mob::BurnedInfo info =
      MakeLineBurn(user.character_id(),
                   MakeFirePoisonBurn(user, kViralSlimeSkill, skill, 1, 0, 0),
                   EstimateMeanLineDamage(user), now);
  std::ignore = field.SetMobBurned(mob_id, info, now);
}

[[nodiscard]] bool IsHeldByOwnSlime(const field::Field& field,
                                    const uint32_t owner_id,
                                    const uint32_t mob_id) {
  return std::ranges::any_of(field.summoned_pool().summoned(),
                             [&](const summoned::Summoned& slime) {
                               return slime.owner_id() == owner_id &&
                                      slime.skill_id() == kViralSlimeSkill &&
                                      slime.type() == kViralSlimeStuckType &&
                                      slime.target_mob_id() == mob_id;
                             });
}

}  // namespace

// Every slime attack waits for LP 756. The first hit sticks it to that mob
LONEMS_SUMMONED_ATTACK_HANDLER(SkillId::kMageFirePoisonViralSlime,
                               SkillId::kMageFirePoisonViralSlime) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  if (summoned.type() == kViralSlimeStuckType) {
    user.socket().SendPacket(net::packets::summoned::SummonedAttackDone(
        summoned, true, summoned.target_mob_id()));
    InfectMob(user, *field, skill, summoned.target_mob_id());
    return;
  }
  uint32_t stuck_mob = 0;
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (!target.killed && mob != nullptr && !mob->dead() &&
        !IsHeldByOwnSlime(*field, user.character_id(), target.mob_id)) {
      stuck_mob = target.mob_id;
      break;
    }
  }
  if (stuck_mob == 0) {
    field->user_pool().Broadcast(
        net::packets::summoned::SummonedAttackDone(summoned, false, kNoMissMob),
        nullptr);
    return;
  }
  field->user_pool().Broadcast(
      net::packets::summoned::SummonedAttackDone(summoned, true, stuck_mob),
      nullptr);
  std::ignore =
      user.StickSummoned(summoned.id(), kViralSlimeStuckType, stuck_mob);
  InfectMob(user, *field, skill, stuck_mob);
}

// Its text: when the stuck mob dies the slime splits in two, up to x slimes
LONEMS_SKILL_EVENT(SkillId::kMageFirePoisonViralSlime, SkillEvent::kFieldTick) {
  const field::Field* field = user.field();
  if (field == nullptr || user.dead()) {
    return;
  }
  std::array<summoned::Summoned, constants::kMaxSummonedPerUser> orphans{};
  size_t orphan_count = 0;
  for (const summoned::Summoned& slime : field->summoned_pool().summoned()) {
    if (orphan_count == orphans.size()) {
      break;
    }
    if (slime.owner_id() != user.character_id() ||
        slime.skill_id() != skill.skill_id() ||
        slime.type() != kViralSlimeStuckType) {
      continue;
    }
    const mob::Mob* mob = field->mob_pool().Find(slime.target_mob_id());
    if (mob == nullptr || mob->dead()) {
      orphans[orphan_count++] = slime;
    }
  }
  for (const summoned::Summoned& slime :
       std::span(orphans).first(orphan_count)) {
    if (!user.RemoveSummonedById(slime.id(),
                                 summoned::SummonedLeaveType::kDefault)) {
      continue;
    }
    const int32_t cap =
        std::max(skill.GetLevelData(slime.skill_level()).x(), 1);
    for (int32_t split = 0; split < kViralSlimeSplitCount; ++split) {
      const field::Field* now_in = user.field();
      if (now_in == nullptr ||
          std::cmp_greater_equal(now_in->summoned_pool().CountOwned(
                                     user.character_id(), skill.skill_id()),
                                 cap)) {
        break;
      }
      const bool left = split % 2 == 0;
      const int32_t x = slime.x() + (left ? -kViralSlimeSplitSpreadX
                                          : kViralSlimeSplitSpreadX);
      std::ignore = user.AddSummoned(
          skill, slime.skill_level(),
          summoned::SummonedPosition{.x = util::ClampToInt16(x),
                                     .y = slime.y(),
                                     .foothold = slime.foothold(),
                                     .left = left},
          kViralSlimeSplitType);
    }
  }
}

}  // namespace lonems::game::skill
