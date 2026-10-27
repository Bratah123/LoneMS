#include "game/field/field.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_stat.h"
#include "game/constants/reward_constants.h"
#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/move_path.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/quick_move.h"
#include "game/guild/guild_mark.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mob/mob.h"
#include "game/npc/npc.h"
#include "game/quest/quest_demand.h"
#include "game/reward/reward.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/stage/stage_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "server/server_config.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Map.wz portal type 0 is a start point (sp), where CField puts a new user
constexpr int32_t kStartPointPortalType = 0;
constexpr int64_t kMillisPerMinute = 60'000;
// CMob::OnMove 0xAE8840 flags. Their mapping from CP 641 is not traced yet
constexpr uint8_t kMobMoveRelayFlags = 0;
// CMob::OnMove 0xAE8840 last u8. Its meaning is not traced yet
constexpr bool kMobMoveRelayUnknownAfterPath = false;

user::FieldPosition PositionOf(const wz::Portal& portal) {
  return user::FieldPosition{.x = static_cast<int16_t>(portal.x),
                             .y = static_cast<int16_t>(portal.y),
                             .foothold = 0,
                             .move_action = 0};
}

// CPortalList::FindPortal (KMST 0xE52ED0) takes y within 50 of the portal
constexpr int32_t kPortalRangeY = 50;
// The widest x range HandleUpKeyDown 0x14DA37A passes to FindPortal
constexpr int32_t kPortalRangeX = 200;
// CUserLocal::CheckPortal_Collision 0x14D9D40: a portal tm of this leads
// nowhere
constexpr int32_t kNoTargetField = 999999999;

bool IsNearPortal(const int32_t x, const int32_t y, const wz::Portal& portal) {
  return std::abs(x - portal.x) <= kPortalRangeX &&
         std::abs(y - portal.y) <= kPortalRangeY;
}

}  // namespace

Field::Field(const wz::FieldTemplate& field_template,
             const FieldChannel& channel, const FieldClock::time_point now)
    : field_template_(&field_template), channel_(&channel), empty_since_(now) {
  npc_pool_.Spawn(field_template, field_data());
  mob_pool_.BuildGens(field_template);
}

const FieldData* Field::field_data() const {
  return channel_->field_data != nullptr
             ? channel_->field_data->GetField(field_id())
             : nullptr;
}

