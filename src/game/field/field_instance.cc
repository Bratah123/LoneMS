#include "game/field/field_instance.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "server/field_config.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Events and warps one instance holds before the oldest ones are dropped
constexpr size_t kMaxQueuedInstanceEvents = 4096;
constexpr size_t kMaxQueuedInstanceWarps = 256;

}  // namespace

std::string_view FieldInstanceEndReasonName(
    const FieldInstanceEndReason reason) {
  switch (reason) {
    case FieldInstanceEndReason::kFinished:
      return "finished";
    case FieldInstanceEndReason::kTimeLimit:
      return "time limit";
    case FieldInstanceEndReason::kMaxLifetime:
      return "maximum lifetime";
    case FieldInstanceEndReason::kEmpty:
      return "empty";
    case FieldInstanceEndReason::kScriptError:
      return "script error";
    case FieldInstanceEndReason::kCommand:
      return "command";
    case FieldInstanceEndReason::kShutdown:
      return "shutdown";
  }
  return "unknown";
}

FieldInstance::FieldInstance(const InstanceId id, FieldInstanceConfig config,
                             const int32_t return_field,
                             std::unique_ptr<FieldInstanceOwner> owner,
                             FieldManager& manager, const FieldChannel& channel,
                             const FieldClock::time_point now)
    : id_(id),
      config_(std::move(config)),
      return_field_(return_field),
      owner_(std::move(owner)),
      manager_(&manager),
      channel_(&channel),
      created_(now),
      empty_since_(now) {
  if (config_.time_limit) {
    SetTimeLimit(*config_.time_limit, now);
  }
}

FieldInstance::~FieldInstance() = default;

bool FieldInstance::Contains(const int32_t field_id) const {
  return std::ranges::find(config_.field_ids, field_id) !=
         config_.field_ids.end();
}

TransferTarget FieldInstance::ExitTarget() const {
  TransferTarget target;
  target.field_id = return_field_;
  target.portal = config_.return_portal;
  return target;
}

bool FieldInstance::IsMember(const uint32_t character_id) const {
  return std::ranges::find(members_, character_id) != members_.end();
}

bool FieldInstance::AddMember(const uint32_t character_id) {
  if (!open()) {
    return false;
  }
  if (IsMember(character_id)) {
    return true;
  }
  if (members_.size() >= server::kMaxFieldInstanceMembers) {
    return false;
  }
  members_.push_back(character_id);
  return true;
}

void FieldInstance::RemoveMember(const uint32_t character_id) {
  std::erase(members_, character_id);
}

user::User* FieldInstance::FindUser(const uint32_t character_id) const {
  for (const int32_t field_id : config_.field_ids) {
    if (const Field* field = FindField(field_id)) {
      if (user::User* user = field->user_pool().Find(character_id)) {
        return user;
      }
    }
  }
  return nullptr;
}

std::vector<user::User*> FieldInstance::users() const {
  std::vector<user::User*> inside;
  inside.reserve(user_count_);
  for (const int32_t field_id : config_.field_ids) {
    if (const Field* field = FindField(field_id)) {
      for (user::User* user : field->user_pool().users()) {
        inside.push_back(user);
      }
    }
  }
  return inside;
}

Field* FieldInstance::FindField(const int32_t field_id) const {
  const auto found = std::ranges::lower_bound(
      fields_, field_id, {},
      [](const std::unique_ptr<Field>& field) { return field->field_id(); });
  if (found != fields_.end() && found->get()->field_id() == field_id) {
    return found->get();
  }
  return nullptr;
}

Field* FieldInstance::GetField(const int32_t field_id,
                               const FieldClock::time_point now) {
  const auto found = std::ranges::lower_bound(
      fields_, field_id, {},
      [](const std::unique_ptr<Field>& field) { return field->field_id(); });
  if (found != fields_.end() && found->get()->field_id() == field_id) {
    return found->get();
  }
  if (!open() || !Contains(field_id)) {
    return nullptr;
  }
  const wz::FieldTemplate* field_template =
      wz::FieldInfo::Get().GetField(field_id);
  if (field_template == nullptr) {
    return nullptr;
  }
  return fields_
      .insert(found,
              std::make_unique<Field>(*field_template, *channel_, this, now))
      ->get();
}

void FieldInstance::OnUserEntered(const user::User& user,
                                  const int32_t field_id) {
  ++user_count_;
  if (events_.size() >= kMaxQueuedInstanceEvents) {
    events_.pop_front();
  }
  events_.emplace_back(InstanceUserEntered{.character_id = user.character_id(),
                                           .field_id = field_id});
}

void FieldInstance::OnUserLeft(const user::User& user, const int32_t field_id,
                               const FieldClock::time_point now) {
  if (user_count_ > 0) {
    --user_count_;
  }
  if (user_count_ == 0) {
    empty_since_ = now;
  }
  if (events_.size() >= kMaxQueuedInstanceEvents) {
    events_.pop_front();
  }
  events_.emplace_back(InstanceUserLeft{.character_id = user.character_id(),
                                        .field_id = field_id});
}

void FieldInstance::OnMobDied(const InstanceMobDied& mob) {
  if (events_.size() >= kMaxQueuedInstanceEvents) {
    events_.pop_front();
  }
  events_.emplace_back(mob);
}

bool FieldInstance::SetTimer(const std::string_view name,
                             const std::chrono::milliseconds delay,
                             const FieldClock::time_point now) {
  const FieldClock::time_point due = now + std::max(delay, {});
  for (Timer& timer : timers_) {
    if (timer.name == name) {
      timer.due = due;
      return true;
    }
  }
  if (timers_.size() >= server::kMaxFieldInstanceTimers) {
    return false;
  }
  timers_.push_back({.name = std::string(name), .due = due});
  return true;
}

