#include "game/evolving/evolving_entry.h"

#include <algorithm>
#include <asio/io_context.hpp>
#include <chrono>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_manager.h"
#include "game/field/party_quest/party_quest.h"
#include "net/packets/wvs_context/evolving_packet.h"
#include "script/script_engine.h"
#include "server/channel/channel_server.h"
#include "server/channel/script_conversation.h"
#include "user/inventory/user_evolving.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::evolving {
namespace {

namespace packets = net::packets::evolving;
using packets::MessageCode;
using Clock = std::chrono::steady_clock;

constexpr std::string_view kEvolvingSystemEvent = "evolving_system";
constexpr int32_t kEvolutionLab = 957000000;
constexpr size_t kMaxPendingEvolvingEntries = 32;
constexpr std::chrono::seconds kInvitationWait{10};

constexpr user::UserActivities kEvolvingEntryBlockers{
    user::UserActivity::kConversation,
    user::UserActivity::kShop,
    user::UserActivity::kTrunk,
    user::UserActivity::kTrunkMove,
    user::UserActivity::kLinkSkillRequest,
    user::UserActivity::kMiniRoom,
    user::UserActivity::kMiniRoomSave,
    user::UserActivity::kRewardBoxClaim,
    user::UserActivity::kDirectionMode,
    user::UserActivity::kInGameDirectionMode,
    user::UserActivity::kStoreBank};

struct EntryFailure {
  MessageCode code;
  std::string name;
};

bool SameParty(const world::party::PartyMembers& first,
               const world::party::PartyMembers& second) {
  return first.party_id == second.party_id &&
         first.leader_id == second.leader_id &&
         first.character_ids == second.character_ids;
}

std::string_view MemberName(const user::User& member) {
  return member.character_data().character_stat().character_name;
}

EntryFailure MemberFailure(const bool self, const std::string_view name,
                           const MessageCode personal,
                           const MessageCode named) {
  return self ? EntryFailure{.code = personal, .name = {}}
              : EntryFailure{.code = named, .name = std::string(name)};
}

EntryFailure AdmissionFailure(const field::PartyQuestBlock& block,
                              const user::User& leader) {
  using Refusal = field::PartyQuestRefusal;
  const bool self = block.name == MemberName(leader);
  switch (block.refusal) {
    case Refusal::kLevelTooLow:
    case Refusal::kLevelTooHigh:
      return MemberFailure(self, block.name, MessageCode::kEnterFailLevel,
                           MessageCode::kEnterFailMemberLevel);
    case Refusal::kDailyLimit:
      return MemberFailure(self, block.name, MessageCode::kEnterFailDayLimit,
                           MessageCode::kEnterFailMemberDayLimit);
    case Refusal::kRequiredQuest:
      return {.code = MessageCode::kEnterFailMemberTutorialNotComplete,
              .name = block.name};
    case Refusal::kBusy:
    case Refusal::kInAnotherRun:
      return MemberFailure(self, block.name, MessageCode::kEnterFailBusy,
                           MessageCode::kEnterFailMemberBusy);
    case Refusal::kAlreadyRunning:
      return {.code = MessageCode::kEnterFailAlreadyCount, .name = {}};
    case Refusal::kNoParty:
    case Refusal::kNotLeader:
      return {.code = MessageCode::kEnterFailIsNotBoss, .name = {}};
    case Refusal::kNotInEntryField:
      return {.code = MessageCode::kEnterFailEnterField, .name = {}};
    case Refusal::kWholeParty:
      return {.code = MessageCode::kEnterFailNoUser, .name = {}};
    case Refusal::kTooFew:
    case Refusal::kTooMany:
      return {.code = MessageCode::kEnterFailMemberChange, .name = {}};
    case Refusal::kChannelFull:
      return {.code = MessageCode::kEnterFailFull, .name = {}};
    default:
      return {.code = MessageCode::kEnterFailUnknown, .name = {}};
  }
}

std::expected<field::PartyQuestAdmission, EntryFailure> CheckEntry(
    server::ChannelServer& server, user::User& leader, const bool party_mode,
    const Circuit& circuit) {
  const auto& manager = server.field_manager();
  const auto definition =
      manager.script_engine().FindPartyQuest(kEvolvingSystemEvent);
  if (!definition || !definition->prepared_entry) {
    return std::unexpected(EntryFailure{
        .code = MessageCode::kEnterFailInvalidDataSvr, .name = {}});
  }
  const auto* lab = leader.field();
  if (lab == nullptr || lab->field_id() != kEvolutionLab ||
      lab->instance() != nullptr) {
    return std::unexpected(
        EntryFailure{.code = MessageCode::kEnterFailEnterField, .name = {}});
  }
  if (leader.dead()) {
    return std::unexpected(
        EntryFailure{.code = MessageCode::kEnterFailIsDead, .name = {}});
  }
  const auto& party = leader.party().party_members();
  const bool has_other =
      std::ranges::any_of(party.character_ids, [&leader](const uint32_t id) {
        return id != 0 && id != leader.character_id();
      });
  if (party_mode != has_other ||
      (party.party_id != 0 && party.leader_id != leader.character_id())) {
    return std::unexpected(
        EntryFailure{.code = MessageCode::kEnterFailIsNotBoss, .name = {}});
  }
  if (GetCircuit(leader.character_data()) != circuit ||
      !CheckCircuitCoreValid(leader.character_data(), circuit)) {
    return std::unexpected(EntryFailure{
        .code = MessageCode::kEnterFailInvalidCircuit, .name = {}});
  }
  for (const uint32_t id : party.character_ids) {
    if (id == 0 || id == leader.character_id()) {
      continue;
    }
    const auto* member = server.FindUser(id);
    if (member == nullptr || member->state() != user::UserState::kInField) {
      return std::unexpected(
          EntryFailure{.code = MessageCode::kEnterFailNoUser, .name = {}});
    }
    if (member->field() != lab) {
      return std::unexpected(
          EntryFailure{.code = MessageCode::kEnterFailMemberEnterField,
                       .name = std::string(MemberName(*member))});
    }
    if (!SameParty(member->party().party_members(), party)) {
      return std::unexpected(EntryFailure{
          .code = MessageCode::kEnterFailMemberChange, .name = {}});
    }
    if (member->dead()) {
      return std::unexpected(
          EntryFailure{.code = MessageCode::kEnterFailMemberIsDead,
                       .name = std::string(MemberName(*member))});
    }
  }
  const auto admission =
      field::CheckPartyQuestEntry(*definition, leader, manager, {});
  if (!admission) {
    return std::unexpected(AdmissionFailure(admission.error(), leader));
  }
  for (const user::User* member : admission->users()) {
    if (member->Busy(kEvolvingEntryBlockers)) {
      return std::unexpected(MemberFailure(
          member == &leader, MemberName(*member), MessageCode::kEnterFailBusy,
          MessageCode::kEnterFailMemberBusy));
    }
  }
  if (manager.instances().size() >= field::kMaxFieldInstances) {
    return std::unexpected(
        EntryFailure{.code = MessageCode::kEnterFailFull, .name = {}});
  }
  return *admission;
}

void SendEntryFailure(const user::User& leader, const EntryFailure& failure,
                      const bool unlock) {
  leader.socket().SendPacket(
      packets::EntryMessage(failure.code, unlock, failure.name));
  util::LogInfo("[Evolving] entry refused for {}: {} {}", leader.character_id(),
                std::to_underlying(failure.code), failure.name);
}

}  // namespace