NpcReloadCount Field::ReloadFieldData() {
  return npc_pool_.Reload(*field_template_, field_data(), user_pool_);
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

int32_t Field::NearestStartPoint(const user::FieldPosition& position,
                                 const int32_t fallback) const {
  int32_t nearest = fallback;
  int64_t nearest_distance = std::numeric_limits<int64_t>::max();
  for (const wz::Portal& portal : field_template_->portals()) {
    if (portal.type != kStartPointPortalType) {
      continue;
    }
    const int64_t dx = int64_t{portal.x} - position.x;
    const int64_t dy = int64_t{portal.y} - position.y;
    const int64_t distance = (dx * dx) + (dy * dy);
    if (distance < nearest_distance) {
      nearest_distance = distance;
      nearest = portal.sn;
    }
  }
  return nearest;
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
  user.socket().SendPacket(net::packets::field::SetQuickMoveInfo(
      QuickMoveInfosFor(*field_template_, util::NowUnixMillis())));
  mob_pool_.SendEnterField(user);
  drop_pool_.SendEnterField(user);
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
  // The pool drops the pointer first, so a throw below never leaves it behind
  user_pool_.Erase(user);
  if (user_pool_.empty()) {
    empty_since_ = now;
  }
  const std::optional<script::ConversationHandle> conversation =
      user.conversation();
  user.clear_conversation();
  user.OnLeaveField();
  if (conversation && channel_->script_engine != nullptr) {
    channel_->script_engine->Cancel(*conversation);
  }
  mob_pool_.OnUserLeave(user, user_pool_);
  npc_pool_.OnUserLeave(user, user_pool_);
  user_pool_.Broadcast(
      net::packets::user_pool::UserLeaveField(user.character_id()));
}

const npc::Npc* Field::SpawnQuickMoveNpc(const user::User& user,
                                         const int32_t template_id) {
  if (npc_pool_.FindOwned(template_id, user.character_id()) != nullptr) {
    return nullptr;
  }
  const npc::Npc& npc = npc_pool_.SpawnForOwner(template_id, user.position(),
                                                user.character_id());
  user.socket().SendPacket(
      net::packets::npc_pool::NpcEnterFieldForQuickMove(npc));
  return &npc;
}

void Field::Update(const FieldClock::time_point now) {
  mob_pool_.Update(now, user_pool_);
  drop_pool_.Update(now, user_pool_);
}

void Field::OnMobDead(const mob::Mob& mob,
                      const std::span<const uint32_t> killers,
                      const FieldClock::time_point now) {
  for (const uint32_t killer : killers) {
    if (user::User* user = user_pool_.Find(killer); user != nullptr) {
      user->OnMobKilled(mob.template_id(), 1);
    }
  }
  static_cast<void>(DropRewards(mob.mob_template(), mob.x(), mob.y(),
                                mob.object_id(), killers, now));
}

size_t Field::DropRewards(const wz::MobTemplate& mob, const int16_t x,
                          const int16_t y, const uint32_t source_id,
                          const std::span<const uint32_t> killers,
                          const FieldClock::time_point now) {
  const std::shared_ptr<const reward::RewardInfo> rewards = channel_->rewards;
  if (rewards == nullptr || channel_->rng == nullptr) {
    return 0;
  }
  util::Rng& rng = *channel_->rng;
  std::array<uint16_t, constants::kMaxRewardsPerKill> quests{};
  size_t quest_count = 0;
  const auto add_quest = [&](const uint16_t quest_id) {
    if (quest_id == 0 || quest_count == quests.size() ||
        std::ranges::contains(std::span(quests).first(quest_count), quest_id)) {
      return;
    }
    for (const uint32_t killer : killers) {
      if (const user::User* user = user_pool_.Find(killer); user != nullptr &&
                                                            quest::GetQuestState(user->character_data(), quest_id) ==
                                                            quest::QuestState::kPerform) {
        quests[quest_count++] = quest_id;
        return;
      }
    }
  };
  if (const reward::MobReward* table = rewards->GetMob(mob.template_id())) {
    for (const reward::RewardEntry& entry : rewards->entries(*table)) {
      add_quest(entry.quest_id);
    }
  }
  for (const reward::GlobalReward& global : rewards->globals()) {
    add_quest(global.entry.quest_id);
  }

  reward::RewardRollList rolls;
  reward::Roll(*rewards, mob,
               reward::RewardRates{.drop_rate = server::kDropRate,
                                   .meso_rate = server::kMesoRate},
               std::span(quests).first(quest_count), rng, rolls);
  const uint32_t owner = killers.empty() ? 0 : killers.front();
  const int64_t now_millis = util::NowUnixMillis();
  const auto count = static_cast<int32_t>(rolls.size);
  size_t dropped = 0;
  for (int32_t i = 0; i < count; ++i) {
    const reward::RewardRoll& roll = rolls.rolls[i];
    Drop drop;
    if (roll.item_id != 0) {
      std::expected<item::ItemSlot, item::ItemCreateError> created =
          item::CreateItem(
              item::ItemGrant{.item_id = roll.item_id,
                              .count = roll.count,
                              .source = item::ItemSource::kMobDrop,
                              .period_millis = 0,
                              .variance = item::ItemVariance::kNormal},
              now_millis, rng);
      if (!created) {
        util::LogError("[Field {}] Mob {} reward {} x{} not created: {}",
                       field_id(), mob.template_id(), roll.item_id, roll.count,
                       item::ItemCreateErrorName(created.error()));
        continue;
      }
      drop.item = std::move(*created);
      drop.period_minutes = roll.period_minutes;
    } else {
      drop.meso = roll.meso;
    }
    drop.owner_id = owner;
    drop.own_type = owner != 0 ? DropOwnType::kUser : DropOwnType::kFreeForAll;
    if (roll.quest_id != 0) {
      for (const uint32_t killer : killers) {
        const user::User* user = user_pool_.Find(killer);
        if (user != nullptr && drop.visible_count < kMaxDropViewers &&
            quest::GetQuestState(user->character_data(), roll.quest_id) ==
                quest::QuestState::kPerform) {
          drop.visible_to[drop.visible_count++] = killer;
        }
      }
    }
    drop.source_id = source_id;
    drop.x = static_cast<int16_t>(
        x + ((2 * i - (count - 1)) * constants::kDropSpacing / 2));
    drop.y = y;
    drop.start_x = x;
    drop.start_y = y;
    drop.created = now;
    drop.expires = now + constants::kDropExpireTime;
    drop_pool_.Spawn(std::move(drop), std::chrono::milliseconds::zero(),
                     user_pool_);
    ++dropped;
  }
  return dropped;
}

void Field::OnDropPickUp(user::User& user, const DropPickUpRequest& request,
                         const FieldClock::time_point now) {
  using net::packets::message::DropPickUpMessageType;
  const Drop* drop = drop_pool_.Find(request.drop_id);
  const user::FieldPosition& known = user.position();
  std::optional<DropPickUpMessageType> message;
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (drop == nullptr || !drop->IsVisibleTo(user.character_id())) {
    refusal = "no such drop";
    message = DropPickUpMessageType::kUnavailable;
  } else if (!drop->CanPickUp(user.character_id(), now)) {
    refusal = "the drop belongs to another character";
    message = DropPickUpMessageType::kCannotPickUp;
  } else if (std::abs(request.x - drop->x) > constants::kDropPickUpRangeX ||
             std::abs(request.y - drop->y) > constants::kDropPickUpRangeY ||
             std::abs(known.x - drop->x) > constants::kDropPickUpRangeX ||
             std::abs(known.y - drop->y) > constants::kDropPickUpRangeY) {
    refusal = "user is not at the drop";
  } else if (drop->dropper_character_id != 0 &&
             drop->dropper_character_id != user.character_id()) {
    refusal = "picking up another character's drop is not built yet";
    message = DropPickUpMessageType::kUnavailable;
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused pickup of drop {} by character {} at ({}, {}), "
        "server position ({}, {}): {}.",
        field_id(), request.drop_id, user.character_id(), request.x, request.y,
        known.x, known.y, refusal);
    user.RefusePickUp(message);
    return;
  }
  const ObjectId id = drop->id;
  if (!drop->item.has_value()) {
    if (!user.PickUpMoney(drop->meso)) {
      user.RefusePickUp(std::nullopt);
      return;
    }
    drop_pool_.Remove(id, DropLeaveType::kPickedUpByUser, user.character_id(),
                      user_pool_);
    return;
  }
  item::ItemSlot item = *drop->item;
  if (drop->period_minutes != 0) {
    std::visit(
        [&](auto& slot) {
          slot.base.date_expire =
              util::NowUnixMillis() +
              (int64_t{drop->period_minutes} * kMillisPerMinute);
        },
        item);
  }
  std::expected<inventory::InventoryChange, inventory::InventoryError> plan =
      user.PlanPickUp(item);
  if (!plan) {
    user.RefusePickUp(DropPickUpMessageType::kInventoryFull);
    return;
  }
  drop_pool_.Remove(id, DropLeaveType::kPickedUpByUser, user.character_id(),
                    user_pool_);
  user.ApplyPickUp(*plan, item);
}

