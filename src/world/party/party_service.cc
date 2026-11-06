#include "world/party/party_service.h"

#include <algorithm>
#include <array>
#include <asio/post.hpp>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "db/party_repository.h"
#include "net/packet.h"
#include "net/packets/wvs_context/party_packet.h"
#include "util/ascii.h"
#include "util/log.h"
#include "world/party/party.h"

namespace lonems::world::party {

namespace {

namespace packets = net::packets::wvs_context;

// StringPool 5219, the name the client fills in for a new party
constexpr std::string_view kDefaultPartyNameFormat = "{}'s Party";
// The party an invite without a party creates is open to applications
constexpr bool kInviteCreatesAppliableParty = true;

PartyMemberState MakeMemberState(const PartyCharacter& character) {
  return PartyMemberState{.character_id = character.character_id,
                          .name = character.name,
                          .job = character.job,
                          .sub_job = character.sub_job,
                          .level = character.level,
                          .channel_id = character.party_channel_id(),
                          .field_id = character.field_id,
                          .town_portal = {}};
}

void ApplyCharacter(PartyMemberState& member, const PartyCharacter& character) {
  member.name = character.name;
  member.job = character.job;
  member.sub_job = character.sub_job;
  member.level = character.level;
  member.channel_id = character.party_channel_id();
  member.field_id = character.field_id;
}

// characters.name is ascii_general_ci, so names match case-insensitively
constexpr size_t kNameKeyCapacity = 32;

struct NameKey {
  std::array<char, kNameKeyCapacity> text{};
  size_t size = 0;

