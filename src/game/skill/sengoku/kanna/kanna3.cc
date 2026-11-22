#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/sengoku/kanna/kanna_combat.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;

// 42111002's Skill.wz info/dropItemID, the soul fragment
constexpr int32_t kSoulFragmentItemId = 4033270;
// How long a fragment waits on the floor for a Soul Shear
constexpr std::chrono::milliseconds kSoulFragmentLifetime{20'000};
// The most fragments one user keeps, 42111002's top attackCount
constexpr size_t kMaxSoulFragmentsPerUser = 15;
// OnDropLeaveField 0x6F1B60 kExplode u16: the fragments burst at once
constexpr std::chrono::milliseconds kSoulShearExplodeDelay{0};
// A Soul Shear reaches this far past its rect, for moves not yet relayed
constexpr int32_t kSoulShearRectSlack = 100;
// Kishin stands at most this far to each side, along the caster's floor
constexpr int32_t kKishinPlacementRange = 350;
// The rect reaches this far above the left Kishin, as the ref server sends
constexpr int32_t kKishinBoundsTop = 120;
// A floor walk stops after this many footholds
constexpr int32_t kMaxKishinFootholdWalk = 64;
// Demon's Fury's SkillValues: the CP 474 state the repeat expects next
constexpr size_t kDemonFuryStateValue = 0;

struct FootholdEnd {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t foothold = 0;
};

[[nodiscard]] int16_t GetFootholdY(const wz::StaticFoothold& foothold,
                                   const int32_t x) {
  if (foothold.x1 == foothold.x2) {
    return foothold.y1;
  }
  return static_cast<int16_t>(foothold.y1 +
                              ((foothold.y2 - foothold.y1) * (x - foothold.x1) /
                               (foothold.x2 - foothold.x1)));
}

// Walks prev (or next) links until the floor passes the range or ends
[[nodiscard]] FootholdEnd FindFloorEnd(const wz::FieldTemplate& field,
                                       const wz::StaticFoothold& start,
                                       const int32_t origin_x,
                                       const bool left) {
  const wz::StaticFoothold* at = &start;
  const int32_t limit = left ? origin_x - kKishinPlacementRange
                             : origin_x + kKishinPlacementRange;
  for (int32_t step = 0; step < kMaxKishinFootholdWalk; ++step) {
    const int32_t edge =
        left ? std::min(at->x1, at->x2) : std::max(at->x1, at->x2);
    const int16_t link = left ? at->prev : at->next;
    const wz::StaticFoothold* following =
        link != 0 ? field.GetFoothold(link) : nullptr;
    if ((left ? edge <= limit : edge >= limit) || following == nullptr ||
        following->x1 == following->x2) {
      break;
    }
    at = following;
  }
  const int32_t lo = std::min(at->x1, at->x2);
  const int32_t hi = std::max(at->x1, at->x2);
  const int32_t x = std::clamp(limit, lo, hi);
  return {.x = static_cast<int16_t>(x),
          .y = GetFootholdY(*at, x),
          .foothold = static_cast<uint16_t>(at->sn)};
}

struct SoulFragments {
  std::array<field::ObjectId, kMaxSoulFragmentsPerUser> ids{};
  size_t count = 0;

  [[nodiscard]] std::span<const field::ObjectId> list() const {
    return std::span(ids).first(count);
  }
};

// CDropPool::FindDropInRect 0x6F10C0: the user's fragments in the skill rect
[[nodiscard]] SoulFragments FindSoulFragmentsInReach(
    const user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData& data) {
  SoulFragments found;
  const field::Field* field = user.field();
  if (field == nullptr) {
    return found;
  }
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, field::FieldPoint{.x = user.position().x, .y = user.position().y},
      request.left);
  if (!rect) {
    return found;
  }
  const auto source = static_cast<uint32_t>(request.skill_id);
  std::array<const field::Drop*, kMaxSoulFragmentsPerUser> drops{};
  for (const field::Drop& drop : field->drop_pool().drops()) {
    if (found.count < drops.size() &&
        (!request.has_soul_shear_drops ||
         std::ranges::contains(request.soul_shear_drop_list(), drop.id)) &&
        drop.IsSkillOwnedBy(user.character_id(), kSoulFragmentItemId, source) &&
        rect->Contains(field::FieldPoint{.x = drop.x, .y = drop.y},
                       kSoulShearRectSlack)) {
      drops[found.count++] = &drop;
    }
  }
  const std::span<const field::Drop*> in_reach =
      std::span(drops).first(found.count);
  std::ranges::sort(in_reach, {}, &field::Drop::created);
  for (size_t i = 0; i < in_reach.size(); ++i) {
    found.ids[i] = in_reach[i]->id;
  }
  return found;
}