void Field::OnUserMove(user::User& user,
                       const std::span<const uint8_t> raw_path,
                       const MovePath& path) const {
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

void Field::OnNpcMove(const user::User& controller,
                      const NpcMoveRequest& request) {
  npc::Npc* npc = npc_pool_.Find(request.object_id);
  if (npc == nullptr || npc->controller() != controller.character_id() ||
      (npc->moves() && request.path == nullptr)) {
    return;
  }
  const MovePath* path = npc->moves() ? request.path : nullptr;
  if (const MovePathElem* last =
          path == nullptr ? nullptr : path->LastPositioned();
      last != nullptr) {
    npc->OnMove(last->x, last->y, last->move_action,
                static_cast<int16_t>(last->fh));
  }
  const net::OutPacket packet = net::packets::npc_pool::NpcMove(
      *npc, request.action, request.chat, request.duration, path);
  if (npc->owner() != 0) {
    controller.socket().SendPacket(packet);
    return;
  }
  user_pool_.Broadcast(packet);
}

void Field::OnUserEmotion(const user::User& user, const int32_t emotion,
                          const int32_t duration, const bool by_item_option) const {
  user_pool_.Broadcast(
      net::packets::user_pool::UserEmotion(user.character_id(), emotion,
                                           duration, by_item_option),
      &user);
}

bool Field::OnUserPortalTeleport(user::User& user,
                                 const PortalTeleportRequest& request) {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::Portal* target =
      portal == nullptr ? nullptr
                        : field_template_->GetPortalByName(portal->target_name);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if (portal->target_field != field_id() || target == nullptr) {
    refusal = "portal does not lead into this field";
  } else if (request.target_position.x != target->x ||
             request.target_position.y != target->y) {
    refusal = "target position is not the target portal";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsNearPortal(known.x, known.y, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused portal teleport of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return false;
  }
  user.OnMove(user::FieldPosition{.x = static_cast<int16_t>(target->x),
                                  .y = static_cast<int16_t>(target->y),
                                  .foothold = 0,
                                  .move_action = known.move_action});
  return true;
}

std::optional<TransferTarget> Field::OnUserTransferFieldRequest(
    const user::User& user, const TransferFieldRequest& request) const {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::FieldTemplate* destination =
      portal == nullptr ? nullptr
                        : wz::FieldInfo::Get().GetField(portal->target_field);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if (portal->target_field == kNoTargetField ||
             portal->target_field == field_id()) {
    refusal = "portal does not lead to another field";
  } else if (destination == nullptr) {
    refusal = "target field does not exist";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsNearPortal(known.x, known.y, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused transfer of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return std::nullopt;
  }
  TransferTarget target;
  target.field_id = portal->target_field;
  if (const wz::Portal* arrival =
          destination->GetPortalByName(portal->target_name);
      arrival != nullptr) {
    target.portal = static_cast<uint8_t>(arrival->sn);
  } else {
    util::LogWarn(
        "[Field {}] Portal '{}' leads to missing portal '{}' of field {}, "
        "using a start point.",
        field_id(), portal->name, portal->target_name, portal->target_field);
  }
  return target;
}

}  // namespace lonems::game::field