  [[nodiscard]] std::string_view view() const { return {text.data(), size}; }
};

std::optional<NameKey> MakeNameKey(const std::string_view name) {
  if (name.size() > kNameKeyCapacity) {
    return std::nullopt;
  }
  NameKey key;
  key.size = name.size();
  std::ranges::transform(name, key.text.begin(), util::ToLowerAscii);
  return key;
}

void SetOffline(PartyMemberState& member) {
  member.channel_id = kOfflineChannelId;
  member.field_id = kNoFieldId;
}

}  // namespace

PartyService::PartyService(asio::io_context& context, db::Database& database,
                           const uint8_t world_id)
    : context_(context), database_(database), world_id_(world_id) {}

void PartyService::RegisterChannel(const uint8_t channel_id,
                                   PartyMailbox& mailbox) {
  if (mailboxes_.size() <= channel_id) {
    mailboxes_.resize(size_t{channel_id} + 1, nullptr);
  }
  mailboxes_[channel_id] = &mailbox;
}

void PartyService::Start() {
  database_.Run(
      world_id_, context_.get_executor(),
      [world_id = world_id_](db::Connection& connection) {
        return db::LoadParties(connection, world_id);
      },
      [this](db::Result<db::PartyRows> rows) {
        if (!rows) {
          util::LogError(
              "[Party] World {} parties could not be loaded, parties are "
              "disabled: {}",
              world_id_, rows.error().message);
          load_failed_ = true;
          queued_.clear();
          return;
        }
        OnLoaded(*rows);
      });
}

void PartyService::OnLoaded(const db::PartyRows& rows) {
  parties_.reserve(rows.parties.size());
  for (const db::PartyRow& row : rows.parties) {
    parties_.push_back(std::make_unique<Party>(row.id, row.leader_id,
                                               row.appliable != 0,
                                               std::string(row.name.view())));
    next_party_id_ = std::max(next_party_id_, row.id + 1);
  }
  for (const db::PartyMemberRow& row : rows.members) {
    Party* party = FindParty(row.party_id);
    if (party == nullptr ||
        !party->Place(row.slot,
                      PartyMemberState{.character_id = row.character_id,
                                       .name = std::string(row.name.view()),
                                       .job = row.job,
                                       .sub_job = row.sub_job,
                                       .level = row.level,
                                       .channel_id = kOfflineChannelId,
                                       .field_id = kNoFieldId,
                                       .town_portal = {}})) {
      util::LogWarn("[Party] Member {} of party {} has no free slot {}.",
                    row.character_id, row.party_id, row.slot);
      continue;
    }
    party_of_.insert_or_assign(row.character_id, row.party_id);
  }
  std::erase_if(parties_, [this](const std::unique_ptr<Party>& party) {
    if (!party->empty() && party->Find(party->leader_id()) != nullptr) {
      return false;
    }
    util::LogWarn("[Party] Party {} has no leader, it is disbanded.",
                  party->id());
    for (const auto& member : party->slots()) {
      if (member) {
        party_of_.erase(member->character_id);
      }
    }
    PersistPartyRemoved(party->id());
    return true;
  });
  loaded_ = true;
  util::LogInfo("[Party] World {}: {} parties loaded.", world_id_,
                parties_.size());
  const std::vector<std::function<void()>> queued = std::move(queued_);
  queued_.clear();
  for (const std::function<void()>& request : queued) {
    request();
  }
}

void PartyService::RunOrQueue(std::function<void()> request) {
  if (loaded_) {
    request();
    return;
  }
  if (load_failed_) {
    return;
  }
  if (queued_.size() >= kMaxQueuedPartyRequests) {
    util::LogWarn("[Party] World {} request dropped before the load.",
                  world_id_);
    return;
  }
  queued_.push_back(std::move(request));
}

void PartyService::Submit(std::function<void()> request) {
  asio::post(context_, [this, request = std::move(request)] mutable {
    RunOrQueue(std::move(request));
  });
}

void PartyService::SubmitClientRequest(std::function<void()> request) {
  if (posted_client_requests_.fetch_add(1, std::memory_order_relaxed) >=
      kMaxPostedPartyRequests) {
    posted_client_requests_.fetch_sub(1, std::memory_order_relaxed);
    return;
  }
  asio::post(context_, [this, request = std::move(request)] mutable {
    posted_client_requests_.fetch_sub(1, std::memory_order_relaxed);
    RunOrQueue(std::move(request));
  });
}

// A post made on the context's thread is queued behind the first hop
void PartyService::Drain() {
  std::promise<void> drained;
  asio::post(context_, [this, &drained] {
    asio::post(context_, [&drained] { drained.set_value(); });
  });
  drained.get_future().wait();
}

Party* PartyService::FindParty(const uint32_t party_id) {
  const auto found = std::ranges::lower_bound(
      parties_, party_id, {},
      [](const std::unique_ptr<Party>& party) { return party->id(); });
  if (found == parties_.end()) {
    return nullptr;
  }
  Party* party = found->get();
  return party->id() == party_id ? party : nullptr;
}

Party* PartyService::PartyOf(const uint32_t character_id) {
  const auto found = party_of_.find(character_id);
  return found == party_of_.end() ? nullptr : FindParty(found->second);
}

const PartyCharacter* PartyService::Online(const uint32_t character_id) const {
  const auto found = online_.find(character_id);
  return found == online_.end() ? nullptr : &found->second;
}

const PartyCharacter* PartyService::OnlineByName(
    const std::string_view name) const {
  const std::optional<NameKey> key = MakeNameKey(name);
  if (!key) {
    return nullptr;
  }
  const auto found = online_by_name_.find(key->view());
  return found == online_by_name_.end() ? nullptr : Online(found->second);
}

void PartyService::SetOnline(PartyCharacter character) {
  const uint32_t character_id = character.character_id;
  EraseOnline(character_id);
  if (const std::optional<NameKey> key = MakeNameKey(character.name)) {
    online_by_name_.insert_or_assign(std::string(key->view()), character_id);
  }
  online_.insert_or_assign(character_id, std::move(character));
}

void PartyService::EraseOnline(const uint32_t character_id) {
  const auto found = online_.find(character_id);
  if (found == online_.end()) {
    return;
  }
  if (const std::optional<NameKey> key = MakeNameKey(found->second.name)) {
    if (const auto named = online_by_name_.find(key->view());
        named != online_by_name_.end() && named->second == character_id) {
      online_by_name_.erase(named);
    }
  }
  online_.erase(found);
}

void PartyService::Deliver(PartyDelivery delivery) {
  const PartyCharacter* character = Online(delivery.character_id);
  if (character == nullptr || character->cash_shop ||
      character->channel_id >= mailboxes_.size() ||
      mailboxes_[character->channel_id] == nullptr) {
    return;
  }
  mailboxes_[character->channel_id]->Post(std::move(delivery));
}

void PartyService::Send(const uint32_t character_id,
                        const std::shared_ptr<const net::OutPacket>& packet) {
  Deliver(PartyDelivery{.character_id = character_id,
                        .packet = packet,
                        .hp_peers = {},
                        .hp_peer_count = 0,
                        .members = std::nullopt});
}

void PartyService::SendMembers(const uint32_t character_id,
                               const PartyMembers& members) {
  Deliver(PartyDelivery{.character_id = character_id,
                        .packet = nullptr,
                        .hp_peers = {},
                        .hp_peer_count = 0,
                        .members = members});
}

void PartyService::SyncMembers(const Party& party) {
  const PartyMembers members = party.MakePartyMembers();
  for (const auto& member : party.slots()) {
    if (member && member->online()) {
      SendMembers(member->character_id, members);
    }
  }
}

void PartyService::Send(const uint32_t character_id, net::OutPacket packet) {
  Send(character_id, std::make_shared<const net::OutPacket>(std::move(packet)));
}

void PartyService::Broadcast(const Party& party, net::OutPacket packet,
                             const uint32_t also_to) {
  const auto shared = std::make_shared<const net::OutPacket>(std::move(packet));
  for (const auto& member : party.slots()) {
    if (member && member->online()) {
      Send(member->character_id, shared);
    }
  }
  if (also_to != 0 && party.Find(also_to) == nullptr) {
    Send(also_to, shared);
  }
}

void PartyService::ExchangeHp(const Party& party, const uint32_t character_id) {
  const PartyMemberState* self = party.Find(character_id);
  if (self == nullptr || !self->online()) {
    return;
  }
  PartyDelivery delivery{.character_id = character_id,
                         .packet = nullptr,
                         .hp_peers = {},
                         .hp_peer_count = 0,
                         .members = std::nullopt};
  for (const auto& member : party.slots()) {
    if (member && member->character_id != character_id &&
        member->channel_id == self->channel_id &&
        member->field_id == self->field_id) {
      delivery.hp_peers[delivery.hp_peer_count++] = member->character_id;
    }
  }
  if (delivery.hp_peer_count != 0) {
    Deliver(delivery);
  }
}

Party& PartyService::NewParty(const PartyCharacter& leader,
                              const bool appliable, std::string name) {
  const uint32_t party_id = next_party_id_++;
  parties_.push_back(std::make_unique<Party>(party_id, leader.character_id,
                                             appliable, std::move(name)));
  Party& party = *parties_.back();
  static_cast<void>(party.Add(MakeMemberState(leader)));
  party_of_.insert_or_assign(leader.character_id, party_id);
  PersistParty(party);
  PersistMember(party, leader.character_id);
  SyncMembers(party);
  return party;
}

void PartyService::Join(Party& party, const PartyCharacter& character) {
  if (!party.Add(MakeMemberState(character))) {
    Send(character.character_id,
         packets::PartyResultMessage(
             packets::PartyResultType::kJoinPartyAlreadyFull));
    return;
  }
  party_of_.insert_or_assign(character.character_id, party.id());
  DropInvites(character.character_id);
  PersistMember(party, character.character_id);
  SyncMembers(party);
  Broadcast(party, packets::JoinPartyDone(party, character.name));
  ExchangeHp(party, character.character_id);
}

void PartyService::RemoveMember(Party& party, const uint32_t character_id,
                                const bool expelled) {
  const PartyMemberState* member = party.Find(character_id);
  if (member == nullptr) {
    return;
  }
  const std::string name = member->name;
  party.Remove(character_id);
  party_of_.erase(character_id);
  PersistMemberRemoved(character_id);
  SendMembers(character_id, PartyMembers{});
  SyncMembers(party);
  Broadcast(party,
            packets::WithdrawPartyDone(party, character_id, name, expelled),
            character_id);
}

void PartyService::Disband(Party& party) {
  const uint32_t party_id = party.id();
  for (const auto& member : party.slots()) {
    if (member) {
      SendMembers(member->character_id, PartyMembers{});
    }
  }
  Broadcast(party, packets::DisbandParty(party_id, party.leader_id()));
  for (const auto& member : party.slots()) {
    if (member) {
      party_of_.erase(member->character_id);
    }
  }
  std::erase_if(invites_, [party_id](const PendingInvite& invite) {
    return invite.party_id == party_id;
  });
  PersistPartyRemoved(party_id);
  EraseParty(party_id);
}

void PartyService::EraseParty(const uint32_t party_id) {
  std::erase_if(parties_, [party_id](const std::unique_ptr<Party>& party) {
    return party->id() == party_id;
  });
}

void PartyService::DropInvites(const uint32_t character_id) {
  std::erase_if(invites_, [character_id](const PendingInvite& invite) {
    return invite.from_id == character_id || invite.to_id == character_id;
  });
}

PartyService::PendingInvite* PartyService::FindInvite(
    const uint32_t from_or_party, const uint32_t to_id,
    const bool application) {
  const PartyClock::time_point now = PartyClock::now();
  std::erase_if(invites_, [now](const PendingInvite& invite) {
    return invite.expires <= now;
  });
  for (PendingInvite& invite : invites_) {
    const uint32_t key = application ? invite.from_id : invite.party_id;
    if (invite.application == application && invite.to_id == to_id &&
        key == from_or_party) {
      return &invite;
    }
  }
  return nullptr;
}

void PartyService::PersistParty(const Party& party) {
  db::PartyRow row{.id = party.id(),
                   .leader_id = party.leader_id(),
                   .appliable = static_cast<uint8_t>(party.appliable() ? 1 : 0),
                   .name = {}};
  row.name.assign(party.name());
  database_.Run(world_id_,
                [world_id = world_id_, row](db::Connection& connection) {
                  return db::SaveParty(connection, world_id, row);
                });
}

void PartyService::PersistMember(const Party& party,
                                 const uint32_t character_id) {
  const std::optional<size_t> slot = party.FindSlot(character_id);
  if (!slot) {
    return;
  }
  database_.Run(world_id_, [world_id = world_id_, party_id = party.id(),
                            character_id, slot = static_cast<uint8_t>(*slot)](
                               db::Connection& connection) {
    return db::SavePartyMember(connection, world_id, party_id, character_id,
                               slot);
  });
}

void PartyService::PersistMemberRemoved(const uint32_t character_id) {
  database_.Run(world_id_, [character_id](db::Connection& connection) {
    return db::DeletePartyMember(connection, character_id);
  });
}

void PartyService::PersistPartyRemoved(const uint32_t party_id) {
  database_.Run(world_id_,
                [world_id = world_id_, party_id](db::Connection& connection) {
                  return db::DeleteParty(connection, world_id, party_id);
                });
}

void PartyService::OnUserEnter(PartyCharacter character) {
  Submit([this, character = std::move(character)] {
    SetOnline(character);
    Party* party = PartyOf(character.character_id);
    if (party == nullptr) {
      return;
    }
    PartyMemberState* member = party->Find(character.character_id);
    ApplyCharacter(*member, character);
    Send(character.character_id, packets::LoadPartyDone(*party));
    SendMembers(character.character_id, party->MakePartyMembers());
    const auto shared =
        std::make_shared<const net::OutPacket>(packets::UserMigration(*party));
    for (const auto& other : party->slots()) {
      if (other && other->online() &&
          other->character_id != character.character_id) {
        Send(other->character_id, shared);
      }
    }
    ExchangeHp(*party, character.character_id);
  });
}

void PartyService::OnUserMove(const uint32_t character_id,
                              const uint8_t channel_id,
                              const uint32_t field_id) {
  Submit([this, character_id, channel_id, field_id] {
    const auto online = online_.find(character_id);
    if (online == online_.end()) {
      return;
    }
    online->second.channel_id = channel_id;
    online->second.field_id = field_id;
    online->second.cash_shop = false;
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      return;
    }
    ApplyCharacter(*party->Find(character_id), online->second);
    Broadcast(*party, packets::UserMigration(*party));
    ExchangeHp(*party, character_id);
  });
}

