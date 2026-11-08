#ifndef LONEMS_WORLD_GUILD_GUILD_SERVICE_H_
#define LONEMS_WORLD_GUILD_GUILD_SERVICE_H_

#include <array>
#include <asio/io_context.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

#include "db/database.h"
#include "db/guild_repository.h"
#include "db/pending_money_repository.h"
#include "net/packet.h"
#include "user/character_save.h"
#include "util/load_gate.h"
#include "world/alliance/alliance_service.h"
#include "world/guild/guild.h"
#include "world/guild/guild_bbs.h"

namespace lonems::world::guild {

// CUIFadeYesNo for the guild invite closes after 180000 ms
inline constexpr std::chrono::seconds kGuildInviteTimeout{180};
// A name the creator picked stays reserved while the agree dialog is open
inline constexpr std::chrono::seconds kGuildNameReservation{180};
inline constexpr size_t kMaxPendingGuildInvites = 4096;
// LP 104 type 41 offers waiting for an answer
inline constexpr size_t kMaxPendingGuildSummons = 4096;
inline constexpr size_t kMaxQueuedGuildRequests = 4096;
// Client requests posted but not yet run, so a flood cannot grow the queue
inline constexpr size_t kMaxPostedGuildRequests = 8192;
// Join requests a guild keeps
inline constexpr size_t kMaxGuildJoinRequests = 100;
// CGuildNewComerDlg sends a u8 count of ids
inline constexpr size_t kMaxGuildJoinAnswerIds = 255;

using GuildClock = std::chrono::steady_clock;

// What a channel reports about a user
struct GuildCharacter {
  uint32_t character_id = 0;
  std::string name;
  int32_t job = 0;
  int32_t sub_job = 0;
  int32_t level = 0;
  uint8_t channel_id = 0;
  bool cash_shop = false;
  bool admin = false;
};

// What a channel does for one character besides sending a packet
enum class GuildDeliveryAction : uint8_t {
  kNone,
  // Give back a fee the service could not use
  kRefundMoney,
  // The guild paid for an active skill, the channel applies its effect
  kUseSkill,
};

// One packet for one character, and the membership after a change
struct GuildDelivery {
  uint32_t character_id = 0;
  std::shared_ptr<const net::OutPacket> packet;
  std::optional<GuildMembership> membership;
  // Sent to the character's field when the remote view changed
  bool remote_view_changed = false;
  GuildDeliveryAction action = GuildDeliveryAction::kNone;
  // kUseSkill: the skill and the guild's level of it
  int32_t skill_id = 0;
  int32_t skill_level = 0;
  // kRefundMoney: the mesos to give back, and the pending_money row
  int32_t money = 0;
  uint64_t refund_request_id = 0;
  // Moves the character to this character's position after the action
  uint32_t move_to_character_id = 0;
};

// CP 327 type 37 after the skill id (CUserLocal::DoActiveGuildSkill 0x1537FB0)
struct GuildSkillUse {
  int32_t skill_id = 0;
  // 91001016 / 17: the guild mate. 91002000 / 01: the requester answered
  uint32_t target_id = 0;
  // 91001019: the Guild Megaphone line and its whisper icon
  std::string message;
  bool whisper_icon = false;
};

// CP 327 type 45 name search combo (CGuildSearch combo 1417)
enum class GuildSearchBy : uint8_t {
  kAll = 1,
  kName = 2,
  kMaster = 3,
};

// CP 327 type 45 (CGuildSearch::OnButtonClicked 0xFC00B0)
struct GuildSearchQuery {
  bool by_range = false;
  uint8_t level_min = 0;
  uint8_t level_max = 0;
  uint8_t member_min = 0;
  uint8_t member_max = 0;
  uint8_t average_min = 0;
  uint8_t average_max = 0;
  GuildSearchBy by = GuildSearchBy::kAll;
  // Checkbox 1418, read as an exact match
  bool exact = false;
  std::string text;
};

// A channel's inbox. Post may be called from the guild service's thread
class GuildMailbox {
 public:
  GuildMailbox() = default;
  GuildMailbox(const GuildMailbox&) = delete;
  GuildMailbox& operator=(const GuildMailbox&) = delete;
  GuildMailbox(GuildMailbox&&) = delete;
  GuildMailbox& operator=(GuildMailbox&&) = delete;
  virtual ~GuildMailbox() = default;

