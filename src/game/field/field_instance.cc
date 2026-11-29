#include "game/field/field_instance.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "game/boss/boss_entry.h"
#include "game/character/character_data.h"
#include "game/constants/mob/changeable_mob_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/instance_lives.h"
#include "game/field/pool/debuff_obj_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/job/job.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/npc/npc.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_item_use.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/scope_exit.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr size_t kMaxQueuedInstanceEvents = 4096;
constexpr size_t kMaxQueuedInstanceWarps = 256;
constexpr size_t kMaxEncounterNpcRemovals = 16;
constexpr std::chrono::seconds kMinAdjustedTimeLimit{1};
constexpr bool kTimeAddedShowsSlowArrow = false;

net::OutPacket EncounterEffectPacket(const EncounterEffect& effect) {
  return std::visit(
      []<typename T>(const T& body) -> net::OutPacket {
        if constexpr (std::is_same_v<T, EncounterTremble>) {
          return net::packets::field::FieldEffectTremble(
              body.heavy, body.delay_ms, body.force);
        } else if constexpr (std::is_same_v<T, EncounterBgm>) {
          return net::packets::field::FieldEffectChangeBgm(body.path,
                                                           body.start_ms);
        } else if constexpr (std::is_same_v<T, EncounterScreen>) {
          return net::packets::field::FieldEffectScreen(body.path);
        } else if constexpr (std::is_same_v<T, EncounterSound>) {
          return net::packets::field::FieldEffectSound(body.path);
        } else {
          static_assert(std::is_same_v<T, EncounterBlind>);
          return net::packets::field::FieldEffectBlind(body.blind);
        }
      },
      effect);
}

[[nodiscard]] bool EncounterNoticeBuildable(const EncounterNotice& notice) {
  const auto* closing = std::get_if<EncounterClosingNotice>(&notice);
  return closing == nullptr || closing->build != nullptr;
}

net::OutPacket EncounterNoticePacket(const EncounterFieldNotice& notice) {
  if (const auto* closing =
          std::get_if<EncounterClosingNotice>(&notice.notice)) {
    return closing->build(notice.kind, notice.minutes);
  }
  if (const auto* progress =
          std::get_if<EncounterProgressNotice>(&notice.notice)) {
    return net::packets::wvs_context::ScriptProgressMessage(progress->text);
  }
  const auto& text = std::get<EncounterTextNotice>(notice.notice);
  return net::packets::user::UserChatMsg(text.type, text.text);
}

net::OutPacket EncounterFieldValuePacket(const EncounterFieldValue& value) {
  if (const auto* number = std::get_if<int64_t>(&value.value)) {
    return net::packets::field::FieldValue(value.key, std::to_string(*number));
  }
  return net::packets::field::FieldValue(
      value.key, std::get<std::string_view>(value.value));
}

bool ApplyEncounterDebuffObjOn(Field& field, const EncounterDebuffObjOn& body,
                               const FieldClock::time_point now) {
  std::array<DebuffObjRequest, kMaxDebuffObjs> requests{};
  const size_t count = std::min(body.count, body.entries.size());
  for (size_t index = 0; index < count; ++index) {
    const EncounterDebuffObj& entry = body.entries[index];
    requests[index] = DebuffObjRequest{.key = entry.key,
                                       .data_type = entry.data_type,
                                       .tag = entry.tag,
                                       .effect = entry.effect,
                                       .kind = entry.kind,
                                       .duration_ms = entry.duration_ms};
  }
  return count > 0 &&
         field.DebuffObjOn(std::span(requests).first(count), now) == count;
}

void ApplyEncounterUserDisease(Field& field,
                               const EncounterApplyUserDisease& body,
                               const FieldClock::time_point now) {
  user::User* user = field.user_pool().Find(body.character_id);
  if (user == nullptr) {
    util::LogDebug("[Field {}] disease {}/{} for {}: not in the field",
                   field.field_id(), body.skill, body.level, body.character_id);
    return;
  }
  if (const std::optional<stat::CharacterTemporaryStat> disease =
          mob::GetMobDiseaseStat(body.skill);
      disease && !mob::IsCapDebuffDisease(body.skill) &&
      mob::IsMobDiseaseActive(user->buffs().temporary_stats(), *disease, now)) {
    util::LogDebug("[Field {}] disease {}/{} on {} skipped: already active",
                   field.field_id(), body.skill, body.level, body.character_id);
    return;
  }
  if (!field.ApplyMobDisease(*user, body.skill, body.level, now,
                             body.ignore_resist)) {
    util::LogDebug("[Field {}] disease {}/{} on {} did not land",
                   field.field_id(), body.skill, body.level, body.character_id);
    return;
  }
  const wz::MobSkillLevelData* data =
      mob::GetUsableDiseaseLevel(body.skill, body.level);
  if (body.block_consumables && data != nullptr) {
    user->item_use().BlockConsumablesUntil(
        now + std::chrono::seconds(std::max(data->time, 0)));
  }
}