EvolvingEntry::EvolvingEntry(server::ChannelServer& server)
    : server_(server), timer_(server.game_context()) {}

bool EvolvingEntry::Invitation::Has(const uint32_t character_id) const {
  return character_id == leader_id ||
         std::ranges::contains(party.character_ids, character_id);
}

void EvolvingEntry::TryEnter(user::User& user, const uint32_t character_id,
                             const bool party_mode) {
  if (character_id != user.character_id()) {
    SendEntryFailure(user, {.code = MessageCode::kEnterFailUnknown, .name = {}},
                     true);
    return;
  }
  const auto& party = user.party().party_members();
  if (std::ranges::any_of(entries_, [&](const Invitation& entry) {
        return entry.Has(character_id) ||
               (party.party_id != 0 && party.party_id == entry.party.party_id);
      })) {
    SendEntryFailure(
        user, {.code = MessageCode::kEnterFailAlreadyCount, .name = {}}, true);
    return;
  }
  if (entries_.size() >= kMaxPendingEvolvingEntries) {
    SendEntryFailure(user, {.code = MessageCode::kEnterFailFull, .name = {}},
                     true);
    return;
  }
  const Circuit circuit = GetCircuit(user.character_data());
  const auto admission = CheckEntry(server_, user, party_mode, circuit);
  if (!admission) {
    SendEntryFailure(user, admission.error(), true);
    return;
  }
  for (const user::User* member : admission->users().subspan(1)) {
    if (std::ranges::any_of(entries_, [member](const Invitation& entry) {
          return entry.Has(member->character_id());
        })) {
      SendEntryFailure(user,
                       {.code = MessageCode::kEnterFailMemberBusy,
                        .name = std::string(MemberName(*member))},
                       true);
      return;
    }
  }
  entries_.push_back({.leader_id = character_id,
                      .party = party,
                      .circuit = circuit,
                      .deadline = Clock::now() + kInvitationWait});
  const auto snapshot = packets::TryEnter(circuit);
  for (const user::User* member : admission->users()) {
    member->socket().SendPacket(snapshot);
    member->socket().SendPacket(packets::CountForEnter(member == &user));
  }
  user.socket().SendPacket(
      packets::EntryMessage(MessageCode::kEnterConfirm, true));
  util::LogInfo("[Evolving] {} invited {} member(s)", character_id,
                admission->count);
  Schedule();
}

