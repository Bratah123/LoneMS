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
#include <vector>

#include "game/constants/mob_skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_state.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/user_pool.h"
#include "script/script_engine.h"
#include "script/script_library.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Map.wz info/forcedReturn and returnMap hold this when there is none
constexpr int32_t kNoReturnField = 999999999;

FieldClock::time_point SaturatingExpireAt(
    const FieldClock::time_point empty_since) noexcept {
  if (empty_since > FieldClock::time_point::max() - kFieldExpireTime) {
    return FieldClock::time_point::max();
  }
  return empty_since + kFieldExpireTime;
}

void InsertSortedUniqueByFieldId(std::vector<Field*>& list, Field& field) {
  const auto pos =
      std::ranges::lower_bound(list, field.field_id(), {}, &Field::field_id);
  if (pos == list.end() || *pos != &field) {
    list.insert(pos, &field);
  }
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
      script_engine_(std::make_unique<script::ScriptEngine>(
          std::move(scripts), script::ScriptEngineConfig::Default())),
      rng_(std::random_device{}()),
      channel_{.channel_id = channel_id,
               .notifier = &notifier_,
               .script_engine = script_engine_.get(),
               .rewards = nullptr,
               .field_data = nullptr,
               .rng = &rng_,
               .manager = this} {}

FieldManager::~FieldManager() {
  channel_.manager = nullptr;
  dirty_broadcast_fields_.clear();
  pending_warp_fields_.clear();
  warp_drain_scratch_.clear();
  active_fields_.clear();
  pending_active_fields_.clear();
}

void FieldManager::NoteDirtyBroadcast(Field& field) {
  dirty_broadcast_fields_.push_back(&field);
}

void FieldManager::NotePendingWarp(Field& field) {
  InsertSortedUniqueByFieldId(pending_warp_fields_, field);
}

void FieldManager::NoteActiveField(Field& field) {
  if (updating_active_) {
    pending_active_fields_.push_back(&field);
    return;
  }
  InsertSortedUniqueByFieldId(active_fields_, field);
}

void FieldManager::MergePendingActiveFields() {
  if (pending_active_fields_.empty()) {
    return;
  }
  for (Field* field : pending_active_fields_) {
    if (field == nullptr) {
      continue;
    }
    if (!field->NeedsTick()) {
      field->ClearActiveRegistration();
      continue;
    }
    InsertSortedUniqueByFieldId(active_fields_, *field);
  }
  pending_active_fields_.clear();
}

void FieldManager::NoteFieldEmptySince(
    const FieldClock::time_point empty_since) noexcept {
  next_field_expire_ =
      std::min(next_field_expire_, SaturatingExpireAt(empty_since));
}

void FieldManager::OnFieldDestroyed(Field& field) noexcept {
  if (field.broadcast_registered()) {
    std::erase(dirty_broadcast_fields_, &field);
    field.ClearBroadcastRegistration();
  }
  if (field.pending_warps_registered()) {
    std::erase(pending_warp_fields_, &field);
    std::ranges::replace(warp_drain_scratch_, &field, nullptr);
    field.ClearPendingWarpRegistration();
  }
  if (field.active_registered()) {
    if (updating_active_) {
      std::ranges::replace(active_fields_, &field, nullptr);
      std::erase(pending_active_fields_, &field);
    } else {
      std::erase(active_fields_, &field);
    }
    field.ClearActiveRegistration();
  }
}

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
  ScheduleTick();
}

void FieldManager::Stop() {
  FlushBroadcasts();
  stopped_ = true;
  tick_timer_.cancel();
}

void FieldManager::ScheduleTick() {
  tick_timer_.expires_after(kFieldBroadcastFlushInterval);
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
        Update(now);
      } else {
        FlushBroadcasts();
      }
    } catch (const std::exception& exception) {
      util::LogError("[Field] Channel {} tick threw: {}", channel_.channel_id,
                     exception.what());
      FlushBroadcasts();
    }
    ScheduleTick();
  });
}

void FieldManager::FlushBroadcasts() {
  if (dirty_broadcast_fields_.empty()) {
    return;
  }
  for (Field* field : dirty_broadcast_fields_) {
    if (field != nullptr) {
      field->ClearBroadcastRegistration();
      if (field->user_pool().has_pending_broadcasts()) {
        field->user_pool().FlushBroadcasts();
      }
    }
  }
  dirty_broadcast_fields_.clear();
}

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
  NoteFieldEmptySince(now);
  return inserted->get();
}

Field* FieldManager::Resolve(const int32_t field_id,
                             const FieldClock::time_point now) {
  if (Field* field = GetOrCreate(field_id, now); field != nullptr) {
    return field;
  }
  return GetOrCreate(kSafeFallbackField, now);
}