[[nodiscard]] bool HasCompletedGrantQuest(const character::CharacterData& data,
                                          const uint16_t quest_id) {
  return std::ranges::contains(data.quest_complete(), quest_id,
                               &character::QuestComplete::quest_id);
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

std::string_view ShooterOutcomeName(const ShooterOutcome outcome) {
  switch (outcome) {
    case ShooterOutcome::kFail:
      return "fail";
    case ShooterOutcome::kExit:
      return "exit";
  }
  return "unknown";
}

void FieldInstanceOwner::OnLivesGone(FieldInstance& instance) {
  instance.Finish(FieldInstanceEndReason::kFinished);
}

void FieldInstance::OnUserDied(const user::User& user, const int32_t field_id) {
  const uint32_t character_id = user.character_id();
  if (lives_ && open() && lives_->IsLivesField(field_id) &&
      IsMember(character_id)) {
    CountLivesDeath(*lives_, character_id, field_id);
  }
  Encounter* encounter = running_encounter();
  if (encounter == nullptr) {
    return;
  }
  EncounterContext context(*this, FieldClock::now());
  encounter->OnUserDie(context, character_id, field_id);
}

void FieldInstance::CountLivesDeath(InstanceLives& lives,
                                    const uint32_t character_id,
                                    const int32_t field_id) {
  lives_check_pending_ = true;
  if (!lives.AddDeath(character_id, members_)) {
    util::LogWarn(
        "[Instance {}] {}: no lives row is free for character {}, the death "
        "is not counted",
        id_, config_.name, character_id);
    return;
  }
  util::LogInfo(
      "[Instance {}] {}: character {} died in field {}, {} of {} lives left",
      id_, config_.name, character_id, field_id, lives.LivesLeft(character_id),
      lives.config().count);
  if (lives.config().pool == LivesPool::kShared) {
    for (const uint32_t member : members_) {
      user::User* standing = FindUser(member);
      if (standing != nullptr && standing->field() != nullptr &&
          lives.IsLivesField(standing->field()->field_id())) {
        lives.SendDisplay(*standing);
      }
    }
    return;
  }
  user::User* inside = FindUser(character_id);
  if (inside != nullptr && inside->field() != nullptr &&
      inside->field()->field_id() == field_id) {
    lives.SendDisplay(*inside);
  }
}

bool FieldInstance::IsLivesField(const int32_t field_id) const {
  return lives_ && lives_->IsLivesField(field_id);
}

bool FieldInstance::IsOutOfLivesIn(const uint32_t character_id,
                                   const int32_t field_id) const {
  return lives_ && lives_->IsLivesField(field_id) &&
         lives_->IsOutOfLives(character_id);
}

int32_t FieldInstance::LivesLeft(const uint32_t character_id) const {
  return lives_ ? lives_->LivesLeft(character_id) : 0;
}

int32_t FieldInstance::Deaths(const uint32_t character_id) const {
  return lives_ ? lives_->Deaths(character_id) : 0;
}

std::optional<int64_t> FieldInstance::EncounterParam(
    const std::string_view key) const {
  const auto found = std::ranges::find(
      config_.encounter_params, key,
      [](const std::pair<std::string, int64_t>& param) -> std::string_view {
        return param.first;
      });
  if (found == config_.encounter_params.end()) {
    return std::nullopt;
  }
  return found->second;
}

std::optional<int32_t> FieldInstance::DeathReturnOverride(
    const int32_t field_id) const {
  const auto found = std::ranges::find(config_.death_returns, field_id,
                                       &InstanceDeathReturn::field_id);
  if (found == config_.death_returns.end()) {
    return std::nullopt;
  }
  return found->return_field_id;
}

void FieldInstance::CheckLivesGone() {
  if (!lives_check_pending_) {
    return;
  }
  lives_check_pending_ = false;
  if (!lives_ || lives_gone_ || !open()) {
    return;
  }
  size_t members_inside = 0;
  bool living_member_inside = false;
  for (const user::User* user : users()) {
    const uint32_t character_id = user->character_id();
    if (!IsMember(character_id)) {
      continue;
    }
    if (!lives_->IsOutOfLives(character_id)) {
      lives_gone_awaits_revive_ = false;
      return;
    }
    ++members_inside;
    living_member_inside = living_member_inside || !user->dead();
  }
  if (members_inside == 0 && !lives_gone_awaits_revive_) {
    return;
  }
  if (members_inside > 0 && !living_member_inside) {
    if (!lives_gone_awaits_revive_) {
      util::LogInfo(
          "[Instance {}] {}: every member inside is out of lives, closing once "
          "the dead revive",
          id_, config_.name);
    }
    lives_gone_awaits_revive_ = true;
    lives_check_pending_ = true;
    return;
  }
  lives_gone_ = true;
  util::LogInfo("[Instance {}] {}: every member inside is out of lives", id_,
                config_.name);
  if (owner_ == nullptr) {
    Finish(FieldInstanceEndReason::kFinished);
    return;
  }
  try {
    owner_->OnLivesGone(*this);
  } catch (const std::exception& error) {
    util::LogError("[Instance {}] {}: onLivesGone threw: {}", id_, config_.name,
                   error.what());
    Finish(FieldInstanceEndReason::kScriptError);
  }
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
  if (config_.whole_party_at_entry) {
    members_ = config_.whole_party_at_entry->roster;
  }
  if (config_.party_quest != nullptr) {
    config_.show_clock = config_.party_quest->show_clock;
    party_quest_ = std::make_unique<PartyQuestRun>(config_.party_quest,
                                                   config_.party_quest_start);
  } else if (config_.scale_mobs_by_creator) {
    creator_mob_scaler_.emplace(
        std::clamp(config_.creator_mob_level, constants::kMinChangeableMobLevel,
                   constants::kMaxChangeableMobLevel),
        mob::ChangeableMobModifiers{
            .lowest_row_level = constants::kMinChangeableMobLevel});
  }
  if (config_.time_limit) {
    SetTimeLimit(*config_.time_limit, now);
  }
  if (config_.lives) {
    lives_.emplace(*config_.lives);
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

bool FieldInstance::AddMember(const uint32_t character_id,
                              const bool prepared_entry) {
  if (!open()) {
    return false;
  }
  if (IsMember(character_id)) {
    return true;
  }
  if (config_.whole_party_at_entry ||
      members_.size() >= kMaxFieldInstanceMembers ||
      (config_.shared_room &&
       members_.size() >= config_.shared_room->capacity) ||
      (party_quest_ && party_quest_->definition().prepared_entry &&
       !prepared_entry)) {
    return false;
  }
  members_.push_back(character_id);
  return true;
}

void FieldInstance::BindCreatorParty(const uint32_t party_id) {
  if (!creator_party_id_) {
    creator_party_id_ = party_id;
  }
}

void FieldInstance::RemoveMember(const uint32_t character_id) {
  if (std::erase(members_, character_id) > 0 && lives_) {
    lives_check_pending_ = true;
  }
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
  if (Encounter* encounter = running_encounter()) {
    encounter->OnFieldCreated(*field);
  }
  if (party_quest_ != nullptr) {
    field->mob_pool().set_mob_scaler(party_quest_->mob_scaler());
    if (PartyQuestRules* rules = party_quest_->rules()) {
      rules->PrepareField(*field);
    }
  } else if (creator_mob_scaler_) {
    field->mob_pool().set_mob_scaler(&*creator_mob_scaler_);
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

Encounter* FieldInstance::reactor_encounter() const {
  if (Encounter* running = running_encounter()) {
    return running;
  }
  return encounter_ != nullptr && encounter_->ended() && encounter_cleared() &&
                 open() && encounter_->KeepsReactorHooksAfterClear()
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
    encounter_->OnFieldCreated(*field);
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
  Encounter* encounter = reactor_encounter();
  if (encounter == nullptr) {
    return false;
  }
  EncounterContext context(*this, now);
  const bool accepted = encounter->OnSignal(
      context, kScriptEncounterSignalSource, field_id, signal, value);
  static_cast<void>(DrainEncounterActions(now));
  return accepted;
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
          encounter_result_ = body.result;
          util::LogInfo("[Instance {}] {}: encounter {} ended, {}", id_,
                        config_.name, encounter_name,
                        EncounterResultName(body.result));
          if (body.result == EncounterResult::kCleared &&
              config_.boss_entry != nullptr) {
            boss::CreditBossClear(*this, *config_.boss_entry);
          }
          events_.emplace_back(InstanceEncounterEnded{.result = body.result});
        } else if constexpr (std::is_same_v<T, EncounterWarp>) {
          QueueWarp(InstanceWarp{.character_id = body.character_id,
                                 .field_id = body.field_id,
                                 .portal = body.portal,
                                 .inside = body.inside,
                                 .living_only = body.living_only,
                                 .from_field_id = body.from_field_id,
                                 .carry_dead = body.carry_dead});
        } else if constexpr (std::is_same_v<T, EncounterRefuseTransfer>) {
          if (user::User* user = FindUser(body.character_id)) {
            user->socket().SendPacket(
                net::packets::field::TransferFieldReqIgnored(body.code));
          }
        } else if constexpr (std::is_same_v<T, EncounterFieldEffect>) {
          const net::OutPacket packet = EncounterEffectPacket(body.effect);
          const auto* bgm_change = std::get_if<EncounterBgm>(&body.effect);
          for (const std::unique_ptr<Field>& field : fields_) {
            if (body.field_id == 0 || field->field_id() == body.field_id) {
              field->user_pool().Broadcast(packet);
              if (bgm_change != nullptr) {
                field->SetKeptBgm(bgm_change->keep ? bgm_change->path
                                                   : std::string_view());
              }
            }
          }
        } else if constexpr (std::is_same_v<T, EncounterFieldValue>) {
          const net::OutPacket packet = EncounterFieldValuePacket(body);
          for (const std::unique_ptr<Field>& field : fields_) {
            if (body.field_id != 0 && field->field_id() != body.field_id) {
              continue;
            }
            if (body.character_id == 0) {
              field->user_pool().Broadcast(packet);
            } else if (user::User* user =
                           field->user_pool().Find(body.character_id)) {
              user->socket().SendPacket(packet);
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
            } else if (EncounterNoticeBuildable(body.notice)) {
              field->user_pool().Broadcast(EncounterNoticePacket(body));
            } else {
              refuse("a notice with no builder", body.field_id);
            }
          }
        } else if constexpr (std::is_same_v<T, EncounterReviveUsers>) {
          for (const std::unique_ptr<Field>& field : fields_) {
            if (body.field_id == 0 || field->field_id() == body.field_id) {
              static_cast<void>(field->ReviveDeadUsersInPlace(now));
            }
          }
        } else if constexpr (std::is_same_v<T, EncounterCloseEntry>) {
          CloseSharedRoomEntry();
        } else if constexpr (std::is_same_v<T, EncounterOutsideBusy>) {
          SetOutsideBusy(body.busy);
        } else if constexpr (std::is_same_v<T, EncounterAdjustTimeLimit>) {
          AdjustTimeLimit(body.delta_seconds, body.cap_seconds, now);
        } else if constexpr (std::is_same_v<T, EncounterForceUserDeaths>) {
          const size_t count = std::min(body.count, body.field_ids.size());
          for (const int32_t field_id :
               std::span(body.field_ids).first(count)) {
            if (Field* field = FindEncounterField(field_id)) {
              static_cast<void>(field->ForceUserDeaths(body.effect, now));
            } else if (!Contains(field_id)) {
              refuse("ForceUserDeaths", field_id);
            }
          }
        } else {
          Field* field = FindEncounterField(body.field_id);
          if (field == nullptr) {
            refuse("action", body.field_id);
            return;
          }
          if constexpr (std::is_same_v<T, EncounterSpawnMob>) {
            if (!field->SpawnMobWithAppearOption(
                    body.template_id, body.x, body.y, body.appear, body.max_hp,
                    body.appear_option, body.traits, body.hp)) {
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
          } else if constexpr (std::is_same_v<T, EncounterReleaseVampDeath>) {
            static_cast<void>(field->ReleaseVampDeathBindings(now));
          } else if constexpr (std::is_same_v<T, EncounterNpcShow>) {
            const npc::Npc* shown =
                field->npc_pool().FindByTemplate(body.template_id);
            npc::Npc* npc = shown == nullptr
                                ? nullptr
                                : field->npc_pool().Find(shown->object_id());
            if (npc == nullptr) {
              refuse(std::format("NpcShow {}", body.template_id),
                     body.field_id);
              return;
            }
            const npc::NpcView view{.view = body.view,
                                    .name_tag = body.name_tag};
            npc->set_view(view);
            field->user_pool().Broadcast(
                net::packets::npc_pool::NpcViewOrHide(npc->object_id(), view));
          } else if constexpr (std::is_same_v<T, EncounterSpawnNpc>) {
            const ScriptNpcSpawn spawn{.template_id = body.template_id,
                                       .x = body.x,
                                       .y = body.y,
                                       .flip = body.flip};
            if (!field->npc_pool().Add(field->field_template(), spawn,
                                       field->user_pool())) {
              refuse(std::format("SpawnNpc {}", body.template_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterRemoveNpc>) {
            size_t removed = 0;
            while (removed < kMaxEncounterNpcRemovals) {
              const npc::Npc* npc =
                  field->npc_pool().FindByTemplate(body.template_id);
              if (npc == nullptr || !field->npc_pool().Remove(
                                        npc->object_id(), field->user_pool())) {
                break;
              }
              ++removed;
            }
            if (removed == 0) {
              refuse(std::format("RemoveNpc {}", body.template_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterCreateObtacleAtoms>) {
            const size_t count = std::min(body.count, body.atoms.size());
            if (count == 0 ||
                field->CreateObstacleAtoms(std::span(body.atoms).first(count),
                                           now) != count) {
              refuse(std::format("CreateObtacleAtoms of {}", count),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterClearObtacleAtoms>) {
            field->ClearObstacleAtoms();
          } else if constexpr (std::is_same_v<T, EncounterDebuffObjOn>) {
            if (!ApplyEncounterDebuffObjOn(*field, body, now)) {
              refuse(std::format("DebuffObjOn of {}", body.count),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterDebuffObjOff>) {
            field->DebuffObjOff();
          } else if constexpr (std::is_same_v<T, EncounterSetMobZone>) {
            if (!field->SetMobZone(body.mob_id, body.zone)) {
              refuse(std::format("SetMobZone {} {}", body.mob_id, body.zone),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterApplyUserDisease>) {
            ApplyEncounterUserDisease(*field, body, now);
          } else if constexpr (std::is_same_v<T, EncounterSetMobController>) {
            if (!field->SetMobController(body.mob_id, body.character_id,
                                         now + body.pin, now)) {
              refuse(std::format("SetMobController {} {}", body.mob_id,
                                 body.character_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterNpcEnable>) {
            if (!field->SetNpcEnabled(body.template_id, body.enabled)) {
              refuse(std::format("NpcEnable {}", body.template_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterDropItem>) {
            if (!field->DropReactorItem(body.item_id, body.count, body.x,
                                        body.y, 0, body.owner, now)) {
              refuse(std::format("DropItem {}", body.item_id), body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterDropReactorReward>) {
            if (!field->DropReactorReward(body.reactor_id, 0, now)) {
              refuse(std::format("DropReactorReward {}", body.reactor_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterShowMobHpTag>) {
            if (!field->ShowMobHpTag(body.mob_id)) {
              refuse(std::format("ShowMobHpTag {}", body.mob_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterCancelUserDisease>) {
            static_cast<void>(
                field->CancelUserDisease(body.character_id, body.skill, now));
          } else if constexpr (std::is_same_v<T, EncounterSetReactorState>) {
            if (!field->SetReactorStateByName(body.name, body.state)) {
              refuse(
                  std::format("SetReactorState {} {}", body.name, body.state),
                  body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterSetQuestRecord>) {
            if (field->SetQuestRecordOfUsers(body.character_id, body.quest,
                                             body.value) == 0) {
              refuse(std::format("SetQuestRecord {} of {}", body.quest,
                                 body.character_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterCreditMobKill>) {
            if (field->CreditQuestMobKillOfUsers(body.template_id) == 0) {
              refuse(std::format("CreditMobKill {}", body.template_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterBlowWeather>) {
            field->BlowWeather(body.item_id, body.text,
                               std::chrono::milliseconds(body.duration_ms));
          } else if constexpr (std::is_same_v<T, EncounterSmartMobNotice>) {
            field->SendSmartMobNotice(body.text);
          } else if constexpr (std::is_same_v<T,
                                              EncounterCreateFallingCatchers>) {
            if (field->CreateFallingCatchers(
                    body.effect,
                    std::span<const FallingCatcherPoint>(body.points.data(),
                                                         body.count),
                    body.hit, now) == 0) {
              refuse(std::format("CreateFallingCatchers {}", body.effect),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterSetMobAttackBlock>) {
            if (!field->SetMobAttackBlock(body.mob_id, body.attack_mask, now)) {
              refuse(std::format("SetMobAttackBlock {}", body.mob_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterForceMobAttack>) {
            if (!field->ForceMobAttack(body.mob_id, body.attack_index, now)) {
              refuse(std::format("ForceMobAttack {} index {}", body.mob_id,
                                 body.attack_index),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterForcedMobAction>) {
            if (!field->PlayMobForcedAction(body.mob_id)) {
              refuse(std::format("ForcedMobAction {}", body.mob_id),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterMobSkillAction>) {
            if (!field->PlayMobSkillAction(body.mob_id, body.skill,
                                           body.level)) {
              refuse(std::format("MobSkillAction {} skill {} level {}",
                                 body.mob_id, body.skill, body.level),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterOpenTimerGauge>) {
            if (!field->OpenTimerGauge(body.total_ms, now)) {
              refuse(std::format("OpenTimerGauge {} ms", body.total_ms),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterCloseTimerGauge>) {
            field->CloseTimerGauge();
          } else if constexpr (std::is_same_v<T, EncounterSetObjectState>) {
            if (!field->SetObjectState(body.name, body.state)) {
              refuse(std::format("SetObjectState {}", body.name),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterForgetObjectStates>) {
            field->ForgetObjectStates();
          } else if constexpr (std::is_same_v<T, EncounterBreakDownTimeZone>) {
            field->BreakDownTimeZoneTimeOut(body.mob_id);
          } else if constexpr (std::is_same_v<T, EncounterPacket>) {
            field->SendEncounterPacket(
                body.character_id,
                std::span(body.bytes).first(
                    std::min<size_t>(body.size, body.bytes.size())));
          } else if constexpr (std::is_same_v<T, EncounterMobArea>) {
            if (!field->CreateEncounterMobArea(body, now)) {
              refuse(std::format("CreateMobArea {}/{}", body.skill, body.level),
                     body.field_id);
            }
          } else if constexpr (std::is_same_v<T, EncounterRemoveMobArea>) {
            static_cast<void>(
                field->RemoveEncounterMobArea(body.mob_id, body.skill));
          } else {
            static_assert(std::is_same_v<T, EncounterMobAction>);
            field->RunMobAction(mob::MobAction{.source = body.mob_id,
                                               .behavior = encounter_name,
                                               .body = body.body},
                                now);
          }
        }
      },
      action);
}

void FieldInstance::AdjustTimeLimit(const int32_t delta_seconds,
                                    const int32_t cap_seconds,
                                    const FieldClock::time_point now) {
  if (delta_seconds == 0 || !deadline_ || *deadline_ <= now) {
    return;
  }
  const FieldClock::time_point lifetime_end = LifetimeEnd();
  const FieldClock::time_point latest =
      cap_seconds > 0
          ? std::min(now + std::chrono::seconds(cap_seconds), lifetime_end)
          : lifetime_end;
  const FieldClock::time_point earliest =
      std::min(now + kMinAdjustedTimeLimit, latest);
  const FieldClock::time_point before = *deadline_;
  deadline_ = std::clamp(before + std::chrono::seconds(delta_seconds), earliest,
                         latest);
  const int64_t shown_before =
      std::chrono::ceil<std::chrono::seconds>(before - now).count();
  const int64_t shown =
      std::chrono::ceil<std::chrono::seconds>(*deadline_ - now).count();
  util::LogDebug("[Instance {}] {}: time limit {} s -> {} s ({:+} s, cap {})",
                 id_, config_.name, shown_before, shown, delta_seconds,
                 cap_seconds);
  if (!config_.show_clock || shown <= 0 || shown == shown_before) {
    return;
  }
  const bool slow =
      delta_seconds > 0 ? kTimeAddedShowsSlowArrow : !kTimeAddedShowsSlowArrow;
  for (const std::unique_ptr<Field>& field : fields_) {
    field->ShowInstanceClockArrow(slow, now);
  }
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
  DeliverEncounterEnds();
  if (encounter_->ended()) {
    return;
  }
  MarkEncounterEnded();
  encounter_result_ = EncounterResult::kFailed;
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
  if (lives_ && lives_->IsLivesField(field_id)) {
    if (user::User* inside = FindUser(user.character_id())) {
      lives_->SendDisplay(*inside);
    }
  }
  GrantInstanceSkill(user.character_id());
  if (config_.no_familiar) {
    if (user::User* inside = FindUser(user.character_id())) {
      inside->familiars().DismissFamiliar(false);
    }
  }
  QueueEvent(InstanceUserEntered{.character_id = user.character_id(),
                                 .field_id = field_id});
}

void FieldInstance::GrantInstanceSkill(const uint32_t character_id) {
  if (!open() || granted_skills_.size() >= kMaxFieldInstanceMembers ||
      std::ranges::contains(granted_skills_, character_id,
                            &GrantedInstanceSkill::character_id)) {
    return;
  }
  user::User* inside = FindUser(character_id);
  if (inside == nullptr) {
    return;
  }
  const int32_t category =
      job::GetJobCategory(inside->character_data().character_stat().job);
  if (category <= 0 ||
      std::cmp_greater_equal(category, config_.grant_skills.size())) {
    return;
  }
  const int32_t skill_id = config_.grant_skills[static_cast<size_t>(category)];
  const bool learned_for_good = config_.grant_skills_quest != 0;
  if (skill_id == 0 ||
      inside->character_data().GetSkillRecord(skill_id) != nullptr ||
      (learned_for_good &&
       !HasCompletedGrantQuest(inside->character_data(),
                               config_.grant_skills_quest))) {
    return;
  }
  if (!inside->skills().TeachSkill(skill_id, 1, 1)) {
    util::LogWarn("[Instance {}] {}: skill {} could not be taught to {}", id_,
                  config_.name, skill_id, character_id);
    return;
  }
  if (learned_for_good) {
    return;
  }
  granted_skills_.push_back(
      GrantedInstanceSkill{.character_id = character_id, .skill_id = skill_id});
}

void FieldInstance::RevokeInstanceSkill(user::User& user) {
  const auto granted = std::ranges::find(granted_skills_, user.character_id(),
                                         &GrantedInstanceSkill::character_id);
  if (granted == granted_skills_.end()) {
    return;
  }
  const int32_t skill_id = granted->skill_id;
  granted_skills_.erase(granted);
  static_cast<void>(user.skills().RemoveSkill(skill_id));
}

void FieldInstance::OnUserLeft(const user::User& user, const int32_t field_id,
                               const FieldClock::time_point now) {
  if (user_count() == 0) {
    empty_since_ = now;
  }
  if (lives_) {
    lives_check_pending_ = true;
  }
  QueueEvent(InstanceUserLeft{.character_id = user.character_id(),
                              .field_id = field_id});
}

void FieldInstance::OnMobDied(const InstanceMobDied& mob) { QueueEvent(mob); }

void FieldInstance::OnDefenseEnded(const InstanceDefenseEnded& defense) {
  QueueEvent(defense);
}

void FieldInstance::OnReactorChanged(const InstanceReactorChanged& reactor) {
  QueueEvent(reactor);
}

void FieldInstance::DeliverEncounterReactorChange(
    const InstanceReactorChanged& reactor, const FieldClock::time_point now) {
  Encounter* encounter = reactor_encounter();
  if (encounter == nullptr) {
    return;
  }
  EncounterContext context(*this, now);
  encounter->OnReactorChanged(
      context, EncounterReactorEvent{.field_id = reactor.field_id,
                                     .template_id = reactor.template_id,
                                     .object_id = reactor.object_id,
                                     .name = reactor.name,
                                     .character_id = reactor.character_id,
                                     .old_state = reactor.old_state,
                                     .state = reactor.state,
                                     .x = reactor.x,
                                     .y = reactor.y,
                                     .destroyed = reactor.destroyed,
                                     .broken = reactor.broken});
}

bool FieldInstance::QueuePartyQuestRequest(InstancePartyQuestRequest request) {
  if (party_quest_ == nullptr || !open() ||
      events_.size() >= kMaxQueuedInstanceEvents) {
    return false;
  }
  events_.emplace_back(std::move(request));
  return true;
}

bool FieldInstance::QueueSignal(PartyQuestSignal signal) {
  InstancePartyQuestRequest request;
  request.kind = PartyQuestRequestKind::kSignal;
  request.signal = std::move(signal);
  if (party_quest_ != nullptr) {
    return QueuePartyQuestRequest(std::move(request));
  }
  if (owner_ == nullptr || !open() ||
      events_.size() >= kMaxQueuedInstanceEvents) {
    return false;
  }
  events_.emplace_back(std::move(request));
  return true;
}

bool FieldInstance::QueueShooterEnded(const uint32_t character_id,
                                      const ShooterOutcome outcome) {
  if (!HandlesShooterOutcomes() ||
      events_.size() >= kMaxQueuedInstanceEvents) {
    return false;
  }
  events_.emplace_back(
      InstanceShooterEnded{.character_id = character_id, .outcome = outcome});
  return true;
}

bool FieldInstance::HandlesShooterOutcomes() const {
  return owner_ != nullptr && open() && owner_->HasShooterHook();
}

bool FieldInstance::ReportsReactorChanges() const {
  return party_quest_ != nullptr ||
         (owner_ != nullptr && owner_->HasReactorHooks());
}

void FieldInstance::OnMemberLeaving(user::User& user) {
  if (encounter_ != nullptr) {
    encounter_->OnMemberLeaving(user);
  }
  CancelLeavingUserDiseases(user);
  RevokeInstanceSkill(user);
  user.summoned().RemoveFollowers();
  if (owner_ != nullptr) {
    owner_->OnMemberLeaving(*this, user);
  }
  if (party_quest_ != nullptr) {
    party_quest_->OnMemberLeaving(*this, user);
  }
  if (config_.whole_party_at_entry || config_.shared_room) {
    RemoveMember(user.character_id());
    if (members_.empty()) {
      Finish(FieldInstanceEndReason::kEmpty);
    }
  }
}

void FieldInstance::CancelLeavingUserDiseases(const user::User& user) const {
  Field* field = user.field();
  if (field == nullptr || field->instance() != this) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  for (const int32_t skill : config_.clear_diseases) {
    static_cast<void>(
        field->CancelUserDisease(user.character_id(), skill, now));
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

std::optional<FieldClock::time_point> FieldInstance::clock_end_in(
    const int32_t field_id) const {
  const bool hidden_in_field =
      config_.party_quest != nullptr &&
      std::ranges::any_of(config_.party_quest->stages,
                          [field_id](const PartyQuestStage& stage) {
                            return stage.field_id == field_id &&
                                   !stage.show_clock;
                          });
  return hidden_in_field ? std::nullopt : clock_end();
}

void FieldInstance::SetTimeLimit(const std::chrono::seconds limit,
                                 const FieldClock::time_point now) {
  deadline_ = std::min(now + std::max(limit, {}), LifetimeEnd());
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

std::optional<SharedRoomBlock> FieldInstance::SharedRoomRefusal() const {
  if (entry_closed_) {
    return SharedRoomBlock::kBusy;
  }
  if (config_.shared_room && members_.size() >= config_.shared_room->capacity) {
    return SharedRoomBlock::kFull;
  }
  return std::nullopt;
}

void FieldInstance::CloseSharedRoomEntry() {
  if (entry_closed_) {
    return;
  }
  entry_closed_ = true;
  util::LogInfo("[Instance {}] {}: entry closed with {} members", id_,
                config_.name, members_.size());
}

void FieldInstance::SetOutsideBusy(const bool busy) {
  if (!open() || !config_.outside_reactors || busy == outside_busy_) {
    return;
  }
  outside_busy_ = busy;
  ApplyOutsideReactors(busy);
}

void FieldInstance::ShowOutsideReactors(Field& field, const bool busy) const {
  if (!config_.outside_reactors) {
    return;
  }
  const InstanceOutsideReactors& outside = *config_.outside_reactors;
  const int32_t state = busy ? outside.busy : outside.idle;
  for (const std::string& name : outside.names) {
    if (!field.SetReactorStateByName(name, state)) {
      util::LogWarn(
          "[Instance {}] {}: outside reactor '{}' in field {} took no state "
          "{}",
          id_, config_.name, name, field.field_id(), state);
    }
  }
}

void FieldInstance::ApplyOutsideReactors(const bool busy) const {
  if (!config_.outside_reactors) {
    return;
  }
  const FieldKey outside_key{.field_id = config_.outside_reactors->field_id,
                             .instance = kSharedInstance};
  if (Field* field = manager_->Find(outside_key)) {
    ShowOutsideReactors(*field, busy);
  }
}

void FieldInstance::Finish(const FieldInstanceEndReason reason) {
  if (!open()) {
    return;
  }
  ending_ = Ending{.reason = reason};
  util::LogInfo("[Instance {}] {} closing: {} ({} users inside)", id_,
                config_.name, FieldInstanceEndReasonName(reason), user_count());
  if (outside_busy_) {
    outside_busy_ = false;
    ApplyOutsideReactors(false);
  }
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
    CheckLivesGone();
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
  } else if (now >= LifetimeEnd()) {
    Finish(FieldInstanceEndReason::kMaxLifetime);
  } else if (user_count() == 0 &&
             now - empty_since_ >= kFieldInstanceEmptyGrace) {
    Finish(FieldInstanceEndReason::kEmpty);
  }
}

FieldClock::time_point FieldInstance::LifetimeEnd() const {
  if (config_.shared_room) {
    return FieldClock::time_point::max();
  }
  return created_ + kFieldInstanceMaxLifetime;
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
        } else if constexpr (std::is_same_v<T, InstanceDefenseEnded>) {
          owner_->OnDefenseEnd(*this, value);
        } else if constexpr (std::is_same_v<T, InstanceTimerFired>) {
          owner_->OnTimer(*this, value.name);
        } else if constexpr (std::is_same_v<T, InstanceReactorChanged>) {
          owner_->OnReactorHit(*this, value);
          if (value.destroyed && open()) {
            owner_->OnReactorDestroy(*this, value);
          }
        } else if constexpr (std::is_same_v<T, InstancePartyQuestRequest>) {
          if (party_quest_ == nullptr &&
              value.kind == PartyQuestRequestKind::kSignal) {
            owner_->OnSignal(*this, value.signal);
          }
        } else if constexpr (std::is_same_v<T, InstanceShooterEnded>) {
          owner_->OnShooter(*this, value.character_id, value.outcome);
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
      if (warp.living_only && IsDeadOrDoomed(*user)) {
        continue;
      }
      if (warp.from_field_id != 0 &&
          (user->field() == nullptr ||
           user->field()->field_id() != warp.from_field_id)) {
        continue;
      }
      const util::ScopedValue<uint32_t> carrying(
          carrying_dead_character_,
          warp.carry_dead && user->dead() ? user->character_id() : 0);
      WarpUser(*user, target, now);
    }
  }
}

bool FieldInstance::IsDeadOrDoomed(const user::User& user) {
  return user.dead() || user.combat().pending_onekill().has_value();
}

void FieldInstance::ExitUser(user::User& user,
                             const FieldClock::time_point now) {
  if (user.field() != nullptr && user.field()->instance() == this) {
    WarpUser(user, ExitTarget(), now);
  }
}

std::optional<TransferTarget> FieldInstance::RouteEncounterPortal(
    const user::User& user, const wz::Portal& portal,
    const FieldClock::time_point now) {
  Encounter* encounter = running_encounter();
  const Field* field = user.field();
  if (encounter == nullptr || field == nullptr || field->instance() != this ||
      !IsMember(user.character_id())) {
    return std::nullopt;
  }
  EncounterContext context(*this, now);
  const std::optional<EncounterPortalRoute> route = encounter->RoutePortal(
      context, user.character_id(), field->field_id(), portal);
  static_cast<void>(DrainEncounterActions(now));
  if (!route || !Contains(route->field_id)) {
    return std::nullopt;
  }
  TransferTarget target;
  target.field_id = route->field_id;
  target.portal = route->portal;
  target.instance = id_;
  return target;
}

std::optional<TransferTarget> FieldInstance::RouteRequestedTransfer(
    const user::User& user, const int32_t requested_field,
    const FieldClock::time_point now) {
  Encounter* encounter = running_encounter();
  const Field* field = user.field();
  if (encounter == nullptr || field == nullptr || field->instance() != this ||
      !IsMember(user.character_id())) {
    return std::nullopt;
  }
  EncounterContext context(*this, now);
  const std::optional<EncounterPortalRoute> route =
      encounter->RouteTransferRequest(context, user.character_id(),
                                      field->field_id(), requested_field);
  static_cast<void>(DrainEncounterActions(now));
  if (!route || !Contains(route->field_id)) {
    return std::nullopt;
  }
  TransferTarget target;
  target.field_id = route->field_id;
  target.portal = route->portal;
  target.instance = id_;
  return target;
}

void FieldInstance::WarpUser(user::User& user, TransferTarget target,
                             const FieldClock::time_point now) {
  const bool revive = (config_.revive_on_warp || !open()) && user.dead();
  if (revive) {
    target.revive = true;
    user.combat().Revive();
  }
  if (manager_->TransferUser(user, target, now) && revive &&
      user.field() != nullptr) {
    user.socket().SendPacket(net::packets::user::UserRespawn(
        user.character_id(), net::packets::user::UserRespawnResult::kRevived));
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
    WarpUser(*user, exit, now);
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

bool SyncInstanceGrantedSkills(
    character::CharacterData& data,
    const std::span<const InstanceGrantSkillSet> skill_sets) {
  const int32_t category = job::GetJobCategory(data.character_stat().job);
  bool changed = false;
  for (const InstanceGrantSkillSet& set : skill_sets) {
    const bool learned = set.learned_with_quest != 0 &&
                         HasCompletedGrantQuest(data, set.learned_with_quest);
    for (size_t index = 0; index < set.skills.size(); ++index) {
      const int32_t skill_id = set.skills[index];
      if (skill_id == 0) {
        continue;
      }
      const bool keeps = learned && std::cmp_equal(index, category);
      const bool holds = data.GetSkillRecord(skill_id) != nullptr;
      if (keeps && !holds) {
        data.SetSkillRecord(
            {.skill_id = skill_id, .level = 1, .master_level = 1});
        changed = true;
      } else if (!keeps && holds) {
        changed = data.RemoveSkillRecord(skill_id) || changed;
      }
    }
  }
  return changed;
}

}  // namespace lonems::game::field
