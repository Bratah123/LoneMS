#ifndef LONEMS_GAME_FIELD_POOL_FIELD_ATTACK_OBJ_POOL_H_
#define LONEMS_GAME_FIELD_POOL_FIELD_ATTACK_OBJ_POOL_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class FieldTemplate;
struct FieldAttackObjSpawn;
}  // namespace lonems::wz

namespace lonems::game::field {

using FieldAttackObjClock = std::chrono::steady_clock;

// One object on the field (client CFieldAttackObj)
struct FieldAttackObj {
  ObjectId id = 0;
  int32_t template_id = 0;
  // CFieldAttackObj+4: a skill object's placer, a placed object's boarder
  uint32_t owner_id = 0;
  // The pool's PlacedRow of a placed object, empty for a skill's
  std::optional<uint8_t> placed_row;
  // The cannon shots and push acts of the current boarding
  int32_t shots = 0;
  int32_t push_acts = 0;
  FieldAttackObjClock::time_point last_shot;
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
// A skill whose box attacks need a body the pool relayed (Arrow Platter's)
[[nodiscard]] bool IsTrackedB2BodySkill(int32_t skill_id);
// A body a shot fires with no held keydown, whose CP 256 pays the skill
[[nodiscard]] bool IsShotBodySkill(int32_t skill_id);
// The attack a shot body ends with, sent only as its box attack
[[nodiscard]] bool IsShotBodyEndSkill(int32_t skill_id);

// CP 549 (CUserLocal::RequestCreateArrowFlaterObj 0x149CE60)
struct ArrowPlaterObjRequest {
  // (action & 1) == 0, the user faces right
  bool flip = false;
  int32_t x = 0;
  int32_t y = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 555 (CFieldAttackObjPool::RequestBoardFromLocalUser 0x87B870)
struct FieldAttackObjBoardRequest {
  ObjectId id = 0;
  // The sender's own position, never the object's
  int32_t x = 0;
  int32_t y = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 556 (CFieldAttackObjPool::RequestGetOffFromLocalUser 0x87B5C0)
struct FieldAttackObjGetOffRequest {
  ObjectId id = 0;
  // 0 from the Sit key, 1 from an aim reset or a sniping end. No reader
  uint8_t unknown_get_off_flag = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 762 (CFieldAttackObj::PushAct 0x879F50)
struct FieldAttackObjPushActRequest {
  ObjectId id = 0;
  uint32_t owner_id = 0;
  // CFieldAttackObj::CreateAct 0x877E60: 4 + n plays act/attack/n
  uint32_t act = 0;
  bool flip = false;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 256 u16 type, the CUserLocal::OnB2BodyResult 0x14DADB0 cases
enum class B2BodyType : uint16_t {
  kCreate = 0,
  kSetVelocity = 3,
  kBox2DObjThough = 4,
  kDestroyReserve = 5,
};

// OnB2BodyResult 0x14DB925 u8 -> BX_BODYDATA+16, the fixture shape
enum class B2BodyShape : uint8_t {
  kCircle = 4,
  kBox = 5,
};

// CP 256 type 0 (SendReservedB2Packet 0xD48BE0, OnB2BodyResult 0x14DBF93)
struct B2BodyCreateRequest {
  // The summon owner for a newcomer's box copy, else the sender
  uint32_t owner_id = 0;
  // 1 when the sender owns the summon whose box this is, no client reader
  uint8_t owned = 0;
  // The sender's own ++dword_1E1F758
  uint32_t body_serial = 0;
  B2BodyShape shape = B2BodyShape::kBox;
  int16_t x = 0;
  int16_t y = 0;
  // Shape 5 only, the summon level's rect
  uint16_t width = 0;
  uint16_t height = 0;
  // Seconds, OnB2BodyResult 0x14DBA31 adds 1000 x life to the clock
  uint16_t life = 0;
  int32_t skill_id = 0;
  uint16_t skill_level = 0;
  bool left = false;
  // The LP 662 flag the server echoes, 1 for a newcomer's private copy
  uint8_t copy = 0;
  // b2FixtureDef density, friction and restitution, each times 10
  uint16_t density = 0;
  uint16_t friction = 0;
  uint16_t restitution = 0;