  virtual void Post(GuildDelivery delivery) = 0;
};

// Server-only. Owns every guild of one world on its own context
class GuildService {
  struct NameHash {
    using is_transparent = void;
    size_t operator()(std::string_view name) const {
      return std::hash<std::string_view>{}(name);
    }
  };

 public:
  GuildService(asio::io_context& context, db::Database& database,
               uint8_t world_id);

  // Before Start, while no thread runs yet
  void RegisterChannel(uint8_t channel_id, GuildMailbox& mailbox);
  void Start();
  // Blocks until every request posted before the call has run
  void Drain();

  [[nodiscard]] uint8_t world_id() const { return world_id_; }
  [[nodiscard]] alliance::AllianceService& alliances() { return alliances_; }

  void OnUserEnter(GuildCharacter character);
  void OnUserLeave(uint32_t character_id);
  // A channel change or cash shop entry. OnUserEnter ends it on arrival
  void OnUserMigrate(uint32_t character_id, bool cash_shop);
  void OnCharacterDeleted(uint32_t character_id);
  void OnMemberChanged(uint32_t character_id, int32_t level, int32_t job);
  void OnExpGained(uint32_t character_id, int64_t exp);

  void LoadGuild(uint32_t character_id);
  void FindGuild(uint32_t character_id, uint32_t guild_id);
  void CheckGuildName(uint32_t character_id, std::string name);
  // The creator agreed, and its channel took the fee into snapshot
  void CreateGuild(uint32_t character_id,
                   std::shared_ptr<user::CharacterSnapshot> snapshot);
  void CancelCreate(uint32_t character_id);
  void Invite(uint32_t character_id, std::string invitee_name);
  void AnswerInvite(uint32_t character_id, uint32_t guild_id, bool accepted);
  void RejectInvite(uint32_t character_id, std::string inviter_name);
  void Withdraw(uint32_t character_id);
  void Kick(uint32_t character_id, uint32_t target_id);
  void RemoveGuild(uint32_t character_id);
  void SetGradeNames(uint32_t character_id,
                     std::array<std::string, kGuildGradeCount> names);
  void SetMemberGrade(uint32_t character_id, uint32_t target_id,
                      GuildGrade grade);
  // The master paid kGuildMarkMoney into snapshot
  void SetMark(uint32_t character_id, uint16_t mark_bg, uint8_t mark_bg_color,
               uint16_t mark, uint8_t mark_color,
               std::shared_ptr<user::CharacterSnapshot> snapshot);
  void SetNotice(uint32_t character_id, std::string notice);
  void ChangeMaster(uint32_t character_id, uint32_t target_id);
  void JoinRequest(uint32_t character_id, uint32_t guild_id);
  void CancelJoinRequest(uint32_t character_id);
  void AnswerJoinRequests(uint32_t character_id,
                          std::vector<uint32_t> applicant_ids, bool accepted);
  void SkillLevelUp(uint32_t character_id, int32_t skill_id);
  // CP 327 type 35 with up 0: costs kGuildSkillResetGgp
  void SkillLevelDown(uint32_t character_id, int32_t skill_id);
  // An active skill. The channel applies it when the guild can pay for it
  void UseSkill(uint32_t character_id, GuildSkillUse use);
  // 91002000 / 91002001: the answer to an LP 104 type 41 offer
  void AnswerSkillSummon(uint32_t character_id, int32_t answer_id,
                         uint32_t requester_id);
  void Search(uint32_t character_id, GuildSearchQuery query);
  // CP 333, the ranking tab
  void LoadContentRank(uint32_t character_id);
  // Case 106 for an NPC
  void ShowRanking(uint32_t character_id);
  // The master paid kGuildIncreaseMaxMembersMoney into snapshot
  void IncreaseMaxMembers(uint32_t character_id,
                          std::shared_ptr<user::CharacterSnapshot> snapshot);
  // The master renames the guild, for an NPC
  void ChangeName(uint32_t character_id, std::string name);
  // CP 368, the guild board
  void BbsRequest(uint32_t character_id, GuildBbsRequest request);
  void Chat(uint32_t character_id, std::string text);
  // Chat socket CNP 16: reply(true) when guild_id is the character's guild
  void CheckGuildChatRoom(uint32_t character_id, uint32_t guild_id,
                          std::function<void(bool)> reply);
  // Chat socket CNP 19: the speaker's guild members, none for another guild
  void GetGuildChatMembers(uint32_t character_id, uint32_t guild_id,
                           std::function<void(std::vector<uint32_t>)> reply);
  // LP 375 for the online members of member_ids the chat socket missed
  void SendGuildChat(uint32_t character_id, std::vector<uint32_t> member_ids,
                     std::string text);

