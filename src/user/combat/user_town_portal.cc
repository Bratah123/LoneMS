#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <optional>
#include <string_view>

#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/open_gate_pool.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/summoned/summoned_handler.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/town_portal_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_familiars.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::user {

namespace {

using net::packets::wvs_context::ExclRequestAnswer;

}  // namespace

world::party::TownPortal UserSkills::TownPortalData() const {
  if (!town_portal_) {
    return {};
  }
  return world::party::TownPortal{
      .town_id = static_cast<uint32_t>(town_portal_->town_id),
      .field_id = static_cast<uint32_t>(town_portal_->field.field_id),
      .skill_id = town_portal_->portal.skill_id,
      .x = town_portal_->portal.x,
      .y = town_portal_->portal.y};
}

void UserSkills::PublishTownPortal() const {
  // CField::OnTownPortalChanged 0x791800 picks the door art from LP 107 first
  user_.socket().SendPacket(
      net::packets::wvs_context::TownPortal(TownPortalData()));
  if (user_.party().mutable_party_members().party_id != 0 &&
      user_.world_notifier() != nullptr) {
    user_.world_notifier()->OnTownPortalChanged(user_, TownPortalData());
  }
}

void UserSkills::OpenTownPortal(
    const int32_t skill_id, const int32_t town_id,
    const game::field::FieldPoint point,
    const std::chrono::steady_clock::duration life) {
  if (user_.field() == nullptr) {
    return;
  }
  CloseTownPortal(game::field::TownPortalRemoveType::kInstant);
  const game::field::TownPortal portal{
      .owner_id = user_.character_id(),
      .skill_id = skill_id,
      .x = static_cast<int16_t>(point.x),
      .y = static_cast<int16_t>(point.y),
      .expires = std::chrono::steady_clock::now() + life};
  user_.field()->town_portal_pool().Create(portal, user_.field()->user_pool());
  town_portal_ = game::field::TownPortalRecord{
      .field = user_.field()->key(), .town_id = town_id, .portal = portal};
  PublishTownPortal();
}

void UserSkills::CloseTownPortal(
    const game::field::TownPortalRemoveType remove) {
  if (!town_portal_) {
    return;
  }
  const game::field::FieldKey door_field = town_portal_->field;
  town_portal_.reset();
  if (user_.field() != nullptr && user_.field()->key() == door_field) {
    user_.field()->town_portal_pool().Remove(user_.character_id(), remove,
                                             user_.field()->user_pool());
  } else if (user_.world_notifier() != nullptr) {
    user_.world_notifier()->OnTownPortalRemoved(user_, door_field, remove);
  }
  PublishTownPortal();
}

void UserSkills::ShowSkillMoveEffect(const int32_t skill_id) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill == nullptr || !skill->has_move_effect() ||
      user_.field() == nullptr) {
    return;
  }
  user_.field()->user_pool().Broadcast(
      net::packets::user::UserEffectRemoteSkillMoveEffect(
          user_.character_id(), skill_id, user_.character_id()),
      &user_);
}

namespace {

// Map.wz portal type 6 (tp): the town points CField::GetTownPortalPos reads
constexpr int32_t kTownPortalPointType = 6;

// GetTownPortalPos 0x783BF0: point slot, else the first, else none
std::optional<game::field::FieldPoint> FindTownPortalPoint(
    const wz::FieldTemplate& town, const size_t slot) {
  std::optional<game::field::FieldPoint> first;
  size_t index = 0;
  for (const wz::Portal& portal : town.portals()) {
    if (portal.type != kTownPortalPointType) {
      continue;
    }
    const game::field::FieldPoint point{.x = portal.x, .y = portal.y};
    if (index++ == slot) {
      return point;
    }
    if (!first) {
      first = point;
    }
  }
  return first;
}

}  // namespace

std::optional<game::field::TransferTarget> UserSkills::OnEnterTownPortalRequest(
    const uint32_t owner_id, const game::field::TownPortalEnterMode mode,
    const std::optional<game::field::TownPortalRecord>& owner_portal) {
  const auto answer = [this] {
    user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user_.character_data(), 0, ExclRequestAnswer()));
  };
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} door of {} refused: {}", user_.character_id(),
                  owner_id, reason);
    answer();
    return std::nullopt;
  };
  if (user_.field() == nullptr || user_.dead()) {
    return refuse("not alive in a field");
  }
  if (!owner_portal) {
    return refuse("the owner has no door on this channel");
  }
  const std::optional<size_t> slot =
      user_.party().mutable_party_members().FindSlot(owner_id);
  if (owner_id != user_.character_id() && !slot) {
    return refuse("the owner is not in the party");
  }
  const game::field::FieldPoint position{.x = user_.position().x,
                                         .y = user_.position().y};
  game::field::TransferTarget target;
  if (mode == game::field::TownPortalEnterMode::kFieldDoor) {
    const game::field::TownPortal* door =
        user_.field()->town_portal_pool().Find(owner_id);
    if (user_.field()->key() != owner_portal->field || door == nullptr) {
      return refuse("no door of the owner in this field");
    }
    if (!game::field::IsInTownPortalRect(
            door->x, door->y, position,
            game::constants::kTownPortalEnterSlack)) {
      return refuse("away from the door");
    }
    const wz::FieldTemplate* town =
        wz::FieldInfo::Get().GetField(owner_portal->town_id);
    if (town == nullptr) {
      return refuse("the door's town is not in Map.wz");
    }
    target.field_id = owner_portal->town_id;
    target.spawn_position = FindTownPortalPoint(*town, slot.value_or(0));
  } else {
    const std::optional<game::field::FieldPoint> point =
        FindTownPortalPoint(user_.field()->field_template(), slot.value_or(0));
    if (user_.field()->field_id() != owner_portal->town_id ||
        user_.field()->instance() != nullptr || !point) {
      return refuse("not the door's town");
    }
    if (!game::field::IsInTownPortalRect(
            point->x, point->y, position,
            game::constants::kTownPortalEnterSlack)) {
      return refuse("away from the town door");
    }
    target.field_id = owner_portal->field.field_id;
    target.instance = owner_portal->field.instance;
    target.spawn_position = game::field::FieldPoint{
        .x = owner_portal->portal.x, .y = owner_portal->portal.y};
  }
  answer();
  return target;
}

void UserSkills::OnEnterOpenGateRequest(const uint32_t owner_id,
                                        const game::field::FieldPoint gate,
                                        const game::field::OpenGateSlot from) {
  const auto answer = [this] {
    user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user_.character_data(), 0, ExclRequestAnswer()));
  };
  if (user_.field() == nullptr || user_.dead()) {
    util::LogWarn("[User] {} gate of {} refused: not alive in a field",
                  user_.character_id(), owner_id);
    answer();
    return;
  }
  const std::expected<game::field::FieldPoint, std::string_view> destination =
      user_.field()->open_gate_pool().FindDestination(
          game::field::OpenGateEntry{
              .character_id = user_.character_id(),
              .party_id = user_.party().mutable_party_members().party_id,
              .owner_id = owner_id,
              .gate = gate,
              .from = from,
              .position = {.x = user_.position().x, .y = user_.position().y}});
  if (!destination) {
    util::LogWarn("[User] {} gate of {} refused: {}", user_.character_id(),
                  owner_id, destination.error());
    answer();
    return;
  }
  user_.OnMove(FieldPosition{.x = static_cast<int16_t>(destination->x),
                             .y = static_cast<int16_t>(destination->y),
                             .foothold = 0,
                             .move_action = user_.position().move_action});
  answer();
}

}  // namespace lonems::user