void PartyService::OnUserLeave(const uint32_t character_id) {
  Submit([this, character_id] {
    EraseOnline(character_id);
    DropInvites(character_id);
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      return;
    }
    SetOffline(*party->Find(character_id));
    if (party->leader_id() == character_id) {
      if (const PartyMemberState* successor =
              party->FirstOnlineExcept(character_id)) {
        party->set_leader_id(successor->character_id);
        PersistParty(*party);
        SyncMembers(*party);
        Broadcast(*party,
                  packets::ChangePartyBossDone(
                      successor->character_id,
                      packets::ChangePartyBossReason::kBossDisconnected));
      }
    }
    Broadcast(*party, packets::UserMigration(*party));
  });
}

// The member keeps leadership. A channel change shows on arrival
void PartyService::OnUserMigrate(const uint32_t character_id,
                                 const PartyMigration to) {
  Submit([this, character_id, to] {
    const auto online = online_.find(character_id);
    if (online == online_.end()) {
      return;
    }
    DropInvites(character_id);
    if (to != PartyMigration::kCashShop) {
      return;
    }
    online->second.cash_shop = true;
    online->second.field_id = kNoFieldId;
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      return;
    }
    ApplyCharacter(*party->Find(character_id), online->second);
    Broadcast(*party, packets::UserMigration(*party));
  });
}

