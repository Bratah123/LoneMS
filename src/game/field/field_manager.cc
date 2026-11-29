#include "game/field/field_manager.h"

#include <algorithm>
#include <array>
#include <asio/error.hpp>
#include <asio/io_context.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

#include "game/boss/boss_entry.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_state.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mini_room/shop/shop_scanner.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/stage/stage_packet.h"
#include "script/script_engine.h"
#include "script/script_library.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Map.wz info/forcedReturn and returnMap hold this when there is none
constexpr int32_t kNoReturnField = 999999999;

[[nodiscard]] bool EntersLivesFieldOutOfLives(const user::User& user,
                                              const FieldInstance& instance,
                                              const int32_t field_id) {
  if (!instance.IsOutOfLivesIn(user.character_id(), field_id) ||
      (user.dead() && instance.CarriesDead(user.character_id()))) {
    return false;
  }
  const Field* current = user.field();
  return current == nullptr || current->field_id() != field_id ||
         current->instance() != &instance;
}

void KickFromExpeditionField(const user::User& user, const Field& field,
                             FieldInstance& instance) {
  const uint32_t expedition_party = instance.party_id();
  const uint32_t user_party = user.party().party_members().party_id;
  if (field.field_template().expedition_only() == 0 || expedition_party == 0 ||
      user_party == expedition_party) {
    return;
  }
  util::LogInfo(
      "[Instance {}] {}: character {} left expedition party {} in field {}, "
      "warped to the exit",
      instance.id(), instance.name(), user.character_id(), expedition_party,
      field.field_id());
  const TransferTarget exit = instance.ExitTarget();
  instance.QueueWarp(InstanceWarp{.character_id = user.character_id(),
                                  .field_id = exit.field_id,
                                  .portal = exit.portal,
                                  .inside = false,
                                  .living_only = false});
}

}  // namespace

std::string_view InstanceCreateErrorName(const InstanceCreateError error) {
  switch (error) {
    case InstanceCreateError::kTooMany:
      return "too many instances";
    case InstanceCreateError::kTooFast:
      return "created one too recently";
    case InstanceCreateError::kNoFields:
      return "no fields";
    case InstanceCreateError::kUnknownField:
      return "a field does not exist";
    case InstanceCreateError::kUnknownReturnField:
      return "the return field does not exist";
  }
  return "unknown";
}

FieldManager::FieldManager(
    asio::io_context& game_context, const uint8_t channel_id,
    std::shared_ptr<const script::ScriptSnapshot> scripts)
    : tick_timer_(game_context),
      notifier_(std::make_unique<net::packets::stage::FieldNotifier>()),
      script_engine_(std::make_unique<script::ScriptEngine>(
          std::move(scripts), script::ScriptEngineConfig::Default())),
      rng_(std::random_device{}()),
      elite_boss_board_(std::make_unique<mob::EliteBossBoard>()),
      channel_{.channel_id = channel_id,
               .notifier = notifier_.get(),
               .script_engine = script_engine_.get(),
               .rewards = nullptr,
               .field_data = nullptr,
               .rng = &rng_,
               .broadcast_queue = &broadcast_queue_,
               .elite_boss_board = elite_boss_board_.get(),
               .manager = this,
               .world_channel = nullptr} {}

FieldManager::~FieldManager() = default;

NpcReloadCount FieldManager::set_field_data(
    std::shared_ptr<const FieldDataInfo> field_data) {
  channel_.field_data = std::move(field_data);
  NpcReloadCount total;
  const auto reload = [&total](const std::unique_ptr<Field>& field) {
    const NpcReloadCount count = field->ReloadFieldData();
    total.added += count.added;
    total.removed += count.removed;
  };
  std::ranges::for_each(fields_, reload);
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    std::ranges::for_each(instance->fields(), reload);
  }
  return total;
}

size_t FieldManager::field_count() const {
  size_t count = fields_.size();
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    count += instance->fields().size();
  }
  return count;
}

