#include "game/field/field_manager.h"

#include <algorithm>
#include <asio/error.hpp>
#include <asio/io_context.hpp>
#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <random>
#include <system_error>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/pool/npc_pool.h"
#include "script/script_engine.h"
#include "script/script_library.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Map.wz info/forcedReturn and returnMap hold this when there is none
constexpr int32_t kNoReturnField = 999999999;

}  // namespace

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
               .rng = &rng_} {}

NpcReloadCount FieldManager::set_field_data(
    std::shared_ptr<const FieldDataInfo> field_data) {
  channel_.field_data = std::move(field_data);
  NpcReloadCount total;
  for (const std::unique_ptr<Field>& field : fields_) {
    const NpcReloadCount count = field->ReloadFieldData();
    total.added += count.added;
    total.removed += count.removed;
  }
  return total;
}

void FieldManager::Start() { ScheduleTick(); }

void FieldManager::Stop() {
  stopped_ = true;
  tick_timer_.cancel();
}

void FieldManager::ScheduleTick() {
  tick_timer_.expires_after(kFieldTickInterval);
  tick_timer_.async_wait([this](const std::error_code error) {
    if (error == asio::error::operation_aborted || stopped_) {
      return;
    }
    try {
      Update(FieldClock::now());
    } catch (const std::exception& exception) {
      util::LogError("[Field] Channel {} tick threw: {}", channel_.channel_id,
                     exception.what());
    }
    ScheduleTick();
  });
}

Field* FieldManager::GetOrCreate(const int32_t field_id,
                                 const FieldClock::time_point now) {
  const auto found = std::ranges::lower_bound(
      fields_, field_id, {},
      [](const std::unique_ptr<Field>& field) { return field->field_id(); });
  if (found != fields_.end()) {
    Field* existing = found->get();
    if (existing->field_id() == field_id) {
      return existing;
    }
  }
  const wz::FieldTemplate* field_template =
      wz::FieldInfo::Get().GetField(field_id);
  if (field_template == nullptr) {
    return nullptr;
  }
  const auto inserted = fields_.insert(
      found, std::make_unique<Field>(*field_template, channel_, now));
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
  Field* destination = GetOrCreate(target.field_id, now);
  TransferTarget resolved = target;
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
  destination->AddUser(user, resolved, now);
  if (on_user_transferred_) {
    on_user_transferred_(user);
  }
}

void FieldManager::Update(const FieldClock::time_point now) {
  script_engine_->Tick(now);
  for (const std::unique_ptr<Field>& field : fields_) {
    if (!field->empty()) {
      field->Update(now);
    }
  }
  std::erase_if(fields_, [now](const std::unique_ptr<Field>& field) {
    return field->empty() && field->empty_since() + kFieldExpireTime < now;
  });
}

}  // namespace lonems::game::field