bool FieldInstance::CancelTimer(const std::string_view name) {
  return std::erase_if(timers_, [name](const Timer& timer) {
           return timer.name == name;
         }) > 0;
}

void FieldInstance::SetTimeLimit(const std::chrono::seconds limit,
                                 const FieldClock::time_point now) {
  deadline_ = std::min(now + std::max(limit, {}),
                       created_ + server::kFieldInstanceMaxLifetime);
}

void FieldInstance::QueueWarp(const InstanceWarp& warp) {
  if (warps_.size() >= kMaxQueuedInstanceWarps) {
    util::LogWarn("[Instance {}] {}: dropped a warp, {} are queued", id_,
                  config_.name, warps_.size());
    return;
  }
  warps_.push_back(warp);
}

void FieldInstance::Finish(const FieldInstanceEndReason reason) {
  if (state_ != FieldInstanceState::kOpen) {
    return;
  }
  state_ = FieldInstanceState::kClosing;
  end_reason_ = reason;
  util::LogInfo("[Instance {}] {} closing: {} ({} users inside)", id_,
                config_.name, FieldInstanceEndReasonName(reason), user_count_);
}

void FieldInstance::Update(const FieldClock::time_point now) {
  for (const std::unique_ptr<Field>& field : fields_) {
    if (!field->empty()) {
      field->Update(now);
    }
  }
  if (open()) {
    CheckDeadlines(now);
  }
  if (open()) {
    FireTimers(now);
    DrainEvents(now);
  }
  if (state_ == FieldInstanceState::kClosing) {
    Close(now);
  }
}

void FieldInstance::CheckDeadlines(const FieldClock::time_point now) {
  if (deadline_ && now >= *deadline_) {
    Finish(FieldInstanceEndReason::kTimeLimit);
  } else if (now >= created_ + server::kFieldInstanceMaxLifetime) {
    Finish(FieldInstanceEndReason::kMaxLifetime);
  } else if (user_count_ == 0 &&
             now - empty_since_ >= server::kFieldInstanceEmptyGrace) {
    Finish(FieldInstanceEndReason::kEmpty);
  }
}

void FieldInstance::FireTimers(const FieldClock::time_point now) {
  for (auto timer = timers_.begin(); timer != timers_.end();) {
    if (timer->due > now) {
      ++timer;
      continue;
    }
    events_.emplace_back(InstanceTimerFired{.name = std::move(timer->name)});
    timer = timers_.erase(timer);
  }
}

void FieldInstance::DrainEvents(const FieldClock::time_point now) {
  for (size_t handled = 0; handled < server::kMaxFieldInstanceEventsPerTick &&
                           !events_.empty() && open();
       ++handled) {
    const FieldInstanceEvent event = std::move(events_.front());
    events_.pop_front();
    if (owner_ != nullptr) {
      try {
        std::visit(
            [&]<typename T>(const T& value) {
              if constexpr (std::is_same_v<T, InstanceUserEntered>) {
                if (user::User* user = FindUser(value.character_id)) {
                  owner_->OnEnter(*this, *user, value.field_id);
                }
              } else if constexpr (std::is_same_v<T, InstanceUserLeft>) {
                owner_->OnLeave(*this, value.character_id, value.field_id);
              } else if constexpr (std::is_same_v<T, InstanceMobDied>) {
                owner_->OnMobDie(*this, value);
              } else {
                owner_->OnTimer(*this, value.name);
              }
            },
            event);
      } catch (const std::exception& error) {
        util::LogError("[Instance {}] {}: a hook threw: {}", id_, config_.name,
                       error.what());
        Finish(FieldInstanceEndReason::kScriptError);
      }
    }
    RunWarps(now);
  }
}

void FieldInstance::RunWarps(const FieldClock::time_point now) {
  if (warps_.empty()) {
    return;
  }
  std::vector<InstanceWarp> warps;
  warps.swap(warps_);
  for (const InstanceWarp& warp : warps) {
    std::vector<user::User*> targets;
    if (warp.character_id == 0) {
      targets = users();
    } else if (user::User* user = FindUser(warp.character_id)) {
      targets.push_back(user);
    }
    TransferTarget target;
    target.field_id = warp.field_id;
    target.instance =
        warp.inside && Contains(warp.field_id) ? id_ : kSharedInstance;
    target.portal = warp.portal.value_or(0);
    for (user::User* user : targets) {
      manager_->TransferUser(*user, target, now);
    }
  }
}

void FieldInstance::Close(const FieldClock::time_point now) {
  if (!end_hook_run_) {
    end_hook_run_ = true;
    if (owner_ != nullptr) {
      try {
        owner_->OnEnd(*this,
                      end_reason_.value_or(FieldInstanceEndReason::kFinished));
      } catch (const std::exception& error) {
        util::LogError("[Instance {}] {}: the end hook threw: {}", id_,
                       config_.name, error.what());
      }
    }
    RunWarps(now);
  }
  const TransferTarget exit = ExitTarget();
  for (user::User* user : users()) {
    manager_->TransferUser(*user, exit, now);
  }
  events_.clear();
  timers_.clear();
  warps_.clear();
  if (user_count_ == 0 &&
      std::ranges::all_of(fields_, [](const std::unique_ptr<Field>& field) {
        return field->empty();
      })) {
    state_ = FieldInstanceState::kClosed;
  }
}

}  // namespace lonems::game::field
