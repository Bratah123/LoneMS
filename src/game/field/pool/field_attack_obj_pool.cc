#include "game/field/pool/field_attack_obj_pool.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <vector>

#include "game/combat/combat.h"
#include "game/constants/combat_constants.h"
#include "game/constants/field_attack_obj_constants.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "net/packet.h"
#include "net/packets/field/field_attack_obj_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_attack_obj_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

// The keydown skill CUserLocal+48128 holds while CP 549 may be sent
constexpr int32_t kArrowPlatterSkill =
    skill::SkillIdValue(skill::SkillId::kRangerArrowPlatter);
// The attackInfo skill that finds the Arrow Blaster's template
constexpr int32_t kArrowBlasterAttackSkill =
    skill::SkillIdValue(skill::SkillId::kUnknownEventSkill1000);

constexpr int64_t kMillisPerSecond = 1000;
constexpr int64_t kPercent = 100;

[[nodiscard]] bool IsWithin(const int64_t a, const int64_t b,
                            const int64_t slack) {
  return std::abs(a - b) <= slack;
}

// Why the owner's held Arrow Platter may not have sent the body
[[nodiscard]] std::optional<std::string_view> CheckHeldArrowBody(
    const user::User& owner, const B2BodyRequest& request,
    const FieldAttackObjClock::time_point now) {
  const std::optional<combat::KeydownHold>& hold = owner.keydown_hold();
  if (request.skill_id != kArrowPlatterSkill || !hold ||
      hold->skill_id != kArrowPlatterSkill ||
      (hold->released
           ? now - *hold->released > constants::kKeydownEndAttackWindow
           : now - hold->last_request > constants::kKeydownHoldTimeout)) {
    return "no live object or Arrow Platter hold casts it";
  }
  if (!IsWithin(request.x, owner.position().x, constants::kMaxB2BodyOffsetX) ||
      !IsWithin(request.y, owner.position().y, constants::kMaxB2BodyOffsetY)) {
    return "too far from its owner";
  }
  if (request.density != constants::kArrowBlasterBodyDensity ||
      request.friction > constants::kMaxHeldArrowBodyFixture ||
      request.restitution > constants::kMaxHeldArrowBodyFixture) {
    return "not a held arrow's fixture";
  }
  return std::nullopt;
}

}  // namespace

bool IsPlacedFieldAttackObjSkill(const int32_t skill_id) {
  return skill_id == kArrowBlasterAttackSkill;
}

bool IsTrackedB2BodySkill(const int32_t skill_id) {
  return skill_id == kArrowBlasterAttackSkill || skill_id == kArrowPlatterSkill;
}

