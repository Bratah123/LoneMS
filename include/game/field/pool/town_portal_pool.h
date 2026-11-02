#ifndef LONEMS_GAME_FIELD_POOL_TOWN_PORTAL_POOL_H_
#define LONEMS_GAME_FIELD_POOL_TOWN_PORTAL_POOL_H_

#include <chrono>
#include <cstdint>
#include <vector>

#include "game/field/field_state.h"
#include "game/field/pool/user_pool.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

using TownPortalClock = std::chrono::steady_clock;

// OnTownPortalCreated 0xD97000 u8: 0 plays cDoor once, else loops mDoor
enum class TownPortalState : uint8_t {
  kCreated = 0,
  kStanding = 1,
};

// OnTownPortalRemoved 0xD96750 u8: 0 fades over 1000 ms, else at once
enum class TownPortalRemoveType : uint8_t {
  kFade = 0,
  kInstant = 1,
};

// One field door, at most one per owner (CTownPortalPool's ZMap key)
struct TownPortal {
  uint32_t owner_id = 0;
  int32_t skill_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  TownPortalClock::time_point expires;
};

// The owner's door wherever the owner goes, which a town side CP 343 reads
struct TownPortalRecord {
  FieldKey field;
  int32_t town_id = 0;
  TownPortal portal;
};

// CP 343 u8 (TryEnterTownPortal 0xD95F10 / CField 0x7900E0)
enum class TownPortalEnterMode : uint8_t {
  kFieldDoor = 0,
  kTownDoor = 1,
};

// Client CTownPortalPool
class TownPortalPool {
 public:
  // Replaces the owner's door: LP 850 at once for the old, LP 849 created
  void Create(const TownPortal& portal, const UserPool& users);
  // LP 850. False when the owner had no door here
  bool Remove(uint32_t owner_id, TownPortalRemoveType remove,
              const UserPool& users);

  [[nodiscard]] const TownPortal* Find(uint32_t owner_id) const;
  [[nodiscard]] bool empty() const { return portals_.empty(); }

  // LP 849 standing per door to a user entering
  void SendEnterField(const user::User& user) const;
  // Fades out every door past its time
  void Update(TownPortalClock::time_point now, const UserPool& users);

 private:
  std::vector<TownPortal> portals_;
};

// CTownPortalPool::TryEnterTownPortal 0xD95F10: x +-20, y +-50 of the door
[[nodiscard]] bool IsInTownPortalRect(int32_t door_x, int32_t door_y,
                                      FieldPoint point, int32_t slack);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_TOWN_PORTAL_POOL_H_
