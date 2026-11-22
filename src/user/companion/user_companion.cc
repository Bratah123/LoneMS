#include "user/companion/user_companion.h"

#include <chrono>
#include <optional>

#include "game/companion/companion.h"
#include "game/constants/companion/companion_constants.h"
#include "game/constants/job/evan_constants.h"
#include "game/constants/job/kanna_constants.h"
#include "game/field/field.h"
#include "net/client_socket.h"
#include "net/packets/fox_man/fox_man_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "user/combat/user_combat.h"
#include "user/user.h"

namespace lonems::user {

void UserCompanion::PlaceCompanion(const int32_t npc_template_id) {
  companion_ = game::companion::Companion{
      .x = user_.position().x,
      .y = user_.position().y,
      .foothold = user_.position().foothold,
      .move_action =
          static_cast<uint8_t>(game::constants::kCompanionStandAction |
                               (user_.mutable_position().move_action & 1)),
      .npc_template_id = npc_template_id};
}

void UserCompanion::MoveCompanion(const int16_t x, const int16_t y,
                                  const uint16_t foothold,
                                  const uint8_t move_action) {
  if (!companion_) {
    return;
  }
  companion_->x = x;
  companion_->y = y;
  companion_->foothold = foothold;
  companion_->move_action = move_action;
}

bool UserCompanion::HasCompanionNpc(const int32_t npc_template_id) const {
  return npc_template_id != 0 &&
         ((companion_ && companion_->npc_template_id == npc_template_id) ||
          (skill_pet_ && skill_pet_->npc_template_id == npc_template_id));
}

void UserCompanion::RemoveCompanion() { companion_.reset(); }

void UserCompanion::OnFoxManActionSetUseRequest(
    const std::optional<game::skill::SkillEventData::FoxManActionSet>&
        request) {
  if (request) {
    game::skill::SkillEventData event;
    event.fox_man_action_set = *request;
    game::skill::RunSkillEvents(
        user_, game::skill::SkillEvent::kFoxManActionSet, event);
  }
  user_.socket().SendPacket(
      net::packets::fox_man::FoxManExclResult(user_.character_id()));
}

void UserCompanion::PlaceSkillPet(const uint32_t key, const int32_t template_id,
                                  const game::skill_pet::SkillPetState state,
                                  const int32_t npc_template_id) {
  skill_pet_ = game::skill_pet::SkillPet{
      .key = key,
      .template_id = template_id,
      .state = state,
      .x = user_.position().x,
      .y = user_.position().y,
      .move_action =
          static_cast<uint8_t>(game::constants::kCompanionStandAction |
                               (user_.mutable_position().move_action & 1)),
      .foothold = static_cast<int16_t>(user_.mutable_position().foothold),
      .last_action_at = {},
      .npc_template_id = npc_template_id};
}

bool UserCompanion::SetSkillPetState(
    const game::skill_pet::SkillPetState state) {
  if (!skill_pet_ || skill_pet_->state == state) {
    return false;
  }
  skill_pet_->state = state;
  return true;
}

void UserCompanion::MoveSkillPet(const int16_t x, const int16_t y,
                                 const int16_t foothold,
                                 const uint8_t move_action) {
  if (!skill_pet_) {
    return;
  }
  skill_pet_->x = x;
  skill_pet_->y = y;
  skill_pet_->foothold = foothold;
  skill_pet_->move_action = move_action;
}

bool UserCompanion::TakeSkillPetAction(
    const std::chrono::steady_clock::time_point now) {
  if (!skill_pet_ || now - skill_pet_->last_action_at <
                         game::constants::kSkillPetActionInterval) {
    return false;
  }
  skill_pet_->last_action_at = now;
  return true;
}

void UserCompanion::OnDragonGlide(const game::constants::DragonGlideMode mode,
                                  const int32_t vehicle_id) {
  user_.mutable_remote_state().evan_dragon_glide_riding =
      mode == game::constants::DragonGlideMode::kStart ? vehicle_id : 0;
  if (user_.field() != nullptr &&
      user_.combat().TakeRemoteRelay(std::chrono::steady_clock::now(), true)) {
    user_.field()->user_pool().Broadcast(
        net::packets::user_remote::UserDragonGlide(user_.character_id(), mode,
                                                   vehicle_id),
        &user_);
  }
}

void UserCompanion::OnEnterField() {
  // The new CUser has no dragon until its class sends one
  companion_.reset();
  // Its CSkillPet ZMap is empty until LP 526
  skill_pet_.reset();
}

UserCompanion::UserCompanion(User& user) : user_(user) {}

}  // namespace lonems::user
