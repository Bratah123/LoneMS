#ifndef LONEMS_USER_COMPANION_USER_COMPANION_H_
#define LONEMS_USER_COMPANION_USER_COMPANION_H_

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

#include "game/companion/companion.h"
#include "game/constants/job/evan_constants.h"
#include "game/skill/skill_event.h"
#include "game/skill_pet/skill_pet.h"
#include "user/user.h"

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

class UserCompanion {
 public:
  explicit UserCompanion(User& user);
  UserCompanion(const UserCompanion&) = delete;
  UserCompanion& operator=(const UserCompanion&) = delete;
  UserCompanion(UserCompanion&&) = delete;
  UserCompanion& operator=(UserCompanion&&) = delete;
  ~UserCompanion() = default;

  // The per-job object others see next to the user (CUser+0x8DAC dragon)
  [[nodiscard]] const std::optional<game::companion::Companion>& placed()
      const {
    return companion_;
  }
  // At the user, standing with the user's facing. Its class places it
  void PlaceCompanion(int32_t npc_template_id);
  void MoveCompanion(int16_t x, int16_t y, uint16_t foothold,
                     uint8_t move_action);
  // Whether the companion or the skill pet stands for this NPC
  [[nodiscard]] bool HasCompanionNpc(int32_t npc_template_id) const;
  // CP 513 accepted: the vehicle newcomers see and LP 559 to the others
  void OnDragonGlide(game::constants::DragonGlideMode mode, int32_t vehicle_id);
  // Its class takes the object away, the FoxMan when its stat ended
  void RemoveCompanion();
  // The kFoxManActionSet hooks, then LP 509. nullopt: malformed
  void OnFoxManActionSetUseRequest(
      const std::optional<game::skill::SkillEventData::FoxManActionSet>&
          request);

  // The CSkillPet ZMap OnSkillPetPacket 0x1418790 reads, one per user
  [[nodiscard]] const std::optional<game::skill_pet::SkillPet>& skill_pet()
      const {
    return skill_pet_;
  }
  // At the user, standing with the user's facing. Its class places it
  void PlaceSkillPet(uint32_t key, int32_t template_id,
                     game::skill_pet::SkillPetState state,
                     int32_t npc_template_id);
  // False without a skill pet or when it already has the state
  [[nodiscard]] bool SetSkillPetState(game::skill_pet::SkillPetState state);
  void MoveSkillPet(int16_t x, int16_t y, int16_t foothold,
                    uint8_t move_action);
  // False within kSkillPetActionInterval of the last relayed CP 496
  [[nodiscard]] bool TakeSkillPetAction(
      std::chrono::steady_clock::time_point now);
  // The plain resets of User::OnEnterField, for the new CUserLocal
  void OnEnterField();

 private:
  User& user_;
  std::optional<game::companion::Companion> companion_;
  std::optional<game::skill_pet::SkillPet> skill_pet_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMPANION_USER_COMPANION_H_
