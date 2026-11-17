#include "game/field/field_instance.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "game/constants/mob_skill_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/scope_exit.h"
#include "wz/field_info.h"

namespace lonems::game::field {

namespace {

// Events and warps one instance holds before the oldest ones are dropped
constexpr size_t kMaxQueuedInstanceEvents = 4096;
constexpr size_t kMaxQueuedInstanceWarps = 256;

net::OutPacket EncounterEffectPacket(const EncounterEffect& effect) {
  if (const auto* tremble = std::get_if<EncounterTremble>(&effect)) {
    return net::packets::field::FieldEffectTremble(
        tremble->heavy, tremble->delay_ms, tremble->force);
  }
  const auto& bgm = std::get<EncounterBgm>(effect);
  return net::packets::field::FieldEffectChangeBgm(bgm.path, bgm.start_ms);
}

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
    case FieldInstanceEndReason::kFailed:
      return "failed";
  }
  return "unknown";
}

void FieldInstanceOwner::OnEncounterEnd(
    [[maybe_unused]] FieldInstance& instance,
    [[maybe_unused]] const EncounterResult result) {}

void FieldInstanceOwner::OnStageEnter([[maybe_unused]] FieldInstance& instance,
                                      [[maybe_unused]] user::User& user,
                                      [[maybe_unused]] const int32_t stage) {}

void FieldInstanceOwner::OnStageClear([[maybe_unused]] FieldInstance& instance,
                                      [[maybe_unused]] const int32_t stage) {}

void FieldInstanceOwner::OnReactorHit(
    [[maybe_unused]] FieldInstance& instance,
    [[maybe_unused]] const InstanceReactorChanged& reactor) {}

void FieldInstanceOwner::OnReactorDestroy(
    [[maybe_unused]] FieldInstance& instance,
    [[maybe_unused]] const InstanceReactorChanged& reactor) {}

void FieldInstanceOwner::OnSignal(
    [[maybe_unused]] FieldInstance& instance,
    [[maybe_unused]] const PartyQuestSignal& signal) {}

void FieldInstanceOwner::OnFail(
    [[maybe_unused]] FieldInstance& instance,
    [[maybe_unused]] const std::string_view reason) {}

std::optional<std::string> FieldInstanceOwner::ExitCheck(
    [[maybe_unused]] FieldInstance& instance,
    [[maybe_unused]] const int32_t stage,
    [[maybe_unused]] const uint32_t character_id) {
  return std::nullopt;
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
  if (config_.party_quest != nullptr) {
    config_.show_clock = true;
    party_quest_ = std::make_unique<PartyQuestRun>(config_.party_quest,
                                                   config_.party_quest_start);
  }
  if (config_.time_limit) {
    SetTimeLimit(*config_.time_limit, now);
  }
}

FieldInstance::~FieldInstance() = default;

FieldInstanceState FieldInstance::state() const {
  if (!ending_) {
    return FieldInstanceState::kOpen;
  }
  return ending_->step == CloseStep::kClosed ? FieldInstanceState::kClosed
                                             : FieldInstanceState::kClosing;
}

size_t FieldInstance::user_count() const {
  size_t count = 0;
  for (const std::unique_ptr<Field>& field : fields_) {
    count += field->user_pool().users().size();
  }
  return count;
}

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
  if (members_.size() >= kMaxFieldInstanceMembers) {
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
  inside.reserve(user_count());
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
  Field* field = fields_
                     .insert(found, std::make_unique<Field>(
                                        *field_template, *channel_, this, now))
                     ->get();
  field->mob_pool().set_report_all_spawns(running_encounter() != nullptr);
  if (party_quest_ != nullptr) {
    field->mob_pool().set_mob_scaler(party_quest_->mob_scaler());
  }
  if (field_template->reactor_shuffle() != 0 && channel_->rng != nullptr) {
    field->ShuffleReactors(*channel_->rng);
  }
  return field;
}

Encounter* FieldInstance::running_encounter() const {
  return encounter_ != nullptr && !encounter_->ended() && open()
             ? encounter_.get()
             : nullptr;
}