bool ArrowPlaterObjRequest::Decode(net::InPacket& packet) {
  flip = packet.Decode1() != 0;
  x = static_cast<int32_t>(packet.Decode4());
  y = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

bool B2BodyRequest::DecodeType(net::InPacket& packet) {
  type = static_cast<B2BodyType>(packet.Decode2());
  return !packet.failed();
}

bool B2BodyRequest::Decode(net::InPacket& packet) {
  owner_id = packet.Decode4();
  body_serial = packet.Decode4();
  x = static_cast<int16_t>(packet.Decode2());
  y = static_cast<int16_t>(packet.Decode2());
  skill_id = static_cast<int32_t>(packet.Decode4());
  left = packet.Decode1() != 0;
  unknown_flag = packet.Decode1();
  density = packet.Decode2();
  friction = packet.Decode2();
  restitution = packet.Decode2();
  vx = static_cast<int32_t>(packet.Decode4());
  vy = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

void FieldAttackObjPool::OnArrowPlaterObjRequest(
    const user::User& owner, const ArrowPlaterObjRequest& request,
    const FieldAttackObjClock::time_point now, const UserPool& users) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[FieldAttackObj] {} Arrow Blaster refused: {}",
                  owner.character_id(), reason);
  };
  if (owner.dead()) {
    refuse("the character is dead");
    return;
  }
  const std::optional<combat::KeydownHold>& hold = owner.keydown_hold();
  if (!hold || hold->skill_id != kArrowPlatterSkill || hold->released ||
      now - hold->last_request > constants::kKeydownHoldTimeout) {
    refuse("no Arrow Platter keydown");
    return;
  }
  const skill::SkillLevel platter =
      skill::GetSkillLevel(owner.character_data(), kArrowPlatterSkill);
  if (platter.level <= 0 || platter.entry == nullptr) {
    refuse("Arrow Platter is not learned");
    return;
  }
  const int32_t lifetime = platter.entry->GetLevelData(platter.level).u();
  if (lifetime <= 0) {
    refuse("no lifetime at this level");
    return;
  }
  if (!IsWithin(request.x, owner.position().x,
                constants::kArrowPlaterObjPlaceSlackX) ||
      !IsWithin(request.y, owner.position().y,
                constants::kArrowPlaterObjPlaceSlackY)) {
    util::LogWarn(
        "[FieldAttackObj] {} Arrow Blaster refused: placed at ({}, {}), user "
        "at ({}, {})",
        owner.character_id(), request.x, request.y, owner.position().x,
        owner.position().y);
    return;
  }
  const wz::FieldAttackObjAttackInfo* attack =
      wz::FieldAttackObjInfo::Get().FindAttackInfo(kArrowBlasterAttackSkill);
  if (attack == nullptr) {
    refuse("no FieldAttackObjInfo template attacks with it");
    return;
  }
  if (const FieldAttackObj* placed =
          FindOwned(owner.character_id(), attack->skill_id)) {
    if (now - placed->created < constants::kMinArrowPlaterObjRequestInterval) {
      refuse("placed again too soon");
      return;
    }
    Remove(placed->id, users);
  }
  if (objects_.size() >= constants::kMaxFieldAttackObjs) {
    refuse("the field holds the most objects");
    return;
  }
  const ObjectId id = objects_.Insert(
      FieldAttackObj{.template_id = attack->template_id,
                     .owner_id = owner.character_id(),
                     .attack_skill_id = attack->skill_id,
                     .attack_index = attack->index,
                     .x = request.x,
                     .y = request.y,
                     .flip = request.flip,
                     .created = now,
                     .expires = now + std::chrono::seconds(lifetime),
                     .body_window_start = now,
                     .body_window_count = 0});
  FieldAttackObj* created = objects_.Find(id);
  created->id = id;
  users.Broadcast(net::packets::field_attack_obj::ObjCreatePacket(*created));
  owner.socket().SendPacket(
      net::packets::field_attack_obj::SetAttack(id, created->attack_index));
  util::LogDebug("[FieldAttackObj] {} placed object {} (template {}) for {} s",
                 owner.character_id(), id, created->template_id, lifetime);
}

void FieldAttackObjPool::OnB2BodyRequest(
    const user::User& owner, const B2BodyRequest& request,
    const int32_t field_id, const FieldAttackObjClock::time_point now,
    const UserPool& users) {
  const auto drop = [&](const std::string_view reason) {
    util::LogDebug("[FieldAttackObj] {} body of skill {} dropped: {}",
                   owner.character_id(), request.skill_id, reason);
  };
  if (request.owner_id != owner.character_id()) {
    drop("sent for another owner");
    return;
  }
  if (FieldAttackObj* obj =
          FindOwnedMutable(owner.character_id(), request.skill_id)) {
    if (!IsWithin(request.x, obj->x, constants::kMaxB2BodyOffsetX) ||
        !IsWithin(request.y, obj->y, constants::kMaxB2BodyOffsetY)) {
      drop("too far from its object");
      return;
    }
    if (request.density != constants::kArrowBlasterBodyDensity ||
        request.friction != constants::kArrowBlasterBodyFriction ||
        request.restitution != constants::kArrowBlasterBodyRestitution) {
      drop("not the Arrow Blaster's fixture");
      return;
    }
    if (now - obj->body_window_start >= constants::kB2BodyWindow) {
      obj->body_window_start = now;
      obj->body_window_count = 0;
    }
    if (obj->body_window_count >= constants::kMaxB2BodiesPerWindow) {
      util::LogDebug("[FieldAttackObj] {} body of object {} over the rate",
                     owner.character_id(), obj->id);
      return;
    }
    ++obj->body_window_count;
  } else if (const auto refused = CheckHeldArrowBody(owner, request, now)) {
    drop(*refused);
    return;
  }
  const skill::SkillLevel level =
      skill::GetSkillLevel(owner.character_data(), request.skill_id);
  if (level.level <= 0 || level.entry == nullptr) {
    drop("the skill is not learned");
    return;
  }
  const wz::SkillLevelData data = level.entry->GetLevelData(level.level);
  const int64_t speed_squared =
      (int64_t{request.vx} * request.vx) + (int64_t{request.vy} * request.vy);
  const int64_t aimed_squared =
      (int64_t{data.x()} * data.x()) + (int64_t{data.y()} * data.y());
  if (!IsWithin(request.vx, 0, constants::kMaxB2BodyVelocity) ||
      !IsWithin(request.vy, 0, constants::kMaxB2BodyVelocity) ||
      std::abs(speed_squared - aimed_squared) * kPercent >
          aimed_squared * constants::kB2BodySpeedSquaredSlackPercent) {
    drop("not the skill's speed");
    return;
  }
  EraseBodies(now, 0);
  const auto owned = static_cast<size_t>(
      std::ranges::count(bodies_, owner.character_id(), &B2Body::owner_id));
  if (owned >= constants::kMaxLiveB2BodiesPerOwner ||
      bodies_.size() >= constants::kMaxLiveB2Bodies) {
    drop("too many bodies in flight");
    return;
  }
  // Box2DObjThough 0x878470 and MakePhysicalShape add tTime to the clock as ms
  const int32_t life_ms = data.time();
  bodies_.push_back(
      B2Body{.owner_id = owner.character_id(),
             .serial = request.body_serial,
             .skill_id = request.skill_id,
             .x = request.x,
             .y = request.y,
             .created = now,
             .attack_deadline = now + std::chrono::milliseconds(life_ms) +
                                constants::kB2BodyAttackSlack});
  users.BroadcastCoalesced(
      net::packets::user::UserB2BodyResult(owner.character_id(), field_id,
                                           request, life_ms),
      &owner);
}