  // False for a shape the Hypogram senders never write
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 256 type 3 (OnB2BodyResult 0x14DC0A3), the orb's push
struct B2BodyVelocityRequest {
  uint32_t sender_id = 0;
  // The orb's body id on the sender's client
  uint32_t body_id = 0;
  int32_t skill_id = 0;
  int32_t skill_level = 0;
  // Ten times the velocity, LP 662 type 3 relays it as sent
  int32_t vx = 0;
  int32_t vy = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 256 type 4 (Box2DObjThough 0x878110, MakePhysicalShape 0x1533D30)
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

// A relayed CP 256 body, kept for the one box attack it may send
struct B2Body {
  uint32_t owner_id = 0;
  uint32_t serial = 0;
  int32_t skill_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  FieldAttackObjClock::time_point created;
  // The body's tTime plus the attack slack
  FieldAttackObjClock::time_point attack_deadline;
  // The contact attacks it may still send, mobCount for a shot body
  int32_t hits_left = 1;
  // CBox2DMan::Step 0x5A5DC3 attacks with this at the body's life end
  int32_t end_skill_id = 0;
  FieldAttackObjClock::time_point end_from;
};

// Client CFieldAttackObjPool
class FieldAttackObjPool {
 public:
  // CP 549: replaces the owner's object, LP 1211 to all, LP 1216 to it
  void OnArrowPlaterObjRequest(const user::User& owner,
                               const ArrowPlaterObjRequest& request,
                               FieldAttackObjClock::time_point now,
                               const UserPool& users);
  // CP 256 from the owner's object, held keydown or shot, LP 662 to others
  bool OnB2BodyRequest(const user::User& owner, const B2BodyRequest& request,
                       int32_t field_id, FieldAttackObjClock::time_point now,
                       const UserPool& users);
  // CP 256 type 0 of a Hypogram box or orb, LP 662 type 0 to its receivers
  bool OnB2BodyCreateRequest(const user::User& sender,
                             const B2BodyCreateRequest& request,
                             int32_t field_id,
                             FieldAttackObjClock::time_point now,
                             const UserPool& users);
  // CP 256 type 3 of a relayed Hypogram orb, LP 662 type 3 to its receivers
  bool OnB2BodyVelocityRequest(const user::User& sender,
                               const B2BodyVelocityRequest& request,
                               int32_t field_id,
                               FieldAttackObjClock::time_point now,
                               const UserPool& users);
  // Forgets every body any client built for the summon
  void RemoveSummonedBodies(ObjectId summoned_id);
  // A hit uses a body up, a shot body's mobCount contacts and one end attack
  [[nodiscard]] bool TakeB2BodyAttack(uint32_t owner_id, uint32_t serial,
                                      int32_t skill_id, int32_t x, int32_t y,
                                      FieldAttackObjClock::time_point now);
  // LP 1212 for each of the owner's objects, its bodies and summon bodies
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

  // The template's fieldAttackObj rows, only for a field whose feature drives
  void EnablePlaced(const wz::FieldTemplate& field_template,
                    FieldAttackObjClock::time_point now);
  // Every placed object leaves (LP 1212, which dismounts) and none comes back
  void DisablePlaced(const UserPool& users);
  // The placed object the character rides, else null
  [[nodiscard]] const FieldAttackObj* FindBoarded(uint32_t character_id) const;
  // Exclusive on the client, so every path answers, LP 1217 or StatChanged
  void OnBoardRequest(user::User& user,
                      const FieldAttackObjBoardRequest& request,
                      FieldAttackObjClock::time_point now,
                      const UserPool& users);
  // Exclusive on the client, so every path answers, LP 1218 or StatChanged
  void OnGetOffRequest(const user::User& user,
                       const FieldAttackObjGetOffRequest& request,
                       FieldAttackObjClock::time_point now,
                       const UserPool& users);
  // CP 762 from a cannon's boarder, LP 1219 to the others
  void OnPushActRequest(const user::User& user,
                        const FieldAttackObjPushActRequest& request,
                        const UserPool& users);
  // The boarding buff ended or the rider left: LP 1218 success to the field
  void GetOff(uint32_t character_id, FieldAttackObjClock::time_point now,
              const UserPool& users);
  // An airplane's vehicle came from a takeoff in this field and still holds
  [[nodiscard]] bool HasAirplaneRide(uint32_t character_id) const;
  void EndAirplaneRide(uint32_t character_id);
  // False inside the mob's last seal plus sealedCooltime, else starts anew
  [[nodiscard]] bool TakeHarpoonSeal(ObjectId mob_id,
                                     std::chrono::seconds sealed_cooltime,
                                     FieldAttackObjClock::time_point now);

