#ifndef LONEMS_GAME_FIELD_POOL_FIELD_ATTACK_OBJ_POOL_H_
#define LONEMS_GAME_FIELD_POOL_FIELD_ATTACK_OBJ_POOL_H_

#include <chrono>
#include <cstdint>
#include <span>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

using FieldAttackObjClock = std::chrono::steady_clock;

// One object on the field (client CFieldAttackObj)
struct FieldAttackObj {
  ObjectId id = 0;
  int32_t template_id = 0;
  // CFieldAttackObj+4, the character whose skill placed it
  uint32_t owner_id = 0;
  // Its template's attackInfo, which the owner's attacks through it cast
  int32_t attack_skill_id = 0;
  uint8_t attack_index = 0;
  int32_t x = 0;
  int32_t y = 0;
  // Faces right, CFieldAttackObj::IsLeft 0x8777B0 returns its negation
  bool flip = false;
  FieldAttackObjClock::time_point created;
  FieldAttackObjClock::time_point expires;
  FieldAttackObjClock::time_point body_window_start;
  uint32_t body_window_count = 0;
};

// An attackInfo skill of an object the pool places, so a live one gates it
[[nodiscard]] bool IsPlacedFieldAttackObjSkill(int32_t skill_id);

// CP 549 (CUserLocal::RequestCreateArrowFlaterObj 0x149CE60)
struct ArrowPlaterObjRequest {
  // (action & 1) == 0, the user faces right
  bool flip = false;
  int32_t x = 0;
  int32_t y = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 256 u16 type, the CUserLocal::OnB2BodyResult 0x14DADB0 cases
enum class B2BodyType : uint16_t {
  kBox2DObjThough = 4,
};

// CP 256 type 4 (CFieldAttackObj::DoActiveSkill_Box2DObjThough 0x878110)
struct B2BodyRequest {
  B2BodyType type = B2BodyType::kBox2DObjThough;
  uint32_t owner_id = 0;
  // The sender's own ++dword_1E1F758, never sent on
  uint32_t body_serial = 0;
  int16_t x = 0;
  int16_t y = 0;
  int32_t skill_id = 0;
  bool left = false;
  uint8_t unknown_flag = 0;
  // b2FixtureDef density, friction and restitution, each times 10
  uint16_t density = 0;
  uint16_t friction = 0;
  uint16_t restitution = 0;
  // The speed with no sign, the sender applies its facing
  int32_t vx = 0;
  int32_t vy = 0;

  // Reads the u16 type only. Decode the body when it is kBox2DObjThough
  [[nodiscard]] bool DecodeType(net::InPacket& packet);
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// Client CFieldAttackObjPool
class FieldAttackObjPool {
 public:
  // CP 549: replaces the owner's object, LP 1211 to all, LP 1216 to it
  void OnArrowPlaterObjRequest(const user::User& owner,
                               const ArrowPlaterObjRequest& request,
                               FieldAttackObjClock::time_point now,
                               const UserPool& users);
  // CP 256 type 4 from the owner's live object, LP 662 to the others
  void OnB2BodyRequest(const user::User& owner, const B2BodyRequest& request,
                       int32_t field_id, FieldAttackObjClock::time_point now,
                       const UserPool& users);
  // LP 1212 to the field for each of the owner's objects
  void RemoveOwned(uint32_t owner_id, const UserPool& users);

  [[nodiscard]] const FieldAttackObj* Find(ObjectId id) const {
    return objects_.Find(id);
  }
  // The owner's live object whose attackInfo casts the skill
  [[nodiscard]] const FieldAttackObj* FindOwned(uint32_t owner_id,
                                                int32_t attack_skill_id) const;
  [[nodiscard]] std::span<const FieldAttackObj> objects() const {
    return objects_.objects();
  }

  // LP 1221 per object to a user entering
  void SendEnterField(const user::User& user) const;
  // Removes every expired object with LP 1212
  void Update(FieldAttackObjClock::time_point now, const UserPool& users);

 private:
  [[nodiscard]] FieldAttackObj* FindOwnedMutable(uint32_t owner_id,
                                                 int32_t attack_skill_id);
  void Remove(ObjectId id, const UserPool& users);

  ObjectSlots<FieldAttackObj> objects_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_FIELD_ATTACK_OBJ_POOL_H_
