#include "server/channel/squad.h"

#include <algorithm>
#include <asio/error_code.hpp>
#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "game/boss/boss_entry.h"
#include "game/character/character_data.h"
#include "game/constants/instance/squad_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "script/script_engine.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "world/channel.h"

namespace lonems::server {

namespace {

std::optional<SquadRefusal> SquadGateRefusal(
    const std::optional<game::boss::BossEntryBlock>& blocked) {
  if (!blocked) {
    return std::nullopt;
  }
  switch (blocked->refusal) {
    case game::boss::BossEntryRefusal::kNoEntriesLeft:
      return SquadRefusal::kCooldown;
    case game::boss::BossEntryRefusal::kItemLevel:
      return SquadRefusal::kItem;
    case game::boss::BossEntryRefusal::kNotEnoughClears:
    case game::boss::BossEntryRefusal::kQuestNotAccepted:
    case game::boss::BossEntryRefusal::kQuestNotComplete:
      break;
  }
  return SquadRefusal::kQuest;
}

std::string SquadTitle(const script::SquadEvent& event) {
  return event.boss_entry != nullptr ? event.boss_entry->name : event.name;
}

std::string_view MemberName(const user::User& user) {
  return user.character_data().character_stat().character_name;
}

}  // namespace

bool InSquadLobby(const user::User& user,
                  const game::field::InstanceSquadConfig& config) {
  const game::field::Field* field = user.field();
  return field != nullptr && field->instance() == nullptr &&
         field->field_id() == config.lobby_field;
}

namespace {

std::optional<SquadRefusal> SquadEntryRefusal(const user::User& user,
                                              const script::SquadEvent& event) {
  if (!InSquadLobby(user, event.squad)) {
    return SquadRefusal::kField;
  }
  if (event.boss_entry == nullptr) {
    return std::nullopt;
  }
  return SquadGateRefusal(game::boss::FirstBossEntryBlocked(
      user, *event.boss_entry, false, std::chrono::system_clock::now()));
}

}  // namespace

std::string_view SquadRefusalName(const SquadRefusal refusal) {
  switch (refusal) {
    case SquadRefusal::kChannel:
      return "channel";
    case SquadRefusal::kBusy:
      return "busy";
    case SquadRefusal::kCooldown:
      return "cooldown";
    case SquadRefusal::kQuest:
      return "quest";
    case SquadRefusal::kItem:
      return "item";
    case SquadRefusal::kMember:
      return "member";
    case SquadRefusal::kNone:
      return "none";
    case SquadRefusal::kFull:
      return "full";
    case SquadRefusal::kClosed:
      return "closed";
    case SquadRefusal::kField:
      return "field";
    case SquadRefusal::kLeader:
      return "leader";
    case SquadRefusal::kMembers:
      return "members";
    case SquadRefusal::kExists:
      break;
  }
  return "exists";
}

uint32_t Squad::leader_id() const {
  return members.empty() ? 0 : members[0].character_id;
}

const SquadMember* Squad::FindMember(const uint32_t character_id) const {
  const auto* const found =
      std::ranges::find(members, character_id, &SquadMember::character_id);
  return found != members.end() ? &*found : nullptr;
}

SquadRegistry::SquadRegistry(ChannelServer& server)
    : server_(server), timer_(server.game_context()) {}

Squad* SquadRegistry::FindMutable(const std::string_view event) {
  const auto found = std::ranges::find(squads_, event, &Squad::event);
  return found != squads_.end() ? &*found : nullptr;
}

const Squad* SquadRegistry::Find(const std::string_view event) {
  Squad* squad = FindMutable(event);
  if (squad != nullptr && RunEnded(*squad)) {
    Erase(*squad);
    return nullptr;
  }
  return squad;
}

bool SquadRegistry::RunEnded(const Squad& squad) const {
  const auto* fighting = std::get_if<SquadFighting>(&squad.phase);
  if (fighting == nullptr) {
    return false;
  }
  const game::field::FieldInstance* instance =
      server_.field_manager().FindInstance(fighting->instance);
  return instance == nullptr || !instance->open();
}

std::optional<uint8_t> SquadRegistry::EventChannel(
    const script::SquadEvent& event) {
  return event.boss_entry != nullptr ? event.boss_entry->channel : std::nullopt;
}

bool SquadRegistry::OnEventChannel(const script::SquadEvent& event) const {
  const std::optional<uint8_t> channel = EventChannel(event);
  return !channel || server_.channel().channel_id() + 1 == *channel;
}

bool SquadRegistry::IsFighting(const script::SquadEvent& event) {
  const Squad* squad = Find(event.name);
  if (squad != nullptr && !squad->registering()) {
    return true;
  }
  return std::ranges::any_of(
      server_.field_manager().instances(),
      [&event](const std::unique_ptr<game::field::FieldInstance>& instance) {
        return instance->open() && instance->name() == event.name;
      });
}

std::optional<SquadRefusal> SquadRegistry::Create(
    const user::User& user, const script::SquadEvent& event) {
  if (!OnEventChannel(event)) {
    return SquadRefusal::kChannel;
  }
  if (IsFighting(event)) {
    return SquadRefusal::kBusy;
  }
  const uint32_t character_id = user.character_id();
  if (std::ranges::any_of(squads_, [character_id](const Squad& squad) {
        return squad.FindMember(character_id) != nullptr;
      })) {
    return SquadRefusal::kMember;
  }
  if (Find(event.name) != nullptr) {
    return SquadRefusal::kExists;
  }
  if (const std::optional<SquadRefusal> refused =
          SquadEntryRefusal(user, event)) {
    return refused;
  }
  Squad& squad = squads_.emplace_back();
  squad.event = event.name;
  squad.title = SquadTitle(event);
  squad.config = event.squad;
  squad.phase = SquadRegistering{.deadline = SquadClock::now() +
                                             event.squad.register_time};
  std::ignore = squad.members.TryPush(
      {.character_id = character_id,
       .name = util::MakeFixedString<game::character::kRecordNameLength>(
           MemberName(user))});
  util::LogInfo("[Squad] {} formed the {} squad on {}", MemberName(user),
                squad.event, server_.name());
  ScheduleTick();
  return std::nullopt;
}

std::optional<SquadRefusal> SquadRegistry::Join(
    const user::User& user, const script::SquadEvent& event) {
  if (!OnEventChannel(event)) {
    return SquadRefusal::kChannel;
  }
  const Squad* found = Find(event.name);
  if (found == nullptr) {
    return SquadRefusal::kNone;
  }
  if (!found->registering()) {
    return SquadRefusal::kClosed;
  }
  if (IsFighting(event)) {
    return SquadRefusal::kBusy;
  }
  const uint32_t character_id = user.character_id();
  if (std::ranges::any_of(squads_, [character_id](const Squad& squad) {
        return squad.FindMember(character_id) != nullptr;
      })) {
    return SquadRefusal::kMember;
  }
  if (found->members.size() >= found->config.capacity ||
      found->members.full()) {
    return SquadRefusal::kFull;
  }
  if (const std::optional<SquadRefusal> refused =
          SquadEntryRefusal(user, event)) {
    return refused;
  }
  Squad& squad = *FindMutable(event.name);
  std::ignore = squad.members.TryPush(
      {.character_id = character_id,
       .name = util::MakeFixedString<game::character::kRecordNameLength>(
           MemberName(user))});
  util::LogInfo("[Squad] {} joined the {} squad ({}/{}) on {}",
                MemberName(user), squad.event, squad.members.size(),
                squad.config.capacity, server_.name());
  TellMembers(squad, std::format("{} joined the {} squad ({}/{}).",
                                 MemberName(user), squad.title,
                                 squad.members.size(), squad.config.capacity));
  return std::nullopt;
}

void SquadRegistry::Leave(const uint32_t character_id,
                          const std::string_view event) {
  Squad* squad = FindMutable(event);
  if (squad == nullptr || squad->FindMember(character_id) == nullptr) {
    return;
  }
  if (squad->registering() && squad->leader_id() == character_id) {
    Disband(event, std::format("The {} squad leader left, so the squad "
                               "disbanded.",
                               squad->title));
    return;
  }
  RemoveMember(*squad, character_id, "left");
}

bool SquadRegistry::Remove(const user::User& leader,
                           const std::string_view event,
                           const std::string_view name) {
  Squad* squad = FindMutable(event);
  if (name.empty() || name.size() > game::character::kRecordNameLength ||
      squad == nullptr || !squad->registering() ||
      squad->leader_id() != leader.character_id()) {
    return false;
  }
  auto* const found =
      std::ranges::find_if(squad->members, [name](const SquadMember& member) {
        return util::EqualsIgnoreCase(member.name.view(), name);
      });
  if (found == squad->members.end() ||
      found->character_id == leader.character_id()) {
    return false;
  }
  const uint32_t removed = found->character_id;
  Tell(removed,
       std::format("You were removed from the {} squad.", squad->title));
  RemoveMember(*squad, removed, "was removed from");
  return true;
}

std::optional<SquadRefusal> SquadRegistry::CheckStart(
    const user::User& leader, const script::SquadEvent& event) {
  const Squad* squad = Find(event.name);
  if (squad == nullptr) {
    return SquadRefusal::kNone;
  }
  if (squad->leader_id() != leader.character_id()) {
    return SquadRefusal::kLeader;
  }
  if (!squad->registering()) {
    return SquadRefusal::kClosed;
  }
  if (!OnEventChannel(event)) {
    return SquadRefusal::kChannel;
  }
  if (IsFighting(event)) {
    return SquadRefusal::kBusy;
  }
  if (squad->members.size() < squad->config.min_members) {
    return SquadRefusal::kMembers;
  }
  return SquadEntryRefusal(leader, event);
}

void SquadRegistry::Drop(const std::string_view event,
                         const uint32_t character_id,
                         const std::string_view reason) {
  Squad* squad = FindMutable(event);
  if (squad == nullptr || squad->FindMember(character_id) == nullptr) {
    return;
  }
  Tell(character_id, reason);
  RemoveMember(*squad, character_id, "was dropped from");
}

void SquadRegistry::MarkFighting(const std::string_view event,
                                 const game::field::InstanceId instance) {
  if (Squad* squad = FindMutable(event)) {
    squad->phase = SquadFighting{.instance = instance};
    util::LogInfo("[Squad] the {} squad of {} started instance {} on {}",
                  squad->event, squad->members.size(), instance,
                  server_.name());
  }
}

void SquadRegistry::Disband(const std::string_view event,
                            const std::string_view reason) {
  Squad* squad = FindMutable(event);
  if (squad == nullptr) {
    return;
  }
  TellMembers(*squad, reason);
  util::LogInfo("[Squad] the {} squad disbanded on {}: {}", squad->event,
                server_.name(), reason);
  Erase(*squad);
}

void SquadRegistry::OnUserLeave(const uint32_t character_id) {
  std::vector<std::string> events;
  for (const Squad& squad : squads_) {
    if (squad.FindMember(character_id) != nullptr) {
      events.push_back(squad.event);
    }
  }
  for (const std::string& event : events) {
    Leave(character_id, event);
  }
}

void SquadRegistry::OnFieldChanged(const user::User& user) {
  const uint32_t character_id = user.character_id();
  std::vector<std::string> events;
  for (const Squad& squad : squads_) {
    if (squad.registering() && squad.FindMember(character_id) != nullptr &&
        !InSquadLobby(user, squad.config)) {
      events.push_back(squad.event);
    }
  }
  for (const std::string& event : events) {
    Leave(character_id, event);
  }
}

void SquadRegistry::Stop() {
  stopped_ = true;
  timer_.cancel();
  squads_.clear();
}

void SquadRegistry::RemoveMember(Squad& squad, const uint32_t character_id,
                                 const std::string_view reason) {
  auto* const found = std::ranges::find(squad.members, character_id,
                                        &SquadMember::character_id);
  if (found == squad.members.end()) {
    return;
  }
  const std::string name(found->name.view());
  squad.members.Erase(found);
  if (!squad.registering()) {
    return;
  }
  util::LogInfo("[Squad] {} {} the {} squad on {}", name, reason, squad.event,
                server_.name());
  TellMembers(squad,
              std::format("{} {} the {} squad.", name, reason, squad.title));
}

void SquadRegistry::TellMembers(const Squad& squad,
                                const std::string_view text) const {
  for (const SquadMember& member : squad.members) {
    Tell(member.character_id, text);
  }
}

void SquadRegistry::Tell(const uint32_t character_id,
                         const std::string_view text) const {
  if (user::User* user = server_.FindUser(character_id)) {
    user->socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem, text));
  }
}