void FieldManager::Start() {
  stopped_ = false;
  sub_tick_ = 0;
  last_full_tick_ = FieldClock::now();
  next_tick_ = last_full_tick_ + kFieldBroadcastFlushInterval;
  ScheduleTick();
}

void FieldManager::Stop() {
  for (const auto& field : fields_) {
    field->mini_room_pool().SetShopDirectory(nullptr);
  }
  shop_directory_ = nullptr;
  FlushBroadcasts();
  stopped_ = true;
  tick_timer_.cancel();
}

void FieldManager::EndMiniGamesForShutdown() {
  const auto end_games = [](const std::unique_ptr<Field>& field) {
    field->mini_room_pool().EndMiniGamesForShutdown();
  };
  std::ranges::for_each(fields_, end_games);
  for (const auto& instance : instances_) {
    std::ranges::for_each(instance->fields(), end_games);
  }
}

void FieldManager::ScheduleTick() {
  const auto now = FieldClock::now();
  if (next_tick_ <= now) {
    next_tick_ += kFieldBroadcastFlushInterval *
                  ((now - next_tick_) / kFieldBroadcastFlushInterval + 1);
  }
  tick_timer_.expires_at(next_tick_);
  tick_timer_.async_wait([this](const std::error_code error) {
    if (error == asio::error::operation_aborted || stopped_) {
      return;
    }
    try {
      const FieldClock::time_point now = FieldClock::now();
      ++sub_tick_;
      if (sub_tick_ >= kSubTicksPerFieldTick ||
          now - last_full_tick_ >= kFieldTickInterval) {
        sub_tick_ = 0;
        last_full_tick_ = now;
        const net::ClientSocket::FlushScope flush_scope;
        Update(now);
      } else {
        FlushBroadcasts();
      }
    } catch (const std::exception& exception) {
      util::LogError("[Field] Channel {} tick threw: {}", channel_.channel_id,
                     exception.what());
      FlushBroadcasts();
    }
    next_tick_ += kFieldBroadcastFlushInterval;
    ScheduleTick();
  });
}

void FieldManager::FlushBroadcasts() { broadcast_queue_.Flush(); }

Field* FieldManager::Find(const FieldKey key) const {
  if (key.instance != kSharedInstance) {
    const FieldInstance* instance = FindInstance(key.instance);
    return instance != nullptr ? instance->FindField(key.field_id) : nullptr;
  }
  const auto found = std::ranges::lower_bound(
      fields_, key, {},
      [](const std::unique_ptr<Field>& field) { return field->key(); });
  if (found != fields_.end() && found->get()->key() == key) {
    return found->get();
  }
  return nullptr;
}

Field* FieldManager::GetOrCreate(const int32_t field_id,
                                 const InstanceId instance,
                                 const FieldClock::time_point now) {
  if (instance != kSharedInstance) {
    FieldInstance* owner = FindInstance(instance);
    return owner != nullptr ? owner->GetField(field_id, now) : nullptr;
  }
  const FieldKey key{.field_id = field_id, .instance = kSharedInstance};
  const auto found = std::ranges::lower_bound(
      fields_, key, {},
      [](const std::unique_ptr<Field>& field) { return field->key(); });
  if (found != fields_.end() && found->get()->key() == key) {
    return found->get();
  }
  const wz::FieldTemplate* field_template =
      wz::FieldInfo::Get().GetField(field_id);
  if (field_template == nullptr) {
    return nullptr;
  }
  const auto inserted = fields_.insert(
      found, std::make_unique<Field>(*field_template, channel_, nullptr, now));
  if (shop_directory_ != nullptr && mini_room::IsShopScannerField(field_id)) {
    (*inserted)->mini_room_pool().SetShopDirectory(shop_directory_);
  }
  ShowBusyOutsideReactors(**inserted);
  MarkFieldActive(**inserted);
  return inserted->get();
}

void FieldManager::ShowBusyOutsideReactors(Field& field) const {
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    const InstanceOutsideReactors* outside = instance->outside_reactors();
    if (instance->open() && instance->outside_busy() && outside != nullptr &&
        outside->field_id == field.field_id()) {
      instance->ShowOutsideReactors(field, true);
    }
  }
}