void PartyService::OnCharacterDeleted(const uint32_t character_id) {
  Submit([this, character_id] {
    EraseOnline(character_id);
    DropInvites(character_id);
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      return;
    }
    if (party->leader_id() == character_id) {
      Disband(*party);
      return;
    }
    RemoveMember(*party, character_id, false);
  });
}

void PartyService::OnMemberChanged(const uint32_t character_id,
                                   const int32_t level, const int32_t job) {
  Submit([this, character_id, level, job] {
    if (const auto online = online_.find(character_id);
        online != online_.end()) {
      online->second.level = level;
      online->second.job = job;
    }
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      return;
    }
    PartyMemberState* member = party->Find(character_id);
    member->level = level;
    member->job = job;
    Broadcast(*party, packets::ChangeLevelOrJob(character_id, level, job));
  });
}

void PartyService::SetTownPortal(const uint32_t character_id,
                                 const TownPortal portal) {
  Submit([this, character_id, portal] {
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      return;
    }
    const std::optional<size_t> slot = party->FindSlot(character_id);
    party->Find(character_id)->town_portal = portal;
    Broadcast(*party,
              packets::TownPortalChanged(static_cast<uint8_t>(*slot), portal));
  });
}

void PartyService::CreateParty(const uint32_t character_id,
                               const bool appliable, std::string name) {
  SubmitClientRequest(
      [this, character_id, appliable, name = std::move(name)] mutable {
        const PartyCharacter* character = Online(character_id);
        if (character == nullptr) {
          return;
        }
        if (PartyOf(character_id) != nullptr) {
          Send(character_id,
               packets::PartyResultMessage(
                   packets::PartyResultType::kCreateNewPartyAlreadyJoined));
          return;
        }
        const Party& party = NewParty(*character, appliable, std::move(name));
        Send(character_id, packets::CreateNewPartyDone(party));
      });
}

