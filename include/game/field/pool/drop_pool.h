#ifndef LONEMS_GAME_FIELD_POOL_DROP_POOL_H_
#define LONEMS_GAME_FIELD_POOL_DROP_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/item/item_slot.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class FieldTemplate;
class MobTemplate;
struct StaticFoothold;
}  // namespace lonems::wz

namespace lonems::game::field {

class FootholdIndex;

using DropClock = std::chrono::steady_clock;

// CDropPool::OnDropEnterField 0x6F83A0 first byte, KMST DropType
enum class DropType : uint8_t {
  kDefault = 0,
  kFloating = 1,
  kNo = 2,
};

// OnDropEnterField 0x6F83A0 nEnterType. Only 1 and 2 are pickable (bReal)
enum class DropEnterType : uint8_t {
  kJustShowing = 0,
  kCreate = 1,
  kOnTheFoothold = 2,
  kFadingOut = 3,
};

// DROP +60 nOwnType. Names inferred from KMST DROP and v176 drop owners
enum class DropOwnType : uint8_t {
  kUser = 0,
  kParty = 1,
  kFreeForAll = 2,
  kExplosive = 3,
};

// CDropPool::OnDropLeaveField 0x6F1B60 type, KMST DropLeave_*
enum class DropLeaveType : uint8_t {
  kByTimeOut = 0,
  kByScreenScroll = 1,
  kPickedUpByUser = 2,
  kPickedUpByMob = 3,
  kExplode = 4,
  kPickedUpByPet = 5,
  kPassConvex = 6,
  kSkillPet = 7,
};

// DROP +176 nDropMotionType, KMST EDROPMOTIONTYPE. 1 and 2 flow in nState 1000
enum class DropMotionType : uint32_t {
  kNormal = 0,
  kBonusFlow = 1,
  kBonusThrow = 2,
  kSsfsFlow = 3,
};

// A quest drop is shown to at most a full party of killers
inline constexpr size_t kMaxDropViewers = 6;
// OnDropEnterField 0x6F83A0 starts the arc at a live mob with the source id
inline constexpr uint32_t kNoDropSource = 0;

// One drop on the ground (client DROP)
struct Drop {
  ObjectId id = 0;
  // The item, or nullopt for mesos
  std::optional<item::ItemSlot> item;
  int64_t inventory_sn = 0;
  int32_t meso = 0;
  int32_t period_minutes = 0;
  uint32_t owner_id = 0;
  DropOwnType own_type = DropOwnType::kFreeForAll;
  bool explosive = false;
  // Empty: everyone in the field sees it. Else only these characters
  std::array<uint32_t, kMaxDropViewers> visible_to{};
  uint8_t visible_count = 0;
  // The mob object id or the dropping character id
  uint32_t source_id = 0;
  bool from_mob = false;
  // DROP +152, which TryPickUpDropByPet 0x6F0A10 needs set
  bool pet_may_pick_up = true;
  // False for a drop a skill consumes, which nobody picks up
  bool pickable = true;
  bool share_with_party = false;
  // Sent as kFadingOut, which the client never picks up and removes itself
  bool fading_out = false;
  DropMotionType motion = DropMotionType::kNormal;
  // DROP +180 nDropSpeed, the flow's fall step. 0 keeps the client's default
  int32_t speed = 0;
  // fRand = rand / 100, the flow's sway. 0 drops straight
  int32_t rand = 0;
  // DROP +172 bCollisionPickUp: a touch picks it up, which a flow needs
  bool collision_pickup = false;
  // Where it lands, on a foothold whenever the field has one under it
  int16_t x = 0;
  int16_t y = 0;
  // Where its arc starts: the mob, the reactor or the dropping character
  int16_t start_x = 0;
  int16_t start_y = 0;
  // DROP +80 tCreateTime: the enter time plus the delay, when it shows
  DropClock::time_point created;
  DropClock::time_point expires;