Field* FieldManager::Resolve(const int32_t field_id,
                             const FieldClock::time_point now) {
  if (Field* field = GetOrCreate(field_id, now); field != nullptr) {
    return field;
  }
  return GetOrCreate(kSafeFallbackField, now);
}

bool FieldManager::TransferUser(user::User& user, const TransferTarget& target,
                                const FieldClock::time_point now) {
  TransferTarget resolved = target;
  if (target.instance != kSharedInstance) {
    const FieldInstance* instance = FindInstance(target.instance);
    if (instance == nullptr || !instance->open() ||
        !instance->IsMember(user.character_id()) ||
        !instance->Contains(target.field_id)) {
      util::LogInfo(
          "[Field] Character {} may not enter field {} of instance {}, sent "
          "to its exit",
          user.character_id(), target.field_id, target.instance);
      resolved.instance = kSharedInstance;
      if (instance != nullptr) {
        resolved.field_id = instance->return_field();
        resolved.portal = instance->return_portal();
        resolved.spawn_position.reset();
      }
    } else if (EntersLivesFieldOutOfLives(user, *instance, target.field_id)) {
      if (user.field() != nullptr) {
        util::LogInfo(
            "[Field] Character {} is out of lives, field {} of instance {} "
            "refused",
            user.character_id(), target.field_id, target.instance);
        user.socket().SendPacket(net::packets::field::TransferFieldReqIgnored(
            net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed));
        return false;
      }
      resolved.instance = kSharedInstance;
      resolved.field_id = instance->return_field();
      resolved.portal = instance->return_portal();
      resolved.spawn_position.reset();
    } else if (const PartyQuestRun* run = instance->party_quest();
               run != nullptr && run->rules() != nullptr) {
      const int32_t field_id = run->rules()->ResolveField(target.field_id);
      if (instance->Contains(field_id)) {
        resolved.field_id = field_id;
      }
    }
  }
  Field* destination = GetOrCreate(resolved.field_id, resolved.instance, now);
  if (destination == nullptr && user.field() != nullptr) {
    const int32_t forced_return =
        user.field()->field_template().forced_return();
    if (forced_return != kNoReturnField) {
      destination = GetOrCreate(forced_return, now);
    }
  }
  if (destination == nullptr) {
    destination = GetOrCreate(kSafeFallbackField, now);
  }
  if (destination == nullptr) {
    return false;
  }
  if (Field* origin = user.field(); origin != nullptr) {
    if (FieldInstance* leaving = origin->instance();
        leaving != nullptr && leaving != destination->instance()) {
      leaving->OnMemberLeaving(user);
    }
    if (resolved.follow_portal != nullptr &&
        destination->key().instance == target.instance) {
      origin->PrepareFollowPortal(user, *destination, resolved, now);
    }
    origin->RemoveUser(user, now);
  }
  resolved.field_id = destination->field_id();
  resolved.instance = destination->key().instance;
  destination->AddUser(user, resolved, now);
  if (user.field() != nullptr && on_user_transferred_) {
    on_user_transferred_(user);
  }
  return true;
}

void FieldManager::MarkFieldActive(Field& field) const {
  if (field.instance() != nullptr || field.active_in_manager()) {
    return;
  }
  field.set_active_in_manager(true);
  active_fields_.push_back(&field);
}

void FieldManager::NotePendingWarp(Field& field) const {
  if (field.instance() != nullptr || field.warp_queued_in_manager()) {
    return;
  }
  field.set_warp_queued_in_manager(true);
  pending_warp_fields_.push_back(&field);
}

void FieldManager::RunPendingWarps(const FieldClock::time_point now) {
  if (pending_warp_fields_.empty()) {
    return;
  }
  std::array<PendingFieldWarp, constants::kMaxPendingFieldWarps> warps{};
  size_t index = 0;
  while (index < pending_warp_fields_.size()) {
    Field& field = *pending_warp_fields_[index++];
    field.set_warp_queued_in_manager(false);
    const size_t count = field.TakePendingWarps(warps);
    for (const PendingFieldWarp& warp : std::span(warps).first(count)) {
      user::User* user = field.user_pool().Find(warp.character_id);
      if (user != nullptr && user->field() == &field) {
        TransferUser(*user, warp.target, now);
      }
    }
  }
  pending_warp_fields_.clear();
}