  // Admin: add guild points or battle SP to the character's guild
  void AdminAddPoint(uint32_t character_id, int32_t point);
  void AdminAddBattleSp(uint32_t character_id, int32_t battle_sp);
  // Admin: add spendable guild GP, or the character's own IGP
  void AdminAddGgp(uint32_t character_id, int32_t ggp);
  void AdminAddIgp(uint32_t character_id, int32_t igp);
  // Admin: case 116, 91001022-24 back to level 0 as a Flag Race result does
  void AdminResetBattleSkills(uint32_t character_id);

 private:
  friend class alliance::AllianceService;
  friend class GuildBbs;

  struct PendingInvite {
    uint32_t guild_id = 0;
    uint32_t from_id = 0;
    uint32_t to_id = 0;
    GuildClock::time_point expires;
  };
  struct NameReserved {
    GuildClock::time_point expires;
  };
  struct CreateSaving {};
  struct PendingCreate {
    uint32_t character_id = 0;
    std::string name;
    std::variant<NameReserved, CreateSaving> phase;

    [[nodiscard]] bool saving() const {
      return std::holds_alternative<CreateSaving>(phase);
    }
    // A reservation CreateGuildAgree may still save
    [[nodiscard]] bool reserved(const GuildClock::time_point now) const {
      const auto* reservation = std::get_if<NameReserved>(&phase);
      return reservation != nullptr && reservation->expires > now;
    }
    [[nodiscard]] bool HoldsName(const GuildClock::time_point now) const {
      return saving() || reserved(now);
    }
  };
  // An LP 104 type 41 offer the target may accept once
  struct PendingSummon {
    uint32_t requester_id = 0;
    uint32_t target_id = 0;
    int32_t skill_id = 0;
    GuildClock::time_point expires;
  };

  void RunOrQueue(std::function<void()> request);
  void Submit(std::function<void()> request);
  void SubmitClientRequest(std::function<void()> request);
  void OnLoaded(const db::GuildRows& rows);

  [[nodiscard]] Guild* FindGuild(uint32_t guild_id);
  [[nodiscard]] Guild* GuildOf(uint32_t character_id);
  [[nodiscard]] Guild* GuildRequestedBy(uint32_t character_id);
  [[nodiscard]] const GuildCharacter* Online(uint32_t character_id) const;
  [[nodiscard]] const GuildCharacter* OnlineByName(std::string_view name) const;
  [[nodiscard]] bool IsNameTaken(std::string_view name,
                                 uint32_t except_character) const;
  void SetOnline(GuildCharacter character);
  void EraseOnline(uint32_t character_id);

