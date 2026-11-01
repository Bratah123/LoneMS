#include "game/field/pool/field_attack_obj_pool.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>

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

[[nodiscard]] bool IsWithin(const int64_t a, const int64_t b,
                            const int64_t slack) {
  return std::abs(a - b) <= slack;
}

}  // namespace

bool IsPlacedFieldAttackObjSkill(const int32_t skill_id) {
  return skill_id == kArrowBlasterAttackSkill;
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
  FieldAttackObj* obj =
      FindOwnedMutable(owner.character_id(), request.skill_id);
  if (obj == nullptr) {
    drop("no live object of its own casts it");
    return;
  }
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
  if (!IsWithin(request.vx, 0, constants::kMaxB2BodyVelocity) ||
      !IsWithin(request.vy, 0, constants::kMaxB2BodyVelocity)) {
    drop("too fast");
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
  const skill::SkillLevel level =
      skill::GetSkillLevel(owner.character_data(), request.skill_id);
  if (level.level <= 0 || level.entry == nullptr) {
    drop("the skill is not learned");
    return;
  }
  // Box2DObjThough 0x878470 adds the level's tTime to the clock as ms
  const int32_t life_ms = level.entry->GetLevelData(level.level).time();
  users.BroadcastCoalesced(
      net::packets::user::UserB2BodyResult(owner.character_id(), field_id,
                                           request, life_ms),
      &owner);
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
}

void FieldAttackObjPool::Remove(const ObjectId id, const UserPool& users) {
  if (objects_.Find(id) == nullptr) {
    return;
  }
  users.Broadcast(net::packets::field_attack_obj::ObjRemovePacketByKey(id));
  objects_.Erase(id);
}

}  // namespace lonems::game::field
