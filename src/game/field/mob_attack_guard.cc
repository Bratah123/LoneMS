#include "game/field/mob_attack_guard.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <utility>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/mob/mob.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {
namespace {

constexpr int32_t kMobAttackHitTolerance = 32;
constexpr std::chrono::milliseconds kEarlyHitTolerance{300};
constexpr std::chrono::milliseconds kLateHitTolerance{1000};

int32_t CellOriginX(const int32_t x, const mob::MobAttackRange& range,
                    const int32_t index, const bool left) {
  const int32_t width = range.rect.right - range.rect.left;
  const int32_t dx = width / 2 + width * (index + range.start);
  return x + (left ? dx : -dx);
}

// CWvsPhysicalSpace2D::GetFootholdRange 0x172F4C0
std::optional<int16_t> AreaFloor(const Field& field, const int32_t x,
                                 const int32_t y) {
  constexpr int32_t kFloorReach = 100;
  const std::span<const wz::StaticFoothold> footholds =
      field.field_template().footholds();
  for (const uint32_t index : field.foothold_index().BucketAt(x)) {
    const auto& floor = footholds[index];
    if (floor.x1 >= floor.x2 || x < floor.x1 || x > floor.x2 ||
        !field.IsFootholdActive(floor.sn)) {
      continue;
    }
    const auto height =
        floor.y1 +
        (int64_t{x - floor.x1} * (floor.y2 - floor.y1)) / (floor.x2 - floor.x1);
    if (height >= y - kFloorReach && height <= y + kFloorReach) {
      return static_cast<int16_t>(height);
    }
  }
  return std::nullopt;
}

// CWvsPhysicalSpace2D::CanWalkThrough 0x172A3A0
bool GroundConnected(const Field& field, const int32_t source_sn,
                     const int32_t target_sn) {
  const auto& map = field.field_template();
  const auto* source = map.GetFoothold(source_sn);
  const auto* target = map.GetFoothold(target_sn);
  if (source == nullptr || target == nullptr || target->x1 == target->x2 ||
      !field.IsFootholdActive(target_sn)) {
    return false;
  }
  const bool right = source->x2 <= target->x1;
  if (source != target && !right && target->x2 > source->x1) {
    return false;
  }
  for (size_t n = 0; source != nullptr && source->x1 != source->x2 &&
                     n < map.footholds().size();
       ++n) {
    if (!field.IsFootholdActive(source->sn)) {
      return false;
    }
    if (source == target) {
      return true;
    }
    source = map.GetFoothold(right ? source->next : source->prev);
  }
  return false;
}

bool IntersectsUser(const mob::MobAttackRange& range, const bool left,
                    const int32_t origin_x, const int32_t origin_y,
                    const user::FieldPosition& user) {
  const int32_t dx = left ? user.x - origin_x : origin_x - user.x;
  const int32_t dy = user.y - origin_y;
  return dx >= range.rect.left - kMobAttackHitTolerance &&
         dx <= range.rect.right + kMobAttackHitTolerance &&
         dy >= range.rect.top - kMobAttackHitTolerance &&
         dy <= range.rect.bottom + constants::kUserBodyHeight +
                   kMobAttackHitTolerance;
}

bool Due(const MobAttackGuard::Clock::time_point impact,
         const MobAttackGuard::Clock::time_point now) {
  return now >= impact - kEarlyHitTolerance &&
         now <= impact + kLateHitTolerance;
}

}  // namespace