void PartyService::FormParty(const uint32_t leader_id,
                             std::vector<uint32_t> member_ids) {
  Submit([this, leader_id, member_ids = std::move(member_ids)] {
    const PartyCharacter* leader = Online(leader_id);
    if (leader == nullptr) {
      return;
    }
    Party* party = PartyOf(leader_id);
    if (party == nullptr) {
      party = &NewParty(*leader, kInviteCreatesAppliableParty,
                        std::format(kDefaultPartyNameFormat, leader->name));
      Send(leader_id, packets::CreateNewPartyDone(*party));
    } else if (party->leader_id() != leader_id) {
      return;
    }
    for (const uint32_t member_id : member_ids) {
      const PartyCharacter* member = Online(member_id);
      if (member == nullptr || member->cash_shop ||
          member->channel_id != leader->channel_id ||
          PartyOf(member_id) != nullptr || party->full()) {
        continue;
      }
      Join(*party, *member);
    }
  });
}

void PartyService::Withdraw(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kWithdrawPartyNotJoined));
      return;
    }
    if (party->leader_id() == character_id) {
      Disband(*party);
      return;
    }
    RemoveMember(*party, character_id, false);
  });
}

void PartyService::Invite(const uint32_t character_id,
                          std::string invitee_name) {
  SubmitClientRequest([this, character_id,
                       invitee_name = std::move(invitee_name)] {
    const PartyCharacter* inviter = Online(character_id);
    if (inviter == nullptr) {
      return;
    }
    const PartyCharacter* invitee = OnlineByName(invitee_name);
    if (invitee == nullptr || invitee->cash_shop ||
        invitee->channel_id != inviter->channel_id ||
        invitee->character_id == character_id) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kInAnotherChannelUnknownUser));
      return;
    }
    if (PartyOf(invitee->character_id) != nullptr) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kJoinPartyAlreadyJoined));
      return;
    }
    Party* party = PartyOf(character_id);
    if (party == nullptr) {
      party = &NewParty(*inviter, kInviteCreatesAppliableParty,
                        std::format(kDefaultPartyNameFormat, inviter->name));
      Send(character_id, packets::CreateNewPartyDone(*party));
    }
    if (party->leader_id() != character_id) {
      return;
    }
    if (party->full()) {
      Send(character_id, packets::PartyResultMessage(
                             packets::PartyResultType::kJoinPartyAlreadyFull));
      return;
    }
    if (FindInvite(party->id(), invitee->character_id, false) == nullptr) {
      if (invites_.size() >= kMaxPendingPartyInvites) {
        util::LogWarn("[Party] World {} has too many pending invites.",
                      world_id_);
        return;
      }
      invites_.push_back(
          PendingInvite{.party_id = party->id(),
                        .from_id = character_id,
                        .to_id = invitee->character_id,
                        .application = false,
                        .expires = PartyClock::now() + kPartyInviteTimeout});
    }
    Send(invitee->character_id,
         packets::InviteParty(party->id(), *party->Find(character_id)));
  });
}