void FieldManager::Update(const FieldClock::time_point now) {
  script_engine_->Tick(now);
  // By index: a tick hook may activate another shared field
  size_t active_index = 0;
  while (active_index < active_fields_.size()) {
    Field& field = *active_fields_[active_index++];
    if (!field.empty()) {
      field.Update(now);
    } else {
      if (field.has_town_portals() || field.has_entrusted_shops()) {
        field.UpdateTownPortals(now);
      }
      if (field.has_elite_activity()) {
        field.UpdateEliteWhileEmpty(now);
      }
    }
  }
  RunPendingWarps(now);
  UpdateInstances(now);
  // By index: a script may warp a user and activate a field or an instance
  size_t field_index = 0;
  while (field_index < active_fields_.size()) {
    Field& field = *active_fields_[field_index++];
    if (field.has_pending_scripts()) {
      RunPendingScripts(field);
    }
  }
  size_t instance_index = 0;
  while (instance_index < instances_.size()) {
    const FieldInstance& instance = *instances_[instance_index++];
    size_t instance_field_index = 0;
    while (instance_field_index < instance.fields().size()) {
      Field& field = *instance.fields()[instance_field_index++];
      if (field.has_pending_scripts()) {
        RunPendingScripts(field);
      }
    }
  }
  FlushBroadcasts();
  std::erase_if(active_fields_, [](Field* field) {
    if (field->empty() && !field->has_town_portals() &&
        !field->has_entrusted_shops() && !field->has_elite_activity() &&
        !field->has_pending_warps() && !field->has_pending_scripts()) {
      field->set_active_in_manager(false);
      return true;
    }
    return false;
  });
  if (now >= next_expire_sweep_) {
    next_expire_sweep_ = now + kFieldExpireSweepInterval;
    if (fields_.size() > active_fields_.size()) {
      std::erase_if(fields_, [now](const std::unique_ptr<Field>& field) {
        return !field->active_in_manager() &&
               !field->warp_queued_in_manager() && field->empty() &&
               !field->has_town_portals() && !field->has_entrusted_shops() &&
               !field->has_elite_activity() &&
               field->empty_since() + kFieldExpireTime < now;
      });
    }
  }
}

void FieldManager::RunPendingScripts(Field& field) {
  if (field.has_pending_reactor_scripts()) {
    RunPendingReactorScripts(field);
  }
  if (field.has_pending_mob_scripts()) {
    std::array<PendingMobScript, kMaxPendingMobScripts> scripts{};
    const size_t count = field.TakePendingMobScripts(scripts);
    for (const PendingMobScript& script : std::span(scripts).first(count)) {
      user::User* user = field.user_pool().Find(script.character_id);
      if (user == nullptr || user->field() != &field) {
        util::LogInfo(
            "[Field {}] Mob {} script not run: killer {} left the field",
            field.field_id(), script.template_id, script.character_id);
        continue;
      }
      if (on_mob_killed_) {
        on_mob_killed_(*user, script.template_id);
      }
    }
  }
  if (field.has_pending_pet_vacuum()) {
    for (const uint32_t id : field.TakePendingPetVacuumUsers()) {
      if (auto* user = field.user_pool().Find(id)) {
        field.CollectPetVacuum(*user, FieldClock::now(), on_pet_pickup_);
      }
    }
  }
}

void FieldManager::RunPendingReactorScripts(Field& field) {
  std::array<PendingReactorScript, kMaxPendingReactorScripts> scripts{};
  const size_t count = field.TakePendingReactorScripts(scripts);
  for (const PendingReactorScript& script : std::span(scripts).first(count)) {
    user::User* user = field.user_pool().Find(script.character_id);
    if (user == nullptr || user->field() != &field) {
      util::LogInfo(
          "[Field {}] Reactor {} script not run: dropper {} left the field",
          field.field_id(), script.hit.template_id, script.character_id);
      continue;
    }
    if (on_reactor_destroyed_) {
      on_reactor_destroyed_(*user, script.hit);
    }
  }
}

