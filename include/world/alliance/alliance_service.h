#ifndef LONEMS_WORLD_ALLIANCE_ALLIANCE_SERVICE_H_
#define LONEMS_WORLD_ALLIANCE_ALLIANCE_SERVICE_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "db/guild_repository.h"
#include "db/pending_money_repository.h"
#include "net/packet.h"
#include "user/character_save.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"

namespace lonems::world::guild {
class GuildService;
}  // namespace lonems::world::guild

namespace lonems::world::alliance {

// CUIFadeYesNo::CreateAllianceInvite shows the invite for 180000 ms
inline constexpr std::chrono::seconds kAllianceInviteTimeout{180};
inline constexpr size_t kMaxPendingAllianceInvites = 1024;

// CP 357 nCode, the invited guild master's answer (KMST InviteGuild_*)
enum class AllianceInviteAnswer : uint8_t {
  kBlockedByOpt = 21,
  kAlreadyInvited = 22,
  kRejected = 23,
};

// Server-only. Every alliance of one world, run on its GuildService's
// context. The GuildService owns it and calls its hooks on guild changes
class AllianceService {
 public:
  explicit AllianceService(guild::GuildService& guilds);

  // CP 356 requests
  void Load(uint32_t character_id);
  void Withdraw(uint32_t character_id);
  void Invite(uint32_t character_id, std::string guild_name);
  void Join(uint32_t character_id, uint32_t inviter_id, std::string guild_name);
  void Kick(uint32_t character_id, uint32_t guild_id, uint32_t alliance_id);
  void ChangeMaster(uint32_t character_id, uint32_t target_id);
  void SetGradeNames(uint32_t character_id,
                     std::array<std::string, kAllianceGradeCount> names);
  void ChangeGrade(uint32_t character_id, uint32_t target_id, bool raise,
                   uint32_t guild_id);
  void AnswerInvite(uint32_t character_id, AllianceInviteAnswer answer,
                    std::string inviter_name);
  void Chat(uint32_t character_id, std::string text);

  // The alliance NPC. Each channel took the fee into snapshot first
  void Create(uint32_t character_id, uint32_t partner_id, std::string name,
              std::shared_ptr<user::CharacterSnapshot> snapshot);
  void IncreaseCapacity(uint32_t character_id,
                        std::shared_ptr<user::CharacterSnapshot> snapshot);
  void ChangeName(uint32_t character_id, std::string name);
  void SetNotice(uint32_t character_id, std::string notice);
  void Destroy(uint32_t character_id);

 private:
  friend class guild::GuildService;

  struct PendingInvite {
    uint32_t alliance_id = 0;
    uint32_t inviter_id = 0;
    uint32_t guild_id = 0;
    uint32_t to_id = 0;
    std::chrono::steady_clock::time_point expires;
  };
  // What a guild master change in an alliance guild moved
  struct MasterChange {
    uint32_t alliance_id = 0;
    bool alliance_master = false;
  };

  // Hooks the GuildService calls on its own thread
  void OnLoaded(std::span<const db::AllianceRow> rows);
  void OnMemberOnline(const guild::Guild& guild, uint32_t character_id,
                      bool online);
  void OnMemberChanged(const guild::Guild& guild,
                       const guild::GuildMemberState& member);
  void OnGuildChanged(const guild::Guild& guild);
  [[nodiscard]] MasterChange OnGuildMasterChanging(guild::Guild& guild,
                                                   uint32_t old_master,
                                                   uint32_t new_master);
  void OnGuildMasterChanged(const guild::Guild& guild, uint32_t old_master,
                            uint32_t new_master, MasterChange change);
  void OnGuildDisbanding(guild::Guild& guild);
  void OnUserGone(uint32_t character_id);
  // False while the guild's alliance is being created
  [[nodiscard]] bool CanChangeGuild(const guild::Guild& guild) const;
  void FillMembership(guild::GuildMembership& membership) const;

  [[nodiscard]] Alliance* Find(uint32_t alliance_id);
  [[nodiscard]] const Alliance* Find(uint32_t alliance_id) const;
  [[nodiscard]] Alliance* AllianceOf(const guild::Guild& guild);
  [[nodiscard]] bool IsNameTaken(std::string_view name) const;
  [[nodiscard]] std::vector<const guild::Guild*> GuildsOf(
      const Alliance& alliance);
  // The alliance a guild master leads. nullptr unless the requester holds
  // alliance grade 1, or 2 when allow_sub_master
  [[nodiscard]] Alliance* LedBy(uint32_t character_id, bool allow_sub_master);

  void Broadcast(const Alliance& alliance, net::OutPacket packet,
                 uint32_t except_guild_id = 0);
  void SendLoad(uint32_t character_id, const guild::Guild* guild);
  void SendNotice(uint32_t character_id, std::string_view text);
  // A fee the snapshot request_id took, owed back durably
  void Refund(uint32_t character_id, uint64_t request_id,
              db::PendingMoneySource source, int32_t money,
              net::OutPacket packet);
  void DeliverRefund(uint32_t character_id, uint64_t request_id, int32_t money,
                     net::OutPacket packet);

  void RemoveGuild(Alliance& alliance, guild::Guild& guild, bool kicked);
  void DestroyAlliance(Alliance& alliance);
  void SyncAllianceMemberships(const Alliance& alliance);

  void OnCreated(uint32_t character_id, uint64_t request_id,
                 uint32_t alliance_id,
                 const db::Result<db::AlliancePaidOutcome>& outcome);

  void PersistAlliance(const Alliance& alliance);
  void PersistAllianceRemoved(uint32_t alliance_id);
  void PersistGuildAndMembers(const guild::Guild& guild);

  guild::GuildService& guilds_;
  uint32_t next_alliance_id_ = 1;
  // Sorted by alliance id
  std::vector<std::unique_ptr<Alliance>> alliances_;
  std::vector<PendingInvite> invites_;
};

// The alliance row a live alliance is saved as
[[nodiscard]] db::AllianceRow MakeAllianceRow(const Alliance& alliance);

}  // namespace lonems::world::alliance

#endif  // LONEMS_WORLD_ALLIANCE_ALLIANCE_SERVICE_H_
