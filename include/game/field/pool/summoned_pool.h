#ifndef LONEMS_GAME_FIELD_POOL_SUMMONED_POOL_H_
#define LONEMS_GAME_FIELD_POOL_SUMMONED_POOL_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "game/constants/skill/summoned_constants.h"
#include "game/field/move_path.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/summoned/summoned.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::field {

class Field;

// RemoveOwned removes every skill's summons for this skill id
inline constexpr int32_t kAllSummonedSkills = 0;

// A summon that left, so its owner's skill code can follow
struct RemovedSummoned {
  summoned::Summoned summoned;
  summoned::SummonedLeaveType leave = summoned::SummonedLeaveType::kDefault;
};

// Every summon one owner can have out at once
using RemovedSummonedList =
    std::array<RemovedSummoned, constants::kMaxSummonedPerUser>;

// What one CP 504 did to a summon with HP, for its owner's skill code
struct SummonedDecoyHit {
  ObjectId summoned_id = 0;
  int32_t skill_id = 0;
  // The mob CP 504 names, 0 when it names none
  uint32_t mob_id = 0;
  int32_t taken = 0;
  bool dead = false;
};

// Client CSummonedPool
class SummonedPool {
 public:
  void SetDonorClone(user::User& owner, bool active);
  // LP 747 to the field, nullptr when the owner has the most summons out.
  // The pointer lives until the next change to the pool
  const summoned::Summoned* Create(
      const Field& field, user::User& owner, const wz::SkillEntry& skill,
      uint8_t skill_level, const summoned::SummonedPosition& position,
      summoned::SummonedType type, summoned::SummonedClock::time_point now,
      const std::optional<summoned::SummonedBounds>& bounds = std::nullopt,
      const std::optional<summoned::SummonedShowMob>& show_mob = std::nullopt);
  // Puts a summon its owner carried from another field back, with LP 747
  void Reregister(summoned::Summoned summoned, const user::User& owner,
                  const UserPool& users);
  // The rest and expired ones go to UserSummoned::OnSummonedRemoved silently
  void ReregisterCarried(user::User& owner, const UserPool& users,
                         summoned::SummonedClock::time_point now);
  // LP 748 to the field for each. Returns how many it put in removed
  size_t RemoveOwned(uint32_t owner_id, int32_t skill_id,
                     summoned::SummonedLeaveType leave, const UserPool& users,
                     std::span<RemovedSummoned> removed);
  // LP 748 for one summon of the owner, nullopt when it is not the owner's
  std::optional<RemovedSummoned> RemoveOwnedById(
      uint32_t owner_id, ObjectId summoned_id,
      summoned::SummonedLeaveType leave, const UserPool& users);
  // Takes the owner's summons out as the owner leaves, LP 748 to the rest
  void TakeOwned(uint32_t owner_id, const UserPool& users,
                 std::vector<summoned::Summoned>& out);

  [[nodiscard]] summoned::Summoned* Find(ObjectId id) {
    next_expire_ = summoned::SummonedClock::time_point{};
    return summoned_.Find(id);
  }
  [[nodiscard]] const summoned::Summoned* Find(ObjectId id) const {
    return summoned_.Find(id);
  }
  [[nodiscard]] const summoned::Summoned* FindOwned(uint32_t owner_id,
                                                    int32_t skill_id) const;
  [[nodiscard]] summoned::Summoned* FindOwned(uint32_t owner_id,
                                              int32_t skill_id);
  // The owner's summons of the skill, or of every skill for kAllSummonedSkills
  [[nodiscard]] size_t CountOwned(uint32_t owner_id, int32_t skill_id) const;
  [[nodiscard]] std::span<const summoned::Summoned> summoned() const {
    return summoned_.objects();
  }
  [[nodiscard]] bool empty() const { return summoned_.empty(); }
  [[nodiscard]] bool NeedsUpdate(
      summoned::SummonedClock::time_point now) const {
    return !summoned_.empty() && now >= next_expire_;
  }

  // LP 747 kDefault for every summon already in the field
  void SendEnterField(const user::User& user, const UserPool& users) const;
  // Removes expired summons with LP 748 kUpdate, at most removed.size()
  [[nodiscard]] size_t Update(summoned::SummonedClock::time_point now,
                              const UserPool& users,
                              std::span<RemovedSummoned> removed);

  // CP 502: the owner's path, relayed as LP 749
  void OnMove(const user::User& owner, ObjectId id,
              std::span<const uint8_t> raw_path, const MovePath& path,
              const UserPool& users);
  // CP 503: relayed as LP 750 and dealt. It fills in an own attack's skill
  void OnAttack(Field& field, user::User& owner,
                summoned::SummonedAttackRequest& request,
                summoned::SummonedClock::time_point now);
  // CP 504: relayed as LP 760 with relay_damage. An HP decoy shows LP 755
  [[nodiscard]] std::optional<SummonedDecoyHit> OnHit(
      const Field& field, const user::User& owner,
      const summoned::SummonedHitRequest& hit, int32_t relay_damage);
  // CP 505 from the owner, or a party member for a party skill, then LP 753
  void OnSkill(const Field& field, user::User& requester,
               const summoned::SummonedSkillRequest& request,
               summoned::SummonedClock::time_point now);
  // CP 508: relayed as LP 758
  void OnAction(const user::User& owner,
                const summoned::SummonedActionRequest& request,
                const UserPool& users);

 private:
  ObjectSlots<summoned::Summoned> summoned_;
  summoned::SummonedClock::time_point next_expire_ =
      summoned::SummonedClock::time_point::max();
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_SUMMONED_POOL_H_