// The foothold the user stands on, or the floor under a jump cast
[[nodiscard]] const wz::StaticFoothold* GetStandingFoothold(
    const user::User& user) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return nullptr;
  }
  const wz::FieldTemplate& data = field->field_template();
  if (const wz::StaticFoothold* standing =
          data.GetFoothold(user.position().foothold)) {
    return standing;
  }
  const std::optional<field::FootholdPoint> below =
      field::GetFootholdUnderneath(data, user.position().x, user.position().y);
  return below ? data.GetFoothold(below->foothold) : nullptr;
}

}  // namespace

// The client rolls nothing for the fragments, so the server drops them
LONEMS_SKILL_EVENT(SkillId::kKanna3SoulShear, SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  field::Field* field = user.field();
  if (level <= 0 || result == nullptr || field == nullptr || user.dead() ||
      combat::IsSoulShearSkill(event.attack_resolved.skill_id)) {
    return;
  }
  const int32_t prop = skill.GetLevelData(level).prop();
  const auto now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result->target_list()) {
    if (target.damage <= 0 || !RollSkillProp(*field, prop)) {
      continue;
    }
    const auto owner = static_cast<uint32_t>(skill.skill_id());
    while (field->drop_pool().CountSkillOwned(user.character_id(),
                                              kSoulFragmentItemId, owner) >=
           kMaxSoulFragmentsPerUser) {
      const std::optional<field::ObjectId> oldest =
          field->drop_pool().FindOldestSkillOwned(user.character_id(),
                                                  kSoulFragmentItemId, owner);
      if (!oldest) {
        break;
      }
      field->RemoveSkillDrop(*oldest);
    }
    std::ignore =
        field->SpawnSkillDrop(user, kSoulFragmentItemId, skill.skill_id(),
                              target.x, target.y, kSoulFragmentLifetime, now);
  }
}

// TryDoingDropTargetAttack sends the cast even with no fragment found
LONEMS_ATTACK_GATE(SkillId::kKanna3SoulShear) {
  if (request.target_count > 0 &&
      FindSoulFragmentsInReach(user, request, skill).count == 0) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "a Soul Shear hit with no soul fragment"};
  }
  return AttackGate{.result = AttackGateResult::kAllow, .reason = {}};
}

// The oldest fragments in reach burst first, at most attackCount of them
LONEMS_ATTACK_HANDLER(SkillId::kKanna3SoulShear) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const SoulFragments in_reach = FindSoulFragmentsInReach(user, request, skill);
  const std::span<const field::ObjectId> fragments = in_reach.list().first(
      std::min(in_reach.count,
               static_cast<size_t>(std::max(skill.attack_count(), 1))));
  for (const field::ObjectId fragment : fragments) {
    std::ignore =
        field->ExplodeSkillDrop(user, fragment, kSoulShearExplodeDelay);
  }
}

LONEMS_SKILL_USE_GATE(SkillId::kKanna3KishinShoukan) {
  if (GetStandingFoothold(user) == nullptr) {
    return std::string_view("Kishin Shoukan off a foothold");
  }
  return std::nullopt;
}

// The two ends of the caster's floor, within the range to each side
LONEMS_SUMMONED_CAST(SkillId::kKanna3KishinShoukan) {
  std::ignore = user.summoned().RemoveSummoned(
      skill.skill_id(), summoned::SummonedLeaveType::kDefault);
  summoned::SummonedCast cast;
  const wz::StaticFoothold* standing = GetStandingFoothold(user);
  if (standing == nullptr) {
    return cast;
  }
  const wz::FieldTemplate& field = user.field()->field_template();
  const int32_t x = user.position().x;
  const FootholdEnd left = FindFloorEnd(field, *standing, x, true);
  const FootholdEnd right = FindFloorEnd(field, *standing, x, false);
  cast.skill_ids[cast.count] = skill.skill_id();
  cast.positions[cast.count++] = summoned::SummonedPosition{
      .x = left.x, .y = left.y, .foothold = left.foothold, .left = false};
  cast.skill_ids[cast.count] = skill.skill_id();
  cast.positions[cast.count++] = summoned::SummonedPosition{
      .x = right.x, .y = right.y, .foothold = right.foothold, .left = true};
  cast.bounds = summoned::SummonedBounds{
      .left = left.x,
      .top = static_cast<int16_t>(left.y - kKishinBoundsTop),
      .right = right.x,
      .bottom = right.y};
  return cast;
}

LONEMS_SUMMONED_TYPE(SkillId::kKanna3KishinShoukan,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

// CUser::OnKishinShoukanBounds 0x14188F0 once both summons stand
LONEMS_SKILL_HANDLER(SkillId::kKanna3KishinShoukan) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  std::array<uint32_t, 2> ids{};
  size_t found = 0;
  std::optional<summoned::SummonedBounds> bounds;
  for (const summoned::Summoned& kishin : field->summoned_pool().summoned()) {
    if (kishin.owner_id() == user.character_id() &&
        kishin.skill_id() == skill.skill_id() && found < ids.size()) {
      ids[found++] = kishin.id();
      bounds = kishin.bounds();
    }
  }
  if (found != ids.size() || !bounds) {
    util::LogWarn("[Kanna] {} Kishin Shoukan placed {} summons",
                  user.character_id(), found);
    return;
  }
  field->user_pool().Broadcast(net::packets::user::KishinShoukanBounds(
      user.character_id(), ids[0], ids[1], *bounds));
}