  // LP 1221 per object to a user entering
  void SendEnterField(const user::User& user) const;
  // Expired skill objects and spent bodies go, placed rows run their clocks
  void Update(FieldAttackObjClock::time_point now, const UserPool& users);

 private:
  // One Map.wz fieldAttackObj row's life
  enum class PlacedPhase : uint8_t {
    kFree,
    kBoarded,
    // An airplane's rider sits until afterDesc ends, then flies off
    kTakingOff,
    // The rider got off, the object leaves at destroyTime
    kLeaving,
    // Removed, it comes back at regenTime
    kGone,
  };
  struct PlacedRow {
    uint8_t spawn_row = 0;
    ObjectId object_id = 0;
    PlacedPhase phase = PlacedPhase::kFree;
    FieldAttackObjClock::time_point deadline;
  };
  struct AirplaneRide {
    uint32_t character_id = 0;
    int32_t vehicle_skill_id = 0;
  };
  struct HarpoonSeal {
    ObjectId mob_id = 0;
    FieldAttackObjClock::time_point ready;
  };

  [[nodiscard]] FieldAttackObj* FindOwnedMutable(uint32_t owner_id,
                                                 int32_t attack_skill_id);
  [[nodiscard]] FieldAttackObj* FindBoardedMutable(uint32_t character_id);
  // Inserts the row's object with no packet. Null when the field is full
  FieldAttackObj* CreatePlaced(uint8_t row,
                               FieldAttackObjClock::time_point now);
  // Clears the boarder, LP 1218 success, then strips the rider's buff
  void Unboard(FieldAttackObj& obj, FieldAttackObjClock::time_point now,
               const UserPool& users);
  void UpdatePlaced(FieldAttackObjClock::time_point now, const UserPool& users);
  void TakeOff(PlacedRow& row, FieldAttackObjClock::time_point now,
               const UserPool& users);
  // The object slots a skill's object may take, none a placed row needs
  [[nodiscard]] size_t SkillObjectRoom() const;
  void Remove(ObjectId id, const UserPool& users);
  void EraseBodies(FieldAttackObjClock::time_point now, uint32_t owner_id);
  [[nodiscard]] bool TakeShipShotBudget(uint32_t owner_id,
                                        FieldAttackObjClock::time_point now);
  // False for a 5220023 shell before four 5221022 shells since the last one
  [[nodiscard]] bool CountBroadsideShell(uint32_t owner_id, int32_t skill_id);

  // The 5221022 shells an owner fired since its last 5220023
  struct BroadsideShellCount {
    uint32_t owner_id = 0;
    int32_t shells = 0;
  };
  // The Hypogram box, orb and push one receiver's client built for a summon
  struct SummonedBodies {
    ObjectId summoned_id = 0;
    uint32_t owner_id = 0;
    uint32_t receiver_id = 0;
    int32_t skill_id = 0;
    // The LP 662 flag: 0 for the owner's bodies, 1 for a newcomer's copy
    uint8_t flag = 0;
    bool orb = false;
    uint32_t orb_serial = 0;
    bool velocity = false;
  };
  // The summon CP 256 requests one sender made in the current window
  struct SummonedBodyWindow {
    uint32_t sender_id = 0;
    FieldAttackObjClock::time_point start;
    uint32_t count = 0;
  };
  struct ShipShotBudget {
    uint32_t owner_id = 0;
    int64_t budget = 0;
    FieldAttackObjClock::time_point refilled;
  };

  // False past kMaxSummonedBodiesPerWindow requests of the sender
  [[nodiscard]] bool CountSummonedBodyRequest(
      uint32_t sender_id, FieldAttackObjClock::time_point now);
  // Drops every entry whose summon left its owner
  void EraseGoneSummonedBodies(const UserPool& users);

  ObjectSlots<FieldAttackObj> objects_;
  // The template's fieldAttackObj rows, a PlacedRow for each anchored one
  std::span<const wz::FieldAttackObjSpawn> placed_spawns_;
  std::vector<PlacedRow> placed_rows_;
  // The riders whose vehicle an airplane's takeoff gave
  std::vector<AirplaneRide> airplane_rides_;
  std::vector<HarpoonSeal> harpoon_seals_;
  std::vector<B2Body> bodies_;
  std::vector<BroadsideShellCount> broadside_shell_counts_;
  std::vector<SummonedBodies> summoned_bodies_;
  std::vector<SummonedBodyWindow> summoned_body_windows_;
  std::vector<ShipShotBudget> ship_shot_budgets_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_FIELD_ATTACK_OBJ_POOL_H_
