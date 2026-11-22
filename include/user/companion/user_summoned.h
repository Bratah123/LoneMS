#ifndef LONEMS_USER_COMPANION_USER_SUMMONED_H_
#define LONEMS_USER_COMPANION_USER_SUMMONED_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/field/object_slots.h"
#include "game/skill/skill_handler.h"
#include "game/summoned/summoned.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserSummoned {
 public:
  explicit UserSummoned(User& user);
  UserSummoned(const UserSummoned&) = delete;
  UserSummoned& operator=(const UserSummoned&) = delete;
  UserSummoned(UserSummoned&&) = delete;
  UserSummoned& operator=(UserSummoned&&) = delete;
  ~UserSummoned() = default;

  // nullptr without field or room. Lives until the field's summons change
  const game::summoned::Summoned* CreateSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request);
  const game::summoned::Summoned* CreateSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::skill::SkillUseRequest& request,
      game::summoned::SummonedType type);
  // Sends LP 748, then kSummonedRemoved, for each. False when there was none
  bool RemoveSummoned(int32_t skill_id,
                      game::summoned::SummonedLeaveType leave);
  void RemoveAllSummoned(game::summoned::SummonedLeaveType leave);
  [[nodiscard]] const game::summoned::Summoned* FindSummoned(
      int32_t skill_id) const;
  // What newcomers see. The owner's client switches its own summon
  bool SetSummonedType(int32_t skill_id, game::summoned::SummonedType type);
  // One summon's type and target after an LP 756 stuck it to a mob
  bool StickSummoned(game::field::ObjectId summoned_id,
                     game::summoned::SummonedType type, uint32_t mob_id);
  // The summons a class's LONEMS_SUMMONED_CAST picks, else CreateSummoned
  void CreateCastSummoned(const wz::SkillEntry& skill, int32_t level,
                          const game::skill::SkillUseRequest& request);
  // A summon of the skill at a spot, keeping the user's others of it
  const game::summoned::Summoned* AddSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::summoned::SummonedPosition& position);
  const game::summoned::Summoned* AddSummoned(
      const wz::SkillEntry& skill, int32_t level,
      const game::summoned::SummonedPosition& position,
      game::summoned::SummonedType type,
      const std::optional<game::summoned::SummonedBounds>& bounds =
          std::nullopt);
  // Removes one summon the user owns, with its kSummonedRemoved hooks
  bool RemoveSummonedById(game::field::ObjectId summoned_id,
                          game::summoned::SummonedLeaveType leave);
  // Runs the summon skill's kSummonedRemoved hooks for a summon that left
  void OnSummonedRemoved(const game::summoned::Summoned& summoned,
                         game::summoned::SummonedLeaveType leave);
  // CP 504 on an HP decoy: kSummonedHit hooks, then LP 748 at 0 HP
  void OnSummonedDecoyHit(const game::field::SummonedDecoyHit& hit);
  // The summon skill's kSummonedAssistAttackDone hooks
  void OnSummonedAssistAttackDone(const game::summoned::Summoned& summoned);
  // The summons Field::RemoveUser took out and Field::AddUser puts back
  [[nodiscard]] std::vector<game::summoned::Summoned>& carried_summoned() {
    return carried_summoned_;
  }
  // Drops the carried summons for a migration, which takes none along
  void DropCarriedSummoned(game::summoned::SummonedLeaveType leave);

 private:
  User& user_;
  std::vector<game::summoned::Summoned> carried_summoned_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMPANION_USER_SUMMONED_H_