void FieldManager::UpdateInstances(const FieldClock::time_point now) {
  // By index: a hook may create an instance, which goes to the end
  size_t index = 0;
  while (index < instances_.size()) {
    instances_[index++]->Update(now);
  }
  for (auto it = instances_.begin(); it != instances_.end();) {
    FieldInstance* instance = it->get();
    if (!instance->closed()) {
      ++it;
      continue;
    }
    util::LogInfo("[Instance {}] {} destroyed", instance->id(),
                  instance->name());
    it = instances_.erase(it);
  }
}

InstanceId FieldManager::NextInstanceId() {
  while (true) {
    const InstanceId id = next_instance_id_++;
    if (next_instance_id_ == kSharedInstance) {
      next_instance_id_ = kSharedInstance + 1;
    }
    if (id != kSharedInstance && FindInstance(id) == nullptr) {
      return id;
    }
  }
}

std::expected<FieldInstance*, InstanceCreateError> FieldManager::CreateInstance(
    FieldInstanceConfig config, std::unique_ptr<FieldInstanceOwner> owner,
    const uint32_t creator_character_id, const FieldClock::time_point now) {
  if (instances_.size() >= kMaxFieldInstances) {
    return std::unexpected(InstanceCreateError::kTooMany);
  }
  std::erase_if(recent_creations_, [now](const InstanceCreation& creation) {
    return now - creation.at >= kFieldInstanceCreateInterval;
  });
  if (creator_character_id != 0 &&
      std::ranges::any_of(recent_creations_,
                          [creator_character_id](const InstanceCreation& c) {
                            return c.character_id == creator_character_id;
                          })) {
    return std::unexpected(InstanceCreateError::kTooFast);
  }
  if (config.field_ids.empty()) {
    return std::unexpected(InstanceCreateError::kNoFields);
  }
  const wz::FieldInfo& fields = wz::FieldInfo::Get();
  for (const int32_t field_id : config.field_ids) {
    if (fields.GetField(field_id) == nullptr) {
      return std::unexpected(InstanceCreateError::kUnknownField);
    }
  }
  int32_t return_field = kSafeFallbackField;
  if (config.return_field) {
    if (fields.GetField(*config.return_field) == nullptr) {
      return std::unexpected(InstanceCreateError::kUnknownReturnField);
    }
    return_field = *config.return_field;
  } else if (const int32_t forced_return =
                 fields.GetField(config.field_ids.front())->forced_return();
             forced_return != kNoReturnField &&
             fields.GetField(forced_return) != nullptr) {
    return_field = forced_return;
  } else {
    config.return_portal = 0;
  }
  const InstanceId id = NextInstanceId();
  const auto position = std::ranges::lower_bound(
      instances_, id, {}, [](const std::unique_ptr<FieldInstance>& instance) {
        return instance->id();
      });
  FieldInstance* instance =
      instances_
          .insert(position, std::make_unique<FieldInstance>(
                                id, std::move(config), return_field,
                                std::move(owner), *this, channel_, now))
          ->get();
  if (creator_character_id != 0) {
    recent_creations_.push_back(
        {.character_id = creator_character_id, .at = now});
  }
  util::LogInfo("[Instance {}] {} created on channel {}, exit {}", id,
                instance->name(), channel_.channel_id, return_field);
  if (FieldInstanceOwner* logic = instance->owner()) {
    try {
      logic->OnStart(*instance);
    } catch (const std::exception& error) {
      util::LogError("[Instance {}] {}: the start hook threw: {}", id,
                     instance->name(), error.what());
      instance->Finish(FieldInstanceEndReason::kScriptError);
    }
  }
  return instance;
}