void PartyService::AnswerInvite(const uint32_t character_id,
                                const PartyAnswer answer,
                                const uint32_t party_id) {
  SubmitClientRequest([this, character_id, answer, party_id] {
    PendingInvite* invite = FindInvite(party_id, character_id, false);
    const PartyCharacter* invitee = Online(character_id);
    if (invite == nullptr || invitee == nullptr) {
      return;
    }
    if (answer == PartyAnswer::kInviteShown) {
      Send(invite->from_id, packets::InvitePartySent(invitee->name));
      return;
    }
    const PendingInvite answered = *invite;
    std::erase_if(invites_, [&answered](const PendingInvite& pending) {
      return pending.party_id == answered.party_id &&
             pending.to_id == answered.to_id && !pending.application;
    });
    if (answer != PartyAnswer::kInviteAccepted) {
      return;
    }
    Party* party = FindParty(party_id);
    if (party == nullptr) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kWithdrawPartyNotJoined));
      return;
    }
    if (PartyOf(character_id) != nullptr) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kJoinPartyAlreadyJoined));
      return;
    }
    Join(*party, *invitee);
  });
}

void PartyService::Apply(const uint32_t character_id, const uint32_t party_id) {
  SubmitClientRequest([this, character_id, party_id] {
    const PartyCharacter* applicant = Online(character_id);
    if (applicant == nullptr) {
      return;
    }
    if (PartyOf(character_id) != nullptr) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kJoinPartyAlreadyJoined));
      return;
    }
    Party* party = FindParty(party_id);
    const PartyCharacter* leader =
        party != nullptr ? Online(party->leader_id()) : nullptr;
    if (leader == nullptr || leader->cash_shop || !party->appliable() ||
        leader->channel_id != applicant->channel_id) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kInAnotherChannelUnknownUser));
      return;
    }
    if (party->full()) {
      Send(character_id, packets::PartyResultMessage(
                             packets::PartyResultType::kJoinPartyAlreadyFull));
      return;
    }
    if (FindInvite(character_id, leader->character_id, true) == nullptr) {
      if (invites_.size() >= kMaxPendingPartyInvites) {
        util::LogWarn("[Party] World {} has too many pending invites.",
                      world_id_);
        return;
      }
      invites_.push_back(
          PendingInvite{.party_id = party_id,
                        .from_id = character_id,
                        .to_id = leader->character_id,
                        .application = true,
                        .expires = PartyClock::now() + kPartyInviteTimeout});
    }
    Send(leader->character_id,
         packets::ApplyParty(MakeMemberState(*applicant)));
  });
}

void PartyService::AnswerApply(const uint32_t character_id,
                               const PartyAnswer answer,
                               const uint32_t applicant_id) {
  SubmitClientRequest([this, character_id, answer, applicant_id] {
    PendingInvite* application = FindInvite(applicant_id, character_id, true);
    const PartyCharacter* leader = Online(character_id);
    if (application == nullptr || leader == nullptr) {
      return;
    }
    if (answer == PartyAnswer::kApplyShown) {
      Send(applicant_id, packets::ApplyPartySent(leader->name));
      return;
    }
    const uint32_t party_id = application->party_id;
    std::erase_if(
        invites_, [applicant_id, character_id](const PendingInvite& pending) {
          return pending.application && pending.from_id == applicant_id &&
                 pending.to_id == character_id;
        });
    if (answer != PartyAnswer::kApplyAccepted) {
      return;
    }
    Party* party = FindParty(party_id);
    const PartyCharacter* applicant = Online(applicant_id);
    if (party == nullptr || party->leader_id() != character_id ||
        applicant == nullptr) {
      return;
    }
    if (PartyOf(applicant_id) != nullptr) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kJoinPartyAlreadyJoined));
      return;
    }
    Join(*party, *applicant);
  });
}