void FieldManager::TransferUser(user::User& user, const TransferTarget& target,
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
    return;
  }
  if (user.field() != nullptr) {
    user.field()->RemoveUser(user, now);
  }
  resolved.field_id = destination->field_id();
  resolved.instance = destination->key().instance;
  destination->AddUser(user, resolved, now);
  if (user.field() != nullptr && on_user_transferred_) {
    on_user_transferred_(user);
  }
}

void FieldManager::RunPendingWarps(const FieldClock::time_point now) {
  if (pending_warp_fields_.empty()) {
    return;
  }
  std::array<PendingFieldWarp, constants::kMaxPendingFieldWarps> warps{};
  // At most two passes: a warp may create its field, so a field is at worst
  // seen twice without risking an infinite bounce cycle
  for (int pass = 0; pass < 2 && !pending_warp_fields_.empty(); ++pass) {
    warp_drain_scratch_.clear();
    warp_drain_scratch_.swap(pending_warp_fields_);
    for (Field*& entry : warp_drain_scratch_) {
      if (entry == nullptr) {
        continue;
      }
      Field& field = *entry;
      entry = nullptr;
      field.ClearPendingWarpRegistration();
      const size_t count = field.TakePendingWarps(warps);
      for (const PendingFieldWarp& warp : std::span(warps).first(count)) {
        user::User* user = field.user_pool().Find(warp.character_id);
        if (user != nullptr && user->field() == &field) {
          TransferUser(*user, warp.target, now);
        }
      }
    }
    warp_drain_scratch_.clear();
  }
}

void FieldManager::Update(const FieldClock::time_point now) {
  const DayTime day_time = DayTimeAt(util::NowUnixMillis());
  script_engine_->Tick(now);
  if (!active_fields_.empty()) {
    struct ActiveUpdateGuard {
      explicit ActiveUpdateGuard(FieldManager& manager) noexcept
          : self(manager) {}
      ~ActiveUpdateGuard() {
        std::erase(self.active_fields_, nullptr);
        self.updating_active_ = false;
        self.MergePendingActiveFields();
      }
      ActiveUpdateGuard(const ActiveUpdateGuard&) = delete;
      ActiveUpdateGuard& operator=(const ActiveUpdateGuard&) = delete;
      ActiveUpdateGuard(ActiveUpdateGuard&&) = delete;
      ActiveUpdateGuard& operator=(ActiveUpdateGuard&&) = delete;

      FieldManager& self;
    } const guard(*this);
    updating_active_ = true;
    for (Field*& field : active_fields_) {
      if (field == nullptr) {
        continue;
      }
      if (!field->NeedsTick()) {
        field->ClearActiveRegistration();
        field = nullptr;
        continue;
      }
      field->Update(now, day_time);
      if (field != nullptr && !field->NeedsTick()) {
        field->ClearActiveRegistration();
        field = nullptr;
      }
    }
  }
  RunPendingWarps(now);
  UpdateInstances(now, day_time);
  FlushBroadcasts();
  if (!fields_.empty() && next_field_expire_ < now) {
    next_field_expire_ = FieldClock::time_point::max();
    std::erase_if(fields_, [this, now](const std::unique_ptr<Field>& field) {
      if (!field->empty()) {
        return false;
      }
      const FieldClock::time_point expire_at =
          SaturatingExpireAt(field->empty_since());
      if (expire_at < now) {
        return true;
      }
      next_field_expire_ = std::min(next_field_expire_, expire_at);
      return false;
    });
  }
}

void FieldManager::UpdateInstances(const FieldClock::time_point now,
                                   const DayTime day_time) {
  // By index: a hook may create an instance, which goes to the end
  size_t index = 0;
  while (index < instances_.size()) {
    instances_[index++]->Update(now, day_time);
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
                                 const FieldClock::time_point now) {
  const int32_t target = field_id.value_or(instance.entry_field_id());
  if (!instance.open() || !instance.Contains(target)) {
    return false;
  }
  if (FieldInstance* previous = InstanceOf(user.character_id());
      previous != nullptr && previous != &instance) {
    previous->RemoveMember(user.character_id());
  }
  if (!instance.AddMember(user.character_id())) {
    return false;
  }
  TransferTarget transfer;
  transfer.field_id = target;
  transfer.instance = instance.id();
  TransferUser(user, transfer, now);
  return user.field() != nullptr && user.field()->instance() == &instance;
}

void FieldManager::CloseInstances(const FieldInstanceEndReason reason,
                                  const FieldClock::time_point now) {
  for (const std::unique_ptr<FieldInstance>& instance : instances_) {
    instance->Finish(reason);
  }
  UpdateInstances(now, DayTimeAt(util::NowUnixMillis()));
}

}  // namespace lonems::game::field