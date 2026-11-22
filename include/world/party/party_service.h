#ifndef LONEMS_WORLD_PARTY_PARTY_SERVICE_H_
#define LONEMS_WORLD_PARTY_PARTY_SERVICE_H_

#include <array>
#include <asio/io_context.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "db/database.h"
#include "db/party_repository.h"
#include "net/packet.h"
#include "util/load_gate.h"
#include "world/party/party.h"

namespace lonems::world::party {

// CFadeWnd for the party invite and apply dialogs closes after 180000 ms
inline constexpr std::chrono::seconds kPartyInviteTimeout{180};
inline constexpr size_t kMaxPendingPartyInvites = 4096;
inline constexpr size_t kMaxQueuedPartyRequests = 4096;
// Client requests posted but not yet run, so a flood cannot grow the queue
inline constexpr size_t kMaxPostedPartyRequests = 8192;
// LP 95 and LP 94 count their entries in a u8
inline constexpr size_t kMaxPartyCandidates = 255;

using PartyClock = std::chrono::steady_clock;

// Where a member that is migrating goes. It stays online on the way
enum class PartyMigration : uint8_t { kChannel, kCashShop };

// CP 323 nResult, the client's answer to LP 93 4 and LP 93 8
enum class PartyAnswer : uint8_t {
  // CField::SendJoinPartyMsg 0x7AC4B0 dialog shown (invite)
  kInviteShown = 33,
  // The invitee refuses invites or a party window is open
  kInviteBlocked = 34,
  kInviteWindowOpen = 35,
  kInviteDialogOpen = 36,
  kInviteDeclined = 37,
  kInviteAccepted = 38,
  kIntrusionShown = 39,
  kIntrusionBlocked = 40,
  kIntrusionWindowOpen = 41,
  kIntrusionDialogOpen = 42,
  kIntrusionDeclined = 43,
  kIntrusionAccepted = 44,
  // CUIFadeYesNo::OnButtonClicked 0x735D30 / SendCloseMessage 0x736DE0
  kApplyShown = 67,
  kApplyBlocked = 69,
  kApplyWindowOpen = 70,
  kApplyDialogOpen = 71,
  kApplyDeclined = 73,
  kApplyAccepted = 74,
};

// One packet for one character, with the members to exchange HP with
struct PartyDelivery {
  uint32_t character_id = 0;
  std::shared_ptr<const net::OutPacket> packet;
  std::array<uint32_t, kMaxPartyMembers - 1> hp_peers{};
  uint8_t hp_peer_count = 0;
  // The character's party slots after a membership change, party id 0
  // when it left
  std::optional<PartyMembers> members;
};

// A channel's inbox. Post may be called from the party service's thread
class PartyMailbox {
 public:
  PartyMailbox() = default;
  PartyMailbox(const PartyMailbox&) = delete;
  PartyMailbox& operator=(const PartyMailbox&) = delete;
  PartyMailbox(PartyMailbox&&) = delete;
  PartyMailbox& operator=(PartyMailbox&&) = delete;
  virtual ~PartyMailbox() = default;

  virtual void Post(PartyDelivery delivery) = 0;
};

// Server-only. Owns every party of one world on its own context
class PartyService {
  struct NameHash {
    using is_transparent = void;
    size_t operator()(std::string_view name) const {
      return std::hash<std::string_view>{}(name);
    }
  };

 public:
  PartyService(asio::io_context& context, db::Database& database,
               uint8_t world_id);

  // Before Start, while no thread runs yet
  void RegisterChannel(uint8_t channel_id, PartyMailbox& mailbox);
  void Start();
  // Blocks until every request posted before the call has run
  void Drain();

  [[nodiscard]] uint8_t world_id() const { return world_id_; }

  void OnUserEnter(PartyCharacter character);
  void OnUserMove(uint32_t character_id, uint8_t channel_id, uint32_t field_id);
  void OnUserLeave(uint32_t character_id);
  // Channel change or cash shop entry. OnUserEnter ends it on arrival
  void OnUserMigrate(uint32_t character_id, PartyMigration to);
  void OnCharacterDeleted(uint32_t character_id);
  void OnMemberChanged(uint32_t character_id, int32_t level, int32_t job);
  void SetTownPortal(uint32_t character_id, TownPortal portal);

  void CreateParty(uint32_t character_id, bool appliable, std::string name);
  // The leader's party, made when it has none, takes each member with none
  void FormParty(uint32_t leader_id, std::vector<uint32_t> member_ids);
  void Withdraw(uint32_t character_id);
  void Invite(uint32_t character_id, std::string invitee_name);
  void AnswerInvite(uint32_t character_id, PartyAnswer answer,
                    uint32_t party_id);
  void Apply(uint32_t character_id, uint32_t party_id);
  void AnswerApply(uint32_t character_id, PartyAnswer answer,
                   uint32_t applicant_id);
  void Kick(uint32_t character_id, uint32_t target_id);
  void ChangeBoss(uint32_t character_id, uint32_t new_leader_id);
  void ChangeSetting(uint32_t character_id, bool appliable, std::string name);
  void SearchParties(uint32_t character_id);
  void SearchMembers(uint32_t character_id,
                     std::vector<PartyCharacter> candidates);

 private:
  struct PendingInvite {
    uint32_t party_id = 0;
    uint32_t from_id = 0;
    uint32_t to_id = 0;
    bool application = false;
    PartyClock::time_point expires;
  };

  void RunOrQueue(std::function<void()> request);
  void Submit(std::function<void()> request);
  void SubmitClientRequest(std::function<void()> request);
  void OnLoaded(const db::PartyRows& rows);

  [[nodiscard]] Party* FindParty(uint32_t party_id);
  [[nodiscard]] Party* PartyOf(uint32_t character_id);
  [[nodiscard]] const PartyCharacter* Online(uint32_t character_id) const;
  [[nodiscard]] const PartyCharacter* OnlineByName(std::string_view name) const;
  void SetOnline(PartyCharacter character);
  void EraseOnline(uint32_t character_id);

  void Send(uint32_t character_id, net::OutPacket packet);
  void Send(uint32_t character_id,
            const std::shared_ptr<const net::OutPacket>& packet);
  void Broadcast(const Party& party, net::OutPacket packet,
                 uint32_t also_to = 0);
  void ExchangeHp(const Party& party, uint32_t character_id);
  void SendMembers(uint32_t character_id, const PartyMembers& members);
  void SyncMembers(const Party& party);
  void Deliver(PartyDelivery delivery);

  Party& NewParty(const PartyCharacter& leader, bool appliable,
                  std::string name);
  void Join(Party& party, const PartyCharacter& character);
  void RemoveMember(Party& party, uint32_t character_id, bool expelled);
  void Disband(Party& party);
  void EraseParty(uint32_t party_id);
  void DropInvites(uint32_t character_id);
  [[nodiscard]] PendingInvite* FindInvite(uint32_t from_or_party,
                                          uint32_t to_id, bool application);

  void PersistParty(const Party& party);
  void PersistMember(const Party& party, uint32_t character_id);
  void PersistMemberRemoved(uint32_t character_id);
  void PersistPartyRemoved(uint32_t party_id);

  asio::io_context& context_;
  db::Database& database_;
  uint8_t world_id_;
  std::vector<PartyMailbox*> mailboxes_;

  std::atomic<size_t> posted_client_requests_ = 0;
  util::LoadGate load_gate_{kMaxQueuedPartyRequests};
  uint32_t next_party_id_ = 1;
  std::vector<std::unique_ptr<Party>> parties_;
  std::unordered_map<uint32_t, uint32_t> party_of_;
  std::unordered_map<uint32_t, PartyCharacter> online_;
  // ASCII-lowercased name to character id, as characters.name compares
  std::unordered_map<std::string, uint32_t, NameHash, std::equal_to<>>
      online_by_name_;
  std::vector<PendingInvite> invites_;
};

// Every world's party service, built once in main
class PartyServices {
 public:
  PartyService& Add(asio::io_context& context, db::Database& database,
                    uint8_t world_id);
  [[nodiscard]] PartyService* Find(uint8_t world_id) const;
  void Start();
  void Drain();

 private:
  std::vector<std::unique_ptr<PartyService>> services_;
};

}  // namespace lonems::world::party

#endif  // LONEMS_WORLD_PARTY_PARTY_SERVICE_H_