bool IsMobAreaWarning(const Field& field, const mob::Mob& mob,
                      const int32_t slot, const int32_t x, const int32_t y,
                      const int32_t delay_ms) {
  const mob::MobGeometry* geometry = mob.geometry();
  if (geometry == nullptr || slot < 0 ||
      std::cmp_greater_equal(slot, mob.mob_template().attacks().size()) ||
      std::cmp_greater_equal(slot, geometry->attacks.size())) {
    return false;
  }
  const auto row = static_cast<size_t>(slot);
  const auto& range = geometry->attacks[row];
  const auto& attack = mob.mob_template().attacks()[row];
  if (static_cast<mob::MobAttackShape>(attack.type) !=
          mob::MobAttackShape::kArea ||
      attack.disease <= 0 || delay_ms < range.attack_after ||
      int64_t{delay_ms} >=
          int64_t{range.attack_after} + std::max(range.rand_delay_attack, 1)) {
    return false;
  }
  const int32_t half_width = (range.rect.right - range.rect.left) / 2;
  for (const bool left : {true, false}) {
    const int32_t center =
        (left ? range.rect.left : -range.rect.right) + half_width;
    for (int32_t i = 0; i < range.area_count; ++i) {
      const auto origin = CellOriginX(mob.x(), range, i, left);
      if (origin + center == x) {
        const auto floor = AreaFloor(field, origin, mob.y());
        if (floor && *floor + range.rect.bottom == y) {
          return true;
        }
      }
    }
  }
  return false;
}

MobAttackGuard::Body* MobAttackGuard::Find(const ObjectId mob_id) {
  const auto found = std::ranges::find(bodies_, mob_id, &Body::oid);
  return found == bodies_.end() ? nullptr : &*found;
}

MobAttackGuard::Body& MobAttackGuard::BodyFor(const ObjectId mob_id) {
  if (Body* body = Find(mob_id)) {
    return *body;
  }
  Body& body = bodies_.emplace_back();
  body.oid = mob_id;
  return body;
}

void MobAttackGuard::Forget(const ObjectId mob_id) {
  std::erase_if(bodies_,
                [mob_id](const Body& body) { return body.oid == mob_id; });
}

void MobAttackGuard::ArmFsmAttack(const mob::Mob& mob,
                                  const Clock::time_point until) {
  if (mob.geometry() != nullptr) {
    BodyFor(mob.object_id()).fsm_until = until + kLateHitTolerance;
  }
}

void MobAttackGuard::VoidHits(const ObjectId mob_id, const int32_t slot) {
  Body* body = Find(mob_id);
  if (body != nullptr && slot >= 0 && std::cmp_less(slot, body->casts.size())) {
    body->casts[static_cast<size_t>(slot)].impact = {};
  }
}