void EvolvingEntry::Close(const Invitation& entry,
                          const user::User* canceller) const {
  const auto close = packets::CancelEnter();
  const auto notify = [&](const uint32_t id) {
    if (const auto* member = server_.FindUser(id);
        member != nullptr && member->state() == user::UserState::kInField) {
      member->socket().SendPacket(close);
      if (canceller != nullptr) {
        member->socket().SendPacket(
            packets::EntryMessage(MessageCode::kEnterFailMemberRequestCancel,
                                  false, MemberName(*canceller)));
      }
    }
  };
  notify(entry.leader_id);
  for (const uint32_t id : entry.party.character_ids) {
    if (id != 0 && id != entry.leader_id) {
      notify(id);
    }
  }
}

void EvolvingEntry::Cancel(const user::User& user) {
  const auto found = std::ranges::find_if(
      entries_,
      [&](const Invitation& entry) { return entry.Has(user.character_id()); });
  if (found == entries_.end() || Clock::now() >= found->deadline) {
    return;
  }
  Close(*found, &user);
  util::LogInfo("[Evolving] {} cancelled {}'s invitation", user.character_id(),
                found->leader_id);
  entries_.erase(found);
}

void EvolvingEntry::OnLeave(const uint32_t character_id) {
  const auto found = std::ranges::find_if(
      entries_,
      [&](const Invitation& entry) { return entry.Has(character_id); });
  if (found == entries_.end()) {
    return;
  }
  Close(*found, nullptr);
  if (const auto* leader = server_.FindUser(found->leader_id)) {
    SendEntryFailure(*leader,
                     {.code = MessageCode::kEnterFailMemberChange, .name = {}},
                     false);
  }
  entries_.erase(found);
}

void EvolvingEntry::OnFieldChanged(const user::User& user) {
  const auto* field = user.field();
  if (!entries_.empty() &&
      (field == nullptr || field->field_id() != kEvolutionLab ||
       field->instance() != nullptr)) {
    OnLeave(user.character_id());
  }
}

void EvolvingEntry::OnPartyChanged(const user::User& user) {
  if (std::ranges::any_of(entries_, [&](const Invitation& entry) {
        return entry.Has(user.character_id()) &&
               !SameParty(user.party().party_members(), entry.party);
      })) {
    OnLeave(user.character_id());
  }
}

void EvolvingEntry::Finish(const Invitation& entry) {
  auto* leader = server_.FindUser(entry.leader_id);
  if (leader == nullptr || leader->state() != user::UserState::kInField) {
    Close(entry, nullptr);
    return;
  }
  const bool party_mode = std::ranges::any_of(
      entry.party.character_ids,
      [&](const uint32_t id) { return id != 0 && id != entry.leader_id; });
  if (!SameParty(leader->party().party_members(), entry.party)) {
    Close(entry, nullptr);
    SendEntryFailure(*leader,
                     {.code = MessageCode::kEnterFailMemberChange, .name = {}},
                     false);
    return;
  }
  const auto admission =
      CheckEntry(server_, *leader, party_mode, entry.circuit);
  if (!admission) {
    Close(entry, nullptr);
    SendEntryFailure(*leader, admission.error(), false);
    return;
  }
  const server::PreparedPartyQuestEntry prepared{
      .options = entry.circuit,
      .mob_level = leader->character_data().character_stat().level,
      .consume = [&] {
        return leader->evolving().ConsumeCircuitCores(entry.circuit);
      }};
  if (!server::StartEvent(server_, *leader, kEvolvingSystemEvent, std::nullopt,
                          true,
                          {.stage = std::nullopt, .prepared = &prepared})) {
    Close(entry, nullptr);
    SendEntryFailure(
        *leader, {.code = MessageCode::kEnterFailUnknown, .name = {}}, false);
    return;
  }
  util::LogInfo("[Evolving] {} entered with {} member(s)", entry.leader_id,
                admission->count);
}

void EvolvingEntry::Schedule() {
  if (waiting_ || entries_.empty()) {
    return;
  }
  waiting_ = true;
  timer_.expires_at(entries_.front().deadline);
  timer_.async_wait([this](const asio::error_code& error) {
    waiting_ = false;
    if (error) {
      return;
    }
    const auto now = Clock::now();
    while (!entries_.empty() && entries_.front().deadline <= now) {
      const Invitation entry = entries_.front();
      entries_.erase(entries_.begin());
      Finish(entry);
    }
    Schedule();
  });
}

void EvolvingEntry::Stop() {
  entries_.clear();
  timer_.cancel();
}

}  // namespace lonems::game::evolving