void PartyService::Kick(const uint32_t character_id, const uint32_t target_id) {
  SubmitClientRequest([this, character_id, target_id] {
    Party* party = PartyOf(character_id);
    if (party == nullptr || party->leader_id() != character_id ||
        target_id == character_id || party->Find(target_id) == nullptr) {
      return;
    }
    RemoveMember(*party, target_id, true);
  });
}

void PartyService::ChangeBoss(const uint32_t character_id,
                              const uint32_t new_leader_id) {
  SubmitClientRequest([this, character_id, new_leader_id] {
    Party* party = PartyOf(character_id);
    if (party == nullptr || party->leader_id() != character_id ||
        new_leader_id == character_id) {
      return;
    }
    const PartyMemberState* leader = party->Find(character_id);
    const PartyMemberState* next = party->Find(new_leader_id);
    if (next == nullptr) {
      return;
    }
    if (next->channel_id != leader->channel_id) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kChangePartyBossNotSameChannel));
      return;
    }
    if (next->field_id != leader->field_id) {
      Send(character_id,
           packets::PartyResultMessage(
               packets::PartyResultType::kChangePartyBossNotSameField));
      return;
    }
    party->set_leader_id(new_leader_id);
    PersistParty(*party);
    SyncMembers(*party);
    Broadcast(*party,
              packets::ChangePartyBossDone(
                  new_leader_id, packets::ChangePartyBossReason::kChanged));
  });
}

void PartyService::ChangeSetting(const uint32_t character_id,
                                 const bool appliable, std::string name) {
  SubmitClientRequest([this, character_id, appliable, name = std::move(name)] {
    Party* party = PartyOf(character_id);
    if (party == nullptr || party->leader_id() != character_id) {
      Send(character_id, packets::PartyResultMessage(
                             packets::PartyResultType::kSetAppliableFailed));
      return;
    }
    party->SetSetting(appliable, name);
    PersistParty(*party);
    Broadcast(*party, packets::PartySettingDone(*party));
  });
}

// The parties a leader in the requester's field leads, like CPartyList
void PartyService::SearchParties(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    const PartyCharacter* requester = Online(character_id);
    if (requester == nullptr) {
      return;
    }
    std::vector<const Party*> found;
    if (PartyOf(character_id) == nullptr) {
      for (const std::unique_ptr<Party>& party : parties_) {
        const PartyMemberState* leader = party->Find(party->leader_id());
        if (found.size() < kMaxPartyCandidates && party->appliable() &&
            !party->full() && leader != nullptr &&
            std::cmp_equal(leader->channel_id, requester->channel_id) &&
            leader->field_id == requester->field_id) {
          found.push_back(party.get());
        }
      }
    }
    Send(character_id, packets::PartyCandidateResult(found));
  });
}

void PartyService::SearchMembers(const uint32_t character_id,
                                 std::vector<PartyCharacter> candidates) {
  SubmitClientRequest(
      [this, character_id, candidates = std::move(candidates)] mutable {
        std::erase_if(candidates, [this](const PartyCharacter& candidate) {
          return party_of_.contains(candidate.character_id);
        });
        if (candidates.size() > kMaxPartyCandidates) {
          candidates.resize(kMaxPartyCandidates);
        }
        Send(character_id, packets::PartyMemberCandidateResult(candidates));
      });
}

PartyService& PartyServices::Add(asio::io_context& context,
                                 db::Database& database,
                                 const uint8_t world_id) {
  services_.push_back(
      std::make_unique<PartyService>(context, database, world_id));
  return *services_.back();
}

PartyService* PartyServices::Find(const uint8_t world_id) const {
  for (const std::unique_ptr<PartyService>& service : services_) {
    if (service->world_id() == world_id) {
      return service.get();
    }
  }
  return nullptr;
}

void PartyServices::Start() {
  for (const std::unique_ptr<PartyService>& service : services_) {
    service->Start();
  }
}

void PartyServices::Drain() {
  for (const std::unique_ptr<PartyService>& service : services_) {
    service->Drain();
  }
}

}  // namespace lonems::world::party
