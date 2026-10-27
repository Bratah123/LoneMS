#include "game/field/field.h"

#include <cstdint>
#include <span>
#include <utility>

#include "game/character/character_stat.h"
#include "game/field/field_state.h"
#include "game/field/move_path.h"
#include "game/guild/guild_mark.h"
#include "game/mob/mob.h"
#include "net/packets/mob_pool_packet.h"
#include "net/packets/stage_packet.h"
#include "net/packets/user_pool_packet.h"
#include "user/user.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Map.wz portal type 0 is a start point (sp), where CField puts a new user.
constexpr int32_t kStartPointPortalType = 0;
// CMob::OnMove 0xAE8840 flags. Their mapping from CP 641 is not traced yet.
constexpr uint8_t kMobMoveRelayFlags = 0;
// CMob::OnMove 0xAE8840 last u8. Its meaning is not traced yet.
constexpr bool kMobMoveRelayUnknownAfterPath = false;

user::FieldPosition PositionOf(const wz::Portal& portal) {
  return user::FieldPosition{.x = static_cast<int16_t>(portal.x),
                             .y = static_cast<int16_t>(portal.y),
                             .foothold = 0,
                             .move_action = 0};
}

}  // namespace

Field::Field(const wz::FieldTemplate& field_template,
             const FieldChannel& channel, const FieldClock::time_point now)
    : field_template_(&field_template), channel_(&channel), empty_since_(now) {
  npc_pool_.SpawnFromTemplate(field_template);
  mob_pool_.BuildGens(field_template);
}

user::FieldPosition Field::ResolveSpawn(const TransferTarget& target) const {
  if (target.spawn_position) {
    return user::FieldPosition{
        .x = static_cast<int16_t>(target.spawn_position->x),
        .y = static_cast<int16_t>(target.spawn_position->y),
        .foothold = 0,
        .move_action = 0};
  }
  const std::span<const wz::Portal> portals = field_template_->portals();
  for (const wz::Portal& portal : portals) {
    if (std::cmp_equal(portal.sn, target.portal)) {
      return PositionOf(portal);
    }
  }
  for (const wz::Portal& portal : portals) {
    if (portal.type == kStartPointPortalType) {
      return PositionOf(portal);
    }
  }
  return user::FieldPosition{};
}

void Field::AddUser(user::User& user, TransferTarget target,
                    const FieldClock::time_point now) {
  target.field_id = field_id();
  const user::FieldPosition position = ResolveSpawn(target);
  user_pool_.Insert(user);
  user.OnEnterField(*this, static_cast<uint32_t>(field_id()), position);
  character::CharacterStat& stat =
      user.mutable_character_data().mutable_character_stat();
  if (std::cmp_not_equal(stat.pos_map, field_id()) ||
      std::cmp_not_equal(stat.portal, target.portal)) {
    stat.pos_map = static_cast<uint32_t>(field_id());
    stat.portal = target.portal;
    user.MarkDirty();
  }

  user.socket().SendPacket(net::packets::stage::SetField(
      user, channel_->channel_id, *channel_->notifier, stage_state_, target));
  user.set_character_data_sent();

  const guild::GuildMark no_guild;
  for (const user::User* other : user_pool_.users()) {
    if (other != &user) {
      user.socket().SendPacket(
          net::packets::user_pool::UserEnterField(*other, no_guild));
    }
  }
  npc_pool_.SendEnterField(user);
  mob_pool_.SendEnterField(user);
  user_pool_.Broadcast(net::packets::user_pool::UserEnterField(user, no_guild),
                       &user);

  const bool first_user = user_pool_.users().size() == 1;
  npc_pool_.OnUserEnter(user);
  mob_pool_.OnUserEnter(user);
  if (first_user) {
    mob_pool_.SpawnInitial(now, user_pool_);
  }
}

void Field::RemoveUser(user::User& user, const FieldClock::time_point now) {
  if (user.conversation() && channel_->script_engine != nullptr) {
    channel_->script_engine->Cancel(*user.conversation());
  }
  user.clear_conversation();
  mob_pool_.OnUserLeave(user, user_pool_);
  npc_pool_.OnUserLeave(user, user_pool_);
  user_pool_.Broadcast(
      net::packets::user_pool::UserLeaveField(user.character_id()), &user);
  user_pool_.Erase(user);
  user.OnLeaveField();
  if (user_pool_.empty()) {
    empty_since_ = now;
  }
}

void Field::Update(const FieldClock::time_point now) {
  mob_pool_.Update(now, user_pool_);
}

void Field::OnUserMove(user::User& user,
                       const std::span<const uint8_t> raw_path,
                       const MovePath& path) {
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    user.OnMove(user::FieldPosition{.x = last->x,
                                    .y = last->y,
                                    .foothold = last->fh,
                                    .move_action = last->move_action});
  }
  user_pool_.Broadcast(
      net::packets::user_pool::UserMove(user.character_id(), raw_path), &user);
}

void Field::OnMobMove(const user::User& controller,
                      const MobMoveRequest& request,
                      const bool next_attack_possible) {
  mob::Mob* mob = mob_pool_.Find(request.object_id);
  if (mob == nullptr || mob->controller() != controller.character_id() ||
      request.path == nullptr) {
    return;
  }
  controller.socket().SendPacket(net::packets::mob_pool::MobCtrlAck(
      *mob,
      net::packets::mob_pool::MobCtrlAckInfo{
          .ctrl_sn = request.ctrl_sn,
          .next_attack_possible = next_attack_possible,
          .skill_command = net::packets::mob_pool::kNoMobSkillCommand,
          .skill_level = net::packets::mob_pool::kNoMobSkillLevel,
          .forced_attack_index = net::packets::mob_pool::kNoForcedAttack}));
  if (const MovePathElem* last = request.path->LastPositioned();
      last != nullptr) {
    mob->OnMove(last->x, last->y, last->move_action,
                static_cast<int16_t>(last->fh));
  }
  user_pool_.Broadcast(
      net::packets::mob_pool::MobMove(
          request.object_id,
          net::packets::mob_pool::MobMoveInfo{
              .flags = kMobMoveRelayFlags,
              .action = request.action,
              .target_info = request.target_info,
              .multi_target = request.multi_target,
              .rand_times = request.rand_times,
              .unknown_after_path = kMobMoveRelayUnknownAfterPath},
          *request.path),
      &controller);
}

}  // namespace lonems::game::field