  [[nodiscard]] bool is_money() const { return !item.has_value(); }
  // CDropPool::Update 0x6F5DA0 nState 1000: it never lands or leaves itself
  [[nodiscard]] bool is_flowing() const {
    return motion == DropMotionType::kBonusFlow ||
           motion == DropMotionType::kBonusThrow;
  }
  [[nodiscard]] int32_t item_id() const;
  // The u32 nInfo the client shows: the item id or the meso amount
  [[nodiscard]] int32_t info() const;
  [[nodiscard]] bool IsShown(DropClock::time_point now) const {
    return now >= created;
  }
  [[nodiscard]] bool IsVisibleTo(uint32_t character_id) const;
  [[nodiscard]] bool IsOwnershipOver(DropClock::time_point now) const;
  [[nodiscard]] bool CanPickUp(uint32_t character_id,
                               DropClock::time_point now) const;
  // A skill's drop: the owner's item with the skill as its LP 840 source
  [[nodiscard]] bool IsSkillOwnedBy(uint32_t character_id, int32_t item,
                                    uint32_t source) const;
};

struct DropPoint {
  int16_t x = 0;
  int16_t y = 0;
};

// Where a drop aimed at target_x lands along the floor under its source
[[nodiscard]] DropPoint GetDropEndPointFromFoothold(
    const wz::FieldTemplate& field, const wz::StaticFoothold* start_foothold,
    int32_t source_y, int32_t target_x);
[[nodiscard]] DropPoint GetDropEndPoint(const wz::FieldTemplate& field,
                                        const FootholdIndex& footholds,
                                        int32_t source_x, int32_t source_y,
                                        int32_t target_x);
[[nodiscard]] DropPoint GetDropEndPoint(const wz::FieldTemplate& field,
                                        int32_t source_x, int32_t source_y,
                                        int32_t target_x);
// How long a kill's drops wait: the killing hit, then die1 until it fades
[[nodiscard]] std::chrono::milliseconds GetMobDropDelay(
    const wz::MobTemplate& mob, std::chrono::milliseconds hit_delay);

// A CP 669 request, decoded by the handler
struct DropPickUpRequest {
  uint8_t field_key = 0;
  int32_t update_time = 0;
  int16_t x = 0;
  int16_t y = 0;
  ObjectId drop_id = 0;
  uint32_t crc = 0;
};

// Client CDropPool
class DropPool {
 public:
  // LP 840 kCreate or kFadingOut to every user who may see it
  ObjectId Spawn(Drop drop, DropClock::time_point now, const UserPool& users);
  // Removes the drop and sends LP 842 to everyone who could see it
  void Remove(ObjectId id, DropLeaveType type, uint32_t picker_id,
              const UserPool& users, uint32_t pet_index = 0);
  // LP 842 kExplode with OnDropLeaveField 0x6F1B60's u16 delay
  void Explode(ObjectId id, uint32_t picker_id, std::chrono::milliseconds delay,
               const UserPool& users);
  [[nodiscard]] size_t CountSkillOwned(uint32_t owner_id, int32_t item_id,
                                       uint32_t source_id) const;
  [[nodiscard]] std::optional<ObjectId> FindOldestSkillOwned(
      uint32_t owner_id, int32_t item_id, uint32_t source_id) const;

  [[nodiscard]] const Drop* Find(ObjectId id) const { return drops_.Find(id); }
  [[nodiscard]] std::span<const Drop> drops() const { return drops_.objects(); }
  [[nodiscard]] size_t size() const { return drops_.size(); }

  // LP 840 per visible drop: landed once shown, else kCreate with its delay
  void SendEnterField(const user::User& user, DropClock::time_point now) const;
  // Removes every expired drop with LP 842 kByTimeOut
  void Update(DropClock::time_point now, const UserPool& users);
  // Removes every flowing drop with LP 842 kByTimeOut. How many left
  size_t RemoveFlowing(const UserPool& users);
  [[nodiscard]] size_t CountFlowing() const;

 private:
  ObjectSlots<Drop> drops_;
  DropClock::time_point next_expire_ = DropClock::time_point::max();
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_DROP_POOL_H_