FieldInstance* FieldManager::FindInstance(const InstanceId id) const {
  const auto found = std::ranges::lower_bound(
      instances_, id, {}, [](const std::unique_ptr<FieldInstance>& instance) {
        return instance->id();
      });
  if (found != instances_.end() && found->get()->id() == id) {
    return found->get();
  }
  return nullptr;
}

FieldInstance* FieldManager::FindSharedRoom(const std::string_view name) const {
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    if (instance->open() && instance->shared_room() != nullptr &&
        instance->name() == name) {
      return instance.get();
    }
  }
  return nullptr;
}

FieldInstance* FieldManager::InstanceOf(const uint32_t character_id) const {
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    if (instance->open() && instance->IsMember(character_id)) {
      return instance.get();
    }
  }
  return nullptr;
}

bool FieldManager::EnterInstance(user::User& user, FieldInstance& instance,
                                 const std::optional<int32_t> field_id,
                                 const FieldClock::time_point now,
                                 const bool prepared_entry,
                                 const std::optional<uint8_t> portal) {
  const int32_t target = field_id.value_or(instance.entry_field_id());
  if (!instance.open() || !instance.Contains(target)) {
    return false;
  }
  const bool new_member = !instance.IsMember(user.character_id());
  const PartyQuestRun* run = instance.party_quest();
  const boss::BossEntryGroup* boss_entry =
      new_member ? instance.boss_entry() : nullptr;
  const std::chrono::system_clock::time_point wall_now =
      std::chrono::system_clock::now();
  if (boss_entry != nullptr &&
      boss::BossEntriesLeft(user.character_data().records(), *boss_entry,
                            wall_now) == 0) {
    return false;
  }
  FieldInstance* previous = InstanceOf(user.character_id());
  if (!instance.AddMember(user.character_id(), prepared_entry)) {
    return false;
  }
  if (previous != nullptr && previous != &instance) {
    previous->RemoveMember(user.character_id());
  }
  TransferTarget transfer;
  transfer.field_id = target;
  transfer.instance = instance.id();
  const InstanceSharedRoom* shared_room = instance.shared_room();
  if (shared_room != nullptr && shared_room->entry_portal &&
      target == instance.entry_field_id()) {
    transfer.portal = *shared_room->entry_portal;
  }
  if (portal) {
    transfer.portal = *portal;
  }
  const bool entered = TransferUser(user, transfer, now) &&
                       user.field() != nullptr &&
                       user.field()->instance() == &instance;
  if (entered) {
    instance.BindCreatorParty(user.party().party_members().party_id);
  }
  if (boss_entry != nullptr && entered) {
    boss::CountBossEntry(user, *boss_entry, wall_now);
  } else if (!entered && new_member &&
             (boss_entry != nullptr || shared_room != nullptr)) {
    instance.RemoveMember(user.character_id());
  }
  if (run != nullptr && new_member && entered && !prepared_entry) {
    run->CommitAdmission(instance, user, wall_now);
  }
  return entered;
}

void FieldManager::OnPartyChanged(const user::User& user) {
  Field* field = user.field();
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || !instance->open()) {
    return;
  }
  const PartyQuestRun* run = instance->party_quest();
  if (run == nullptr) {
    KickFromExpeditionField(user, *field, *instance);
    return;
  }
  InstancePartyQuestRequest request;
  request.signal.character_id = user.character_id();
  if (!run->IsBoundTo(user)) {
    request.kind = PartyQuestRequestKind::kEject;
    request.signal.name = "left the party";
    static_cast<void>(instance->QueuePartyQuestRequest(std::move(request)));
    return;
  }
  const uint32_t leader = user.party().party_members().leader_id;
  if (run->party_id() != 0 && leader != 0 && leader != run->leader_id()) {
    request.kind = PartyQuestRequestKind::kLeaderChanged;
    request.signal.character_id = leader;
    static_cast<void>(instance->QueuePartyQuestRequest(std::move(request)));
  }
}

void FieldManager::CloseInstances(const FieldInstanceEndReason reason,
                                  const FieldClock::time_point now) {
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    instance->Finish(reason);
  }
  UpdateInstances(now);
}

}  // namespace lonems::game::field