util::Rng* FieldInstance::rng() const { return channel_->rng; }

Field* FieldInstance::FindEncounterField(const int32_t field_id) const {
  return FindField(field_id == 0 ? entry_field_id() : field_id);
}

EncounterStartResult FieldInstance::StartEncounter(
    const FieldClock::time_point now) {
  if (!open()) {
    return EncounterStartResult::kNotOpen;
  }
  if (encounter_ != nullptr) {
    return EncounterStartResult::kAlreadyStarted;
  }
  encounter_ = CreateEncounter(entry_field_id());
  if (encounter_ == nullptr) {
    return EncounterStartResult::kNoEncounter;
  }
  for (const std::unique_ptr<Field>& field : fields_) {
    field->mob_pool().set_report_all_spawns(true);
  }
  util::LogInfo("[Instance {}] {}: encounter {} starts", id_, config_.name,
                encounter_->name());
  EncounterContext context(*this, now);
  encounter_->OnStart(context);
  static_cast<void>(DrainEncounterActions(now));
  return EncounterStartResult::kStarted;
}

bool FieldInstance::SignalEncounter(const int32_t field_id,
                                    const int32_t signal, const int64_t value,
                                    const FieldClock::time_point now) {
  Encounter* encounter = running_encounter();
  if (encounter == nullptr) {
    return false;
  }
  EncounterContext context(*this, now);
  encounter->OnSignal(context, kScriptEncounterSignalSource, field_id, signal,
                      value);
  static_cast<void>(DrainEncounterActions(now));
  return true;
}

bool FieldInstance::QueueEncounterAction(const EncounterActionBody& action) {
  if (encounter_ == nullptr) {
    return false;
  }
  return encounter_actions_.Push(action);
}

size_t FieldInstance::DrainEncounterActions(const FieldClock::time_point now) {
  if (draining_encounter_ || encounter_actions_.empty()) {
    return 0;
  }
  size_t applied = 0;
  {
    const util::ScopedFlag draining(draining_encounter_);
    while (std::optional<EncounterActionBody> action =
               encounter_actions_.Pop()) {
      if (applied == constants::kMaxEncounterActionsPerDrain) {
        util::LogWarn(
            "[Instance {}] {}: {} encounter actions dropped past the {} one "
            "drain applies",
            id_, config_.name, 1 + encounter_actions_.Clear(),
            constants::kMaxEncounterActionsPerDrain);
        break;
      }
      ++applied;
      ApplyEncounterAction(*action, now);
    }
  }
  if (const size_t refused = encounter_actions_.TakeRefused(); refused > 0) {
    util::LogWarn(
        "[Instance {}] {}: {} encounter actions refused, the queue was full",
        id_, config_.name, refused);
  }
  return applied;
}