void SquadRegistry::Erase(const Squad& squad) {
  std::erase_if(squads_, [&squad](const Squad& other) {
    return other.event == squad.event;
  });
}

void SquadRegistry::Tick() {
  const SquadClock::time_point now = SquadClock::now();
  std::vector<std::string> expired;
  for (const Squad& squad : squads_) {
    const auto* registering = std::get_if<SquadRegistering>(&squad.phase);
    if ((registering != nullptr && now >= registering->deadline) ||
        RunEnded(squad)) {
      expired.push_back(squad.event);
    }
  }
  for (const std::string& event : expired) {
    const Squad* squad = FindMutable(event);
    if (squad == nullptr) {
      continue;
    }
    if (squad->registering()) {
      Disband(event, std::format("The {} squad did not start in time and "
                                 "disbanded.",
                                 squad->title));
    } else {
      util::LogInfo("[Squad] the {} squad's run ended on {}", event,
                    server_.name());
      Erase(*squad);
    }
  }
  ScheduleTick();
}

void SquadRegistry::ScheduleTick() {
  if (ticking_ || stopped_ || squads_.empty()) {
    return;
  }
  ticking_ = true;
  timer_.expires_after(game::constants::kSquadTickInterval);
  timer_.async_wait([this](const asio::error_code& error) {
    ticking_ = false;
    if (error || stopped_) {
      return;
    }
    Tick();
  });
}

}  // namespace lonems::server
