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

namespace lonems::game::field {

using DropClock = std::chrono::steady_clock;

// CDropPool::OnDropEnterField 0x6F83A0 first byte, KMST DropType
enum class DropType : uint8_t {
  kDefault = 0,
  kFloating = 1,
  kNo = 2,
};

// CDropPool::OnDropEnterField 0x6F83A0 nEnterType, KMST DropEnter_*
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

// A quest drop is shown to at most a full party of killers
inline constexpr size_t kMaxDropViewers = 6;

// One drop on the ground (client DROP)
struct Drop {
  ObjectId id = 0;
  // The item, or nullopt for mesos
  std::optional<item::ItemSlot> item;
  int32_t meso = 0;
  int32_t period_minutes = 0;
  uint32_t owner_id = 0;
  DropOwnType own_type = DropOwnType::kFreeForAll;
  // Empty: everyone in the field sees it. Else only these characters
  std::array<uint32_t, kMaxDropViewers> visible_to{};
  uint8_t visible_count = 0;
  // The mob object id or the dropping character id
  uint32_t source_id = 0;
  // Nonzero for a character's drop: its pickup is an ownership move
  uint32_t dropper_character_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  int16_t start_x = 0;
  int16_t start_y = 0;
  DropClock::time_point created;
  DropClock::time_point expires;

  [[nodiscard]] bool is_money() const { return !item.has_value(); }
  [[nodiscard]] int32_t item_id() const;
  // The u32 nInfo the client shows: the item id or the meso amount
  [[nodiscard]] int32_t info() const;
  [[nodiscard]] bool IsVisibleTo(uint32_t character_id) const;
  [[nodiscard]] bool IsOwnershipOver(DropClock::time_point now) const;
  [[nodiscard]] bool CanPickUp(uint32_t character_id,
                               DropClock::time_point now) const;
};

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
  // Sends LP 840 kCreate to every user who may see it
  ObjectId Spawn(Drop drop, std::chrono::milliseconds delay,
                 const UserPool& users);
  // Removes the drop and sends LP 842 to everyone who could see it
  void Remove(ObjectId id, DropLeaveType type, uint32_t picker_id,
              const UserPool& users);

  [[nodiscard]] const Drop* Find(ObjectId id) const { return drops_.Find(id); }
  [[nodiscard]] std::span<const Drop> drops() const { return drops_.objects(); }
  [[nodiscard]] size_t size() const { return drops_.size(); }

  // LP 840 kJustShowing for every drop the user may see
  void SendEnterField(const user::User& user) const;
  // Removes every expired drop with LP 842 kByTimeOut
  void Update(DropClock::time_point now, const UserPool& users);

 private:
  ObjectSlots<Drop> drops_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_DROP_POOL_H_