bool MobAttackGuard::Start(mob::Mob& mob, const int32_t slot,
                           const MobMoveRequest& request, const Field& field,
                           const Clock::time_point now) {
  const mob::MobGeometry* geometry = mob.geometry();
  const auto slots = mob.mob_template().attacks();
  if (geometry == nullptr || slot < 0 ||
      std::cmp_greater_equal(slot, slots.size()) ||
      std::cmp_greater_equal(slot, geometry->attacks.size()) || mob.dead()) {
    return false;
  }
  Body& body = BodyFor(mob.object_id());
  const auto row = static_cast<size_t>(slot);
  const auto& attack = slots[row];
  const auto& range = geometry->attacks[row];
  Cast& cast = body.casts[row];
  const auto shape = static_cast<mob::MobAttackShape>(attack.type);
  const auto slack = constants::kMobSkillCastSlack;
  if (now + slack < cast.ready || attack.con_mp > mob.mp() ||
      !request.multi_target.empty() ||
      (range.only_fsm
           ? now > body.fsm_until
           : now + slack < std::max(body.next_attack,
                                    mob.skill_state().after_delay_until()))) {
    return false;
  }
  const bool left = (request.action & 1) != 0;
  if (attack.one_way != 0 && (attack.one_way < 0) != left &&
      (attack.ignore_range != 0 || (attack.one_way < 0) != mob.facing_left())) {
    return false;
  }
  // CMob::TryDoingAttack 0xAD6FF0 -> delay since its previous attack
  constexpr std::chrono::milliseconds kAreaInterval{2500};
  constexpr std::chrono::milliseconds kGroundInterval{4500};
  if ((shape == mob::MobAttackShape::kArea &&
       now + slack < body.last_attack + kAreaInterval) ||
      (shape == mob::MobAttackShape::kGround &&
       now + slack < body.last_attack + kGroundInterval)) {
    return false;
  }
  if (shape == mob::MobAttackShape::kArea) {
    if (request.target_info == 0 ||
        (range.area_count < std::numeric_limits<uint32_t>::digits &&
         (request.target_info >> range.area_count) != 0) ||
        std::popcount(request.target_info) > range.attack_count ||
        (!request.rand_times.empty() &&
         std::cmp_not_equal(request.rand_times.size(), range.attack_count)) ||
        std::ranges::any_of(request.rand_times, [&](const int16_t delay) {
          return delay < 0 || delay >= range.rand_delay_attack;
        })) {
      return false;
    }
    size_t count = 0;
    decltype(body.cells) cells{};
    for (int32_t i = 0; i < range.area_count; ++i) {
      if ((request.target_info & (uint32_t{1} << i)) == 0) {
        continue;
      }
      const int32_t x = CellOriginX(mob.x(), range, i, left);
      const auto y = AreaFloor(field, x, mob.y());
      if (!y) {
        return false;
      }
      const int16_t delay =
          request.rand_times.empty() ? 0 : request.rand_times[count];
      cells[count++] = {.x = static_cast<int16_t>(x), .y = *y, .delay = delay};
    }
    body.cells = cells;
    body.cell_count = count;
  } else if (!request.rand_times.empty()) {
    return false;
  }
  body.last_attack = now;
  body.next_attack = now + std::chrono::milliseconds(attack.after_delay);
  if (range.only_fsm) {
    body.fsm_until = {};
  }
  cast = {.ready = now + std::chrono::milliseconds(attack.cooltime),
          .impact = now + std::chrono::milliseconds(range.attack_after),
          .victims = {},
          .left = left};
  mob.DrainMp(attack.con_mp, now);
  return true;
}

bool MobAttackGuard::TakeHit(const mob::Mob& mob, const int32_t slot,
                             const user::User& user, const Field& field,
                             const Clock::time_point now) {
  const mob::MobGeometry* geometry = mob.geometry();
  Body* body = Find(mob.object_id());
  if (geometry == nullptr || body == nullptr || slot < 0 ||
      std::cmp_greater_equal(slot, geometry->attacks.size()) ||
      std::cmp_greater_equal(slot, mob.mob_template().attacks().size())) {
    return false;
  }
  const auto row = static_cast<size_t>(slot);
  Cast& cast = body->casts[row];
  if (cast.impact == Clock::time_point{}) {
    return false;
  }
  const auto& range = geometry->attacks[row];
  const auto& position = user.position();
  const auto shape =
      static_cast<mob::MobAttackShape>(mob.mob_template().attacks()[row].type);
  uint32_t hit = 1;
  if (shape == mob::MobAttackShape::kArea) {
    hit = 0;
    int32_t closest = std::numeric_limits<int32_t>::max();
    for (size_t i = 0; i < body->cell_count; ++i) {
      const auto& cell = body->cells[i];
      const auto impact = cast.impact + std::chrono::milliseconds(cell.delay);
      const int32_t distance = std::abs(position.x - cell.x);
      if (distance < closest && Due(impact, now) &&
          IntersectsUser(range, cast.left, cell.x, cell.y, position)) {
        closest = distance;
        hit = uint32_t{1} << i;
      }
    }
    if (hit == 0) {
      return false;
    }
  } else if (!Due(cast.impact, now) ||
             (shape == mob::MobAttackShape::kGround
                  ? !GroundConnected(field, mob.foothold(), position.foothold)
                  : !IntersectsUser(range, cast.left, mob.x(), mob.y(),
                                    position))) {
    return false;
  }
  for (auto& victim : cast.victims) {
    if (victim.character_id == 0 ||
        victim.character_id == user.character_id()) {
      if ((victim.hits & hit) != 0) {
        return false;
      }
      victim.character_id = user.character_id();
      victim.hits |= hit;
      return true;
    }
  }
  return false;
}

}  // namespace lonems::game::field