LONEMS_SKILL_HANDLER(SkillId::kKanna3BlossomBarrier) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> oldest =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*oldest, false, field->user_pool());
  }
  std::ignore = pool.CreateSkillArea(
      user.character_id(), skill, level,
      field::FieldPoint{.x = user.position().x, .y = user.position().y},
      request.facing_left, std::nullopt, std::chrono::steady_clock::now(),
      field->user_pool());
}

LONEMS_SKILL_HANDLER(SkillId::kKanna3FrozenShikigamiHaunting) {
  CastShikigamiBuff(user, skill, level, kShikigamiBuffNoDamageR);
}

// Its text: a prop % freeze for subTime s on what Shikigami Haunting hits
LONEMS_SKILL_EVENT(SkillId::kKanna3FrozenShikigamiHaunting,
                   SkillEvent::kAttackResolved) {
  const combat::AttackResult* result =
      GetShikigamiBuffAttack(user, skill.skill_id(), event.attack_resolved);
  if (result == nullptr || level <= 0) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SetHitMobStat(user, *result, mob::MobStatFlag::kFreeze, kSkillMobStatusActive,
                skill.skill_id(), std::chrono::seconds(data.sub_time()),
                data.prop(), false);
}

// Each CP 229 cast starts the CP 474 order again at state 0
LONEMS_SKILL_HANDLER(SkillId::kKanna3DemonFury) {
  user.skills().ClearSkillValues(skill.skill_id());
}

// The client clears its repeat on death and sends no CP 474 for it
LONEMS_SKILL_EVENT(SkillId::kKanna3DemonFury, SkillEvent::kDeath) {
  field::Field* field = user.field();
  if (user.skills().skill_values().Get(skill.skill_id(),
                                       kDemonFuryStateValue) == 0) {
    return;
  }
  user.skills().ClearSkillValues(skill.skill_id());
  if (field != nullptr && level > 0) {
    field->user_pool().Broadcast(
        net::packets::user::RepeatSkillControl(
            user.character_id(), skill.skill_id(),
            static_cast<uint8_t>(std::clamp<int32_t>(
                level, 0, std::numeric_limits<uint8_t>::max())),
            std::to_underlying(combat::RepeatSkillState::kEnd)),
        &user);
  }
}

// TryDoingRepeatSkill 0x15565A0 sends 0 at the cast, 1 once, then 2
LONEMS_SKILL_EVENT(SkillId::kKanna3DemonFury, SkillEvent::kRepeatSkillState) {
  SkillEventData::RepeatSkillState& state = event.repeat_skill_state;
  if (state.skill_id != skill.skill_id()) {
    return;
  }
  using combat::RepeatSkillState;
  const int64_t expected =
      user.skills().skill_values().Get(skill.skill_id(), kDemonFuryStateValue);
  const auto loop =
      static_cast<int64_t>(std::to_underlying(RepeatSkillState::kLoop));
  const auto end =
      static_cast<int64_t>(std::to_underlying(RepeatSkillState::kEnd));
  switch (static_cast<RepeatSkillState>(state.state)) {
    case RepeatSkillState::kStart:
      state.accepted =
          expected == 0 && user.skills().SetSkillValue(
                               skill.skill_id(), kDemonFuryStateValue, loop);
      return;
    case RepeatSkillState::kLoop:
      state.accepted =
          expected == loop && user.skills().SetSkillValue(
                                  skill.skill_id(), kDemonFuryStateValue, end);
      return;
    case RepeatSkillState::kEnd:
      state.accepted = expected == loop || expected == end;
      user.skills().ClearSkillValues(skill.skill_id());
      return;
  }
}

// Its text: x % of max HP after a magic kill, once per attack
LONEMS_SKILL_EVENT(SkillId::kKanna3LifebloodRitual,
                   SkillEvent::kAttackResolved) {
  const combat::AttackResult* result = event.attack_resolved.result;
  if (level <= 0 || result == nullptr || user.dead() ||
      std::ranges::none_of(result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.killed;
                           })) {
    return;
  }
  const int64_t heal = int64_t{user.stat().basic_stat().mhp} *
                       skill.GetLevelData(level).x() / util::kPercent32;
  if (heal <= 0) {
    return;
  }
  user.stat().IncHp(util::ClampToInt32(heal));
  user.socket().SendPacket(net::packets::user::UserEffectLocalSkillAffected(
      skill.skill_id(), level));
  if (field::Field* field = user.field(); field != nullptr) {
    field->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillAffected(
            user.character_id(), skill.skill_id(), level),
        &user);
  }
}

}  // namespace lonems::game::skill