bool FieldAttackObjPool::TakeB2BodyAttack(
    const uint32_t owner_id, const uint32_t serial, const int32_t skill_id,
    const int32_t x, const int32_t y,
    const FieldAttackObjClock::time_point now) {
  const auto found = std::ranges::find_if(bodies_, [&](const B2Body& body) {
    return body.owner_id == owner_id && body.serial == serial;
  });
  if (found == bodies_.end()) {
    return false;
  }
  const B2Body body = *found;
  *found = bodies_.back();
  bodies_.pop_back();
  const int64_t flown_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - body.created)
          .count();
  const int64_t reach =
      constants::kB2BodyTravelSlack +
      (flown_ms * constants::kMaxB2BodyTravelPerSecond / kMillisPerSecond);
  return body.skill_id == skill_id && now <= body.attack_deadline &&
         IsWithin(x, body.x, reach) && IsWithin(y, body.y, reach);
}

void FieldAttackObjPool::EraseBodies(const FieldAttackObjClock::time_point now,
                                     const uint32_t owner_id) {
  std::erase_if(bodies_, [&](const B2Body& body) {
    return now > body.attack_deadline ||
           (owner_id != 0 && body.owner_id == owner_id);
  });
}

void FieldAttackObjPool::RemoveOwned(const uint32_t owner_id,
                                     const UserPool& users) {
  // Erase moves the last object into the hole, which this loop already checked
  for (size_t i = objects_.size(); i > 0; --i) {
    const FieldAttackObj& obj = objects_.objects()[i - 1];
    if (obj.owner_id == owner_id) {
      Remove(obj.id, users);
    }
  }
  EraseBodies(FieldAttackObjClock::now(), owner_id);
}

const FieldAttackObj* FieldAttackObjPool::FindOwned(
    const uint32_t owner_id, const int32_t attack_skill_id) const {
  for (const FieldAttackObj& obj : objects_.objects()) {
    if (obj.owner_id == owner_id && obj.attack_skill_id == attack_skill_id) {
      return &obj;
    }
  }
  return nullptr;
}

FieldAttackObj* FieldAttackObjPool::FindOwnedMutable(
    const uint32_t owner_id, const int32_t attack_skill_id) {
  for (FieldAttackObj& obj : objects_.objects()) {
    if (obj.owner_id == owner_id && obj.attack_skill_id == attack_skill_id) {
      return &obj;
    }
  }
  return nullptr;
}

void FieldAttackObjPool::SendEnterField(const user::User& user) const {
  for (const FieldAttackObj& obj : objects_.objects()) {
    user.socket().SendPacket(
        net::packets::field_attack_obj::FieldAttackObjSendAll(obj));
  }
}

void FieldAttackObjPool::Update(const FieldAttackObjClock::time_point now,
                                const UserPool& users) {
  // Erase moves the last object into the hole, which this loop already checked
  for (size_t i = objects_.size(); i > 0; --i) {
    const FieldAttackObj& obj = objects_.objects()[i - 1];
    if (now >= obj.expires) {
      Remove(obj.id, users);
    }
  }
  EraseBodies(now, 0);
}

void FieldAttackObjPool::Remove(const ObjectId id, const UserPool& users) {
  if (objects_.Find(id) == nullptr) {
    return;
  }
  users.Broadcast(net::packets::field_attack_obj::ObjRemovePacketByKey(id));
  objects_.Erase(id);
}

}  // namespace lonems::game::field