  void Deliver(GuildDelivery delivery);
  void Send(uint32_t character_id, net::OutPacket packet);
  void Send(uint32_t character_id,
            const std::shared_ptr<const net::OutPacket>& packet);
  void Broadcast(const Guild& guild, net::OutPacket packet,
                 uint32_t also_to = 0);
  [[nodiscard]] GuildMembership MakeMembership(const Guild& guild,
                                               uint32_t character_id) const;
  void SendMembership(const Guild& guild, uint32_t character_id,
                      bool remote_view_changed);
  void SyncMemberships(const Guild& guild, bool remote_view_changed);
  void SendNoGuild(uint32_t character_id);
  // A fee whose purchase failed, stored durably, then paid while online
  void Refund(uint32_t character_id, uint64_t request_id,
              db::PendingMoneySource source, int32_t money,
              std::shared_ptr<const net::OutPacket> packet);
  void DeliverRefund(uint32_t character_id, uint64_t request_id, int32_t money,
                     std::shared_ptr<const net::OutPacket> packet);
  // Guild cooldown of 91001018 / 19, the SKILLENTRY FILETIME
  [[nodiscard]] static bool IsMasterSkillCoolingDown(const Guild& guild,
                                                     int32_t skill_id,
                                                     int64_t now);
  // Offers the summon to target_id with LP 104 type 41
  void UseSummonSkill(const GuildCharacter& requester, int32_t skill_id,
                      uint32_t target_id);
  [[nodiscard]] std::span<const Guild* const> RankedFirst(size_t count) const;
  void PaySkillCost(Guild& guild, GuildMemberState& member, int32_t gp,
                    int32_t igp);
  void InsertRanked(Guild& guild);
  void EraseRanked(uint32_t guild_id);
  // Rank by points, then the earlier rise, then the id. Sends case 127 to
  // every guild whose rank moved in [first, last)
  void ReRank(size_t first, size_t last);
  void UpdateRank(Guild& guild);
  // finish gets the guild once the fee and the change are saved, nullptr
  // when the fee went back
  void SavePaidGuild(uint32_t character_id, const db::GuildPaidRow& paid,
                     std::shared_ptr<user::CharacterSnapshot> snapshot,
                     db::PendingMoneySource source, int32_t money,
                     std::shared_ptr<const net::OutPacket> failed,
                     std::function<void(Guild*)> finish);

  void AddMember(Guild& guild, const GuildCharacter& character);
  void RemoveMember(Guild& guild, uint32_t character_id, bool kicked);
  void Disband(Guild& guild);
  void DropInvites(uint32_t character_id);
  // Drops the character's name reservation, never a create being saved
  void EraseReservation(uint32_t character_id);
  void AddPoint(Guild& guild, int32_t point);
  void AddCommitment(Guild& guild, GuildMemberState& member, int64_t exp);

  void PersistGuild(const Guild& guild);
  void PersistMember(const Guild& guild, const GuildMemberState& member);
  void PersistMemberRemoved(uint32_t character_id);
  void PersistRequest(const Guild& guild, const GuildMemberState& request,
                      int64_t requested_at);
  void PersistRequestRemoved(uint32_t character_id);
  void PersistSkill(const Guild& guild, const GuildSkillEntry& skill);
  void PersistGuildRemoved(uint32_t guild_id);

  asio::io_context& context_;
  db::Database& database_;
  uint8_t world_id_;
  std::vector<GuildMailbox*> mailboxes_;

  std::atomic<size_t> posted_client_requests_ = 0;
  util::LoadGate load_gate_{kMaxQueuedGuildRequests};
  uint32_t next_guild_id_ = 1;
  // Sorted by guild id
  std::vector<std::unique_ptr<Guild>> guilds_;
  std::unordered_map<uint32_t, uint32_t> guild_of_;
  std::unordered_map<uint32_t, uint32_t> requested_guild_of_;
  std::unordered_map<uint32_t, GuildCharacter> online_;
  // ASCII-lowercased name to character id, as characters.name compares
  std::unordered_map<std::string, uint32_t, NameHash, std::equal_to<>>
      online_by_name_;
  std::vector<PendingInvite> invites_;
  std::vector<PendingCreate> creates_;
  std::vector<PendingSummon> summons_;
  // Every guild, best rank first
  std::vector<Guild*> ranked_;
  alliance::AllianceService alliances_{*this};
  GuildBbs bbs_{*this};
};

// The rows a live guild and member are saved as
[[nodiscard]] db::GuildRow MakeGuildRow(const Guild& guild);
[[nodiscard]] db::GuildMemberRow MakeGuildMemberRow(
    uint32_t guild_id, const GuildMemberState& member);

// Every world's guild service, built once in main
class GuildServices {
 public:
  GuildService& Add(asio::io_context& context, db::Database& database,
                    uint8_t world_id);
  [[nodiscard]] GuildService* Find(uint8_t world_id) const;
  void Start();
  void Drain();

 private:
  std::vector<std::unique_ptr<GuildService>> services_;
};

}  // namespace lonems::world::guild

#endif  // LONEMS_WORLD_GUILD_GUILD_SERVICE_H_