void FieldInstance::ApplyEncounterAction(const EncounterActionBody& action,
                                         const FieldClock::time_point now) {
  const std::string_view encounter_name =
      encounter_ != nullptr ? encounter_->name() : std::string_view();
  const auto refuse = [&](const std::string_view what, const int32_t field_id) {
    util::LogWarn("[Instance {}] {}: {} {} in field {} refused", id_,
                  config_.name, encounter_name, what, field_id);
  };
  std::visit(
      [&]<typename T>(const T& body) {
        if constexpr (std::is_same_v<T, EncounterShortenTimeLimit>) {
          if (!deadline_ || now + body.limit < *deadline_) {
            SetTimeLimit(body.limit, now);
          }
        } else if constexpr (std::is_same_v<T, EncounterEnd>) {
          if (encounter_ == nullptr || encounter_->ended()) {
            return;
          }
          MarkEncounterEnded();
          util::LogInfo("[Instance {}] {}: encounter {} ended, {}", id_,
                        config_.name, encounter_name,
                        EncounterResultName(body.result));
          events_.emplace_back(InstanceEncounterEnded{.result = body.result});
        } else if constexpr (std::is_same_v<T, EncounterWarp>) {
          QueueWarp(InstanceWarp{.character_id = body.character_id,
                                 .field_id = body.field_id,
                                 .portal = body.portal,
                                 .inside = body.inside,
                                 .living_only = body.living_only});
        } else if constexpr (std::is_same_v<T, EncounterRefuseTransfer>) {
          if (user::User* user = FindUser(body.character_id)) {
            user->socket().SendPacket(
                net::packets::field::TransferFieldReqIgnored(body.code));
          }
        } else if constexpr (std::is_same_v<T, EncounterFieldEffect>) {
          const net::OutPacket packet = EncounterEffectPacket(body.effect);
          for (const std::unique_ptr<Field>& field : fields_) {
            if (body.field_id == 0 || field->field_id() == body.field_id) {
              field->user_pool().Broadcast(packet);
            }
          }
        } else if constexpr (std::is_same_v<T, EncounterClock> ||
                             std::is_same_v<T, EncounterDestroyClock> ||
                             std::is_same_v<T, EncounterFieldNotice>) {
          for (const std::unique_ptr<Field>& field : fields_) {
            if (body.field_id != 0 && field->field_id() != body.field_id) {
              continue;
            }
            if constexpr (std::is_same_v<T, EncounterClock>) {
              field->SetClock(body.seconds, now);
            } else if constexpr (std::is_same_v<T, EncounterDestroyClock>) {
              field->ClearClock();
            } else if (body.notice == EncounterNotice::kZakumTimer) {
              field->user_pool().Broadcast(
                  net::packets::field::ZakumTimer(body.kind, body.minutes));
            } else {
              field->user_pool().Broadcast(
                  net::packets::field::HorntailCaveClosureNotice(body.kind,
                                                                 body.minutes));
            }
          }
        } else {
          Field* field = FindEncounterField(body.field_id);
          if (field == nullptr) {
            refuse("action", body.field_id);
            return;
          }
          if constexpr (std::is_same_v<T, EncounterSpawnMob>) {
            if (!field->SpawnMob(body.template_id, body.x, body.y,
                                 body.appear)) {
              refuse(std::format("SpawnMob {}", body.template_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterRemoveMobs>) {
            if (body.mob_id != 0) {
              static_cast<void>(field->RemoveMob(body.mob_id, body.leave, now));
            } else {
              static_cast<void>(
                  field->RemoveMobs(body.template_id, body.leave, now));
            }
          } else if constexpr (std::is_same_v<T, EncounterDamageMob>) {
            const MobDamageOutcome outcome = field->DamageMob(
                body.mob_id,
                MobDamageRequest{
                    .attacker = body.attacker,
                    .amount = body.amount,
                    .source = mob::MobDamageSource::kEncounter,
                    .show_hp_to = field->user_pool().Find(body.attacker)},
                now);
            if (!outcome.applied) {
              refuse(std::format("DamageMob {}", body.mob_id), body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterSetMobHp>) {
            if (!field->SetMobHp(body.mob_id, body.hp, body.attacker,
                                 body.reward, now)) {
              refuse(std::format("SetMobHp {}", body.mob_id), body.field_id);
            }
          } else {
            field->RunMobAction(mob::MobAction{.source = body.mob_id,
                                               .behavior = encounter_name,
                                               .body = body.body},
                                now);
          }
        }
      },
      action);
}

void FieldInstance::DeliverEncounterEnds() {
  std::vector<EncounterResult> results;
  std::erase_if(events_, [&results](const FieldInstanceEvent& event) {
    const auto* ended = std::get_if<InstanceEncounterEnded>(&event);
    if (ended != nullptr) {
      results.push_back(ended->result);
    }
    return ended != nullptr;
  });
  for (const EncounterResult result : results) {
    if (owner_ == nullptr) {
      continue;
    }
    try {
      owner_->OnEncounterEnd(*this, result);
    } catch (const std::exception& error) {
      util::LogError("[Instance {}] {}: onEncounterEnd threw: {}", id_,
                     config_.name, error.what());
    }
  }
}

void FieldInstance::MarkEncounterEnded() {
  encounter_->phase_ = EncounterPhase::kEnded;
  for (const std::unique_ptr<Field>& field : fields_) {
    field->mob_pool().set_report_all_spawns(false);
  }
}

void FieldInstance::FailRunningEncounter(const FieldInstanceEndReason reason,
                                         const FieldClock::time_point now) {
  DeliverEncounterEnds();
  if (encounter_ == nullptr || encounter_->ended()) {
    return;
  }
  EncounterContext context(*this, now);
  try {
    encounter_->OnEnd(context, reason);
    static_cast<void>(DrainEncounterActions(now));
  } catch (const std::exception& error) {
    util::LogError("[Instance {}] {}: the encounter end threw: {}", id_,
                   config_.name, error.what());
  }
  // An End the close hook applied reaches the owner here, not in the tick
  DeliverEncounterEnds();
  if (encounter_->ended()) {
    return;
  }
  MarkEncounterEnded();
  util::LogInfo(
      "[Instance {}] {}: encounter {} failed, the instance closes ({})", id_,
      config_.name, encounter_->name(), FieldInstanceEndReasonName(reason));
  if (owner_ == nullptr) {
    return;
  }
  try {
    owner_->OnEncounterEnd(*this, EncounterResult::kFailed);
  } catch (const std::exception& error) {
    util::LogError("[Instance {}] {}: onEncounterEnd threw: {}", id_,
                   config_.name, error.what());
  }
}

void FieldInstance::QueueEvent(FieldInstanceEvent event) {
  if (events_.size() >= kMaxQueuedInstanceEvents) {
    events_.pop_front();
  }
  events_.push_back(std::move(event));
}

void FieldInstance::OnUserEntered(const user::User& user,
                                  const int32_t field_id) {
  QueueEvent(InstanceUserEntered{.character_id = user.character_id(),
                                 .field_id = field_id});
}

void FieldInstance::OnUserLeft(const user::User& user, const int32_t field_id,
                               const FieldClock::time_point now) {
  if (user_count() == 0) {
    empty_since_ = now;
  }
  QueueEvent(InstanceUserLeft{.character_id = user.character_id(),
                              .field_id = field_id});
}

void FieldInstance::OnMobDied(const InstanceMobDied& mob) { QueueEvent(mob); }

void FieldInstance::OnReactorChanged(const InstanceReactorChanged& reactor) {
  QueueEvent(reactor);
}

bool FieldInstance::QueuePartyQuestRequest(InstancePartyQuestRequest request) {
  if (party_quest_ == nullptr || !open() ||
      events_.size() >= kMaxQueuedInstanceEvents) {
    return false;
  }
  events_.emplace_back(std::move(request));
  return true;
}

void FieldInstance::OnMemberLeaving(user::User& user) {
  if (party_quest_ != nullptr) {
    party_quest_->OnMemberLeaving(*this, user);
  }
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
  if (timers_.size() >= kMaxFieldInstanceTimers) {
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
  deadline_ =
      std::min(now + std::max(limit, {}), created_ + kFieldInstanceMaxLifetime);
  if (!config_.show_clock) {
    return;
  }
  for (const std::unique_ptr<Field>& field : fields_) {
    field->ShowInstanceClock(now);
  }
}

void FieldInstance::ClearTimeLimit() {
  if (!deadline_) {
    return;
  }
  deadline_.reset();
  if (!config_.show_clock) {
    return;
  }
  for (const std::unique_ptr<Field>& field : fields_) {
    field->HideInstanceClock();
  }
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
  if (!open()) {
    return;
  }
  ending_ = Ending{.reason = reason};
  util::LogInfo("[Instance {}] {} closing: {} ({} users inside)", id_,
                config_.name, FieldInstanceEndReasonName(reason), user_count());
}

void FieldInstance::Update(const FieldClock::time_point now) {
  for (const std::unique_ptr<Field>& field : fields_) {
    if (!field->empty()) {
      field->Update(now);
    }
  }
  if (open() && party_quest_ != nullptr && deadline_ && now >= *deadline_) {
    static_cast<void>(party_quest_->OnDeadline(*this, now));
  }
  if (open()) {
    CheckDeadlines(now);
  }
  if (Encounter* encounter = running_encounter();
      encounter != nullptr && encounter->wake_at() <= now) {
    EncounterContext context(*this, now);
    encounter->Wake(context);
    static_cast<void>(DrainEncounterActions(now));
  }
  if (open()) {
    FireTimers(now);
    DrainEvents(now);
    RunWarps(now);
    if (party_quest_ != nullptr) {
      party_quest_->FlushKillCounts(*this);
    }
  }
  if (ending_ && ending_->step != CloseStep::kClosed) {
    Close(*ending_, now);
  }
}

void FieldInstance::CheckDeadlines(const FieldClock::time_point now) {
  if (deadline_ && now >= *deadline_) {
    Finish(FieldInstanceEndReason::kTimeLimit);
  } else if (now >= created_ + kFieldInstanceMaxLifetime) {
    Finish(FieldInstanceEndReason::kMaxLifetime);
  } else if (user_count() == 0 &&
             now - empty_since_ >= kFieldInstanceEmptyGrace) {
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
  for (size_t handled = 0;
       handled < kMaxFieldInstanceEventsPerTick && !events_.empty() && open();
       ++handled) {
    const FieldInstanceEvent event = std::move(events_.front());
    events_.pop_front();
    try {
      RunPartyQuest(event, now);
      if (open()) {
        CallOwner(event);
      }
    } catch (const std::exception& error) {
      util::LogError("[Instance {}] {}: a hook threw: {}", id_, config_.name,
                     error.what());
      Finish(FieldInstanceEndReason::kScriptError);
    }
    RunWarps(now);
  }
}

void FieldInstance::RunPartyQuest(const FieldInstanceEvent& event,
                                  const FieldClock::time_point now) {
  if (party_quest_ == nullptr) {
    return;
  }
  std::visit(
      [&]<typename T>(const T& value) {
        if constexpr (std::is_same_v<T, InstanceUserEntered>) {
          if (user::User* user = FindUser(value.character_id)) {
            party_quest_->OnUserEntered(*this, *user, value.field_id, now);
          }
        } else if constexpr (std::is_same_v<T, InstanceUserLeft>) {
          party_quest_->OnUserLeft(*this, value.character_id, now);
        } else if constexpr (std::is_same_v<T, InstanceMobDied>) {
          party_quest_->OnMobDied(*this, value, now);
        } else if constexpr (std::is_same_v<T, InstanceReactorChanged>) {
          party_quest_->OnReactorChanged(*this, value, now);
        } else if constexpr (std::is_same_v<T, InstancePartyQuestRequest>) {
          party_quest_->OnRequest(*this, value, now);
        }
      },
      event);
}

void FieldInstance::CallOwner(const FieldInstanceEvent& event) {
  if (owner_ == nullptr) {
    return;
  }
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
        } else if constexpr (std::is_same_v<T, InstanceEncounterEnded>) {
          owner_->OnEncounterEnd(*this, value.result);
        } else if constexpr (std::is_same_v<T, InstanceTimerFired>) {
          owner_->OnTimer(*this, value.name);
        } else if constexpr (std::is_same_v<T, InstanceReactorChanged>) {
          owner_->OnReactorHit(*this, value);
          if (value.destroyed && open()) {
            owner_->OnReactorDestroy(*this, value);
          }
        }
      },
      event);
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
      if (warp.living_only && user->dead()) {
        continue;
      }
      manager_->TransferUser(*user, target, now);
    }
  }
}

void FieldInstance::Close(Ending& ending, const FieldClock::time_point now) {
  if (ending.step == CloseStep::kEndHooks) {
    ending.step = CloseStep::kWarpOut;
    const FieldInstanceEndReason reason = ending.reason;
    FailRunningEncounter(reason, now);
    if (owner_ != nullptr) {
      try {
        owner_->OnEnd(*this, reason);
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
  if (std::ranges::all_of(fields_, [](const std::unique_ptr<Field>& field) {
        return field->empty();
      })) {
    ending.step = CloseStep::kClosed;
  }
}

}  // namespace lonems::game::field
