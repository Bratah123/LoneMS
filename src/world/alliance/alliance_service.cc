#include "world/alliance/alliance_service.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/database.h"
#include "db/guild_repository.h"
#include "db/pending_money_repository.h"
#include "game/constants/social/guild_constants.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/alliance_packet.h"
#include "user/character_save.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"
#include "world/guild/guild_service.h"

namespace lonems::world::alliance {

using guild::AllianceGrade;
using guild::Guild;
using guild::GuildCharacter;
using guild::GuildGrade;
using guild::GuildMembership;
using guild::GuildMemberState;
using guild::GuildService;

namespace {

namespace packets = net::packets::wvs_context;
namespace constants = game::constants;
using packets::AllianceError;
using AllianceClock = std::chrono::steady_clock;

// CGuildEditTextDlg(2) refuses an invited guild name longer than 12
constexpr size_t kInviteGuildNameMaxLength = 12;

net::OutPacket SystemLine(const std::string_view text) {
  return net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text);
}

void SetGuildGrades(Guild& guild, const uint32_t alliance_id,
                    const uint32_t seq, const AllianceGrade master_grade) {
  guild.alliance_id = alliance_id;
  guild.alliance_seq = seq;
  for (GuildMemberState& member : guild.members) {
    member.alliance_grade = member.grade == GuildGrade::kMaster
                                ? master_grade
                                : AllianceGrade::kMember1;
  }
}

void ClearGuild(Guild& guild) {
  guild.alliance_id = 0;
  guild.alliance_seq = 0;
  for (GuildMemberState& member : guild.members) {
    member.alliance_grade = AllianceGrade::kNone;
  }
}

}  // namespace

db::AllianceRow MakeAllianceRow(const Alliance& alliance) {
  db::AllianceRow row{.id = alliance.id,
                      .name = {},
                      .grade_name_1 = {},
                      .grade_name_2 = {},
                      .grade_name_3 = {},
                      .grade_name_4 = {},
                      .grade_name_5 = {},
                      .max_member_num = alliance.max_member_num,
                      .notice = {}};
  row.name.assign(alliance.name);
  row.grade_name_1.assign(alliance.grade_names[0]);
  row.grade_name_2.assign(alliance.grade_names[1]);
  row.grade_name_3.assign(alliance.grade_names[2]);
  row.grade_name_4.assign(alliance.grade_names[3]);
  row.grade_name_5.assign(alliance.grade_names[4]);
  row.notice.assign(alliance.notice);
  return row;
}

AllianceService::AllianceService(GuildService& guilds) : guilds_(guilds) {}

void AllianceService::OnLoaded(const std::span<const db::AllianceRow> rows) {
  for (const db::AllianceRow& row : rows) {
    auto alliance = std::make_unique<Alliance>();
    alliance->id = row.id;
    alliance->name = std::string(row.name.view());
    alliance->grade_names = {std::string(row.grade_name_1.view()),
                             std::string(row.grade_name_2.view()),
                             std::string(row.grade_name_3.view()),
                             std::string(row.grade_name_4.view()),
                             std::string(row.grade_name_5.view())};
    alliance->max_member_num = row.max_member_num;
    alliance->notice = std::string(row.notice.view());
    next_alliance_id_ = std::max(next_alliance_id_, row.id + 1);
    alliances_.push_back(std::move(alliance));
  }
  std::ranges::sort(alliances_, {}, [](const std::unique_ptr<Alliance>& entry) {
    return entry->id;
  });
  std::vector<std::pair<uint32_t, Guild*>> placed;
  for (const std::unique_ptr<Guild>& guild : guilds_.guilds_) {
    if (guild->alliance_id == 0) {
      continue;
    }
    if (Find(guild->alliance_id) == nullptr) {
      util::LogWarn("[Alliance] Guild {} was in missing alliance {}.",
                    guild->id, guild->alliance_id);
      ClearGuild(*guild);
      PersistGuildAndMembers(*guild);
      continue;
    }
    placed.emplace_back(guild->alliance_seq, guild.get());
  }
  std::ranges::sort(placed, {}, &std::pair<uint32_t, Guild*>::first);
  for (const auto& [seq, guild] : placed) {
    Find(guild->alliance_id)->AddGuild(guild->id);
  }
  std::erase_if(alliances_, [this](const std::unique_ptr<Alliance>& alliance) {
    if (alliance->guild_ids.empty()) {
      util::LogWarn("[Alliance] Alliance {} ({}) has no guild, removed.",
                    alliance->id, alliance->name);
      PersistAllianceRemoved(alliance->id);
      return true;
    }
    return false;
  });
  for (const std::unique_ptr<Alliance>& alliance : alliances_) {
    const std::vector<const Guild*> members = GuildsOf(*alliance);
    const bool has_master =
        std::ranges::any_of(members, [](const Guild* guild) {
          return std::ranges::any_of(
              guild->members, [](const GuildMemberState& member) {
                return member.alliance_grade == AllianceGrade::kMaster;
              });
        });
    if (has_master || members.empty()) {
      continue;
    }
    Guild* first = guilds_.FindGuild(members.front()->id);
    if (const GuildMemberState* master = first->master()) {
      GuildMemberState* promoted = first->FindMember(master->character_id);
      promoted->alliance_grade = AllianceGrade::kMaster;
      guilds_.PersistMember(*first, *promoted);
      util::LogWarn("[Alliance] Alliance {} had no master, {} promoted.",
                    alliance->id, promoted->character_id);
    }
  }
}

Alliance* AllianceService::Find(const uint32_t alliance_id) {
  const auto found = std::ranges::lower_bound(
      alliances_, alliance_id, {},
      [](const std::unique_ptr<Alliance>& alliance) { return alliance->id; });
  if (found == alliances_.end() || found->get()->id != alliance_id) {
    return nullptr;
  }
  return found->get();
}

const Alliance* AllianceService::Find(const uint32_t alliance_id) const {
  const auto found = std::ranges::lower_bound(
      alliances_, alliance_id, {},
      [](const std::unique_ptr<Alliance>& alliance) { return alliance->id; });
  if (found == alliances_.end() || found->get()->id != alliance_id) {
    return nullptr;
  }
  return found->get();
}

Alliance* AllianceService::AllianceOf(const Guild& guild) {
  if (guild.alliance_id == 0) {
    return nullptr;
  }
  Alliance* alliance = Find(guild.alliance_id);
  return alliance != nullptr && !alliance->creating() ? alliance : nullptr;
}

bool AllianceService::IsNameTaken(const std::string_view name) const {
  return std::ranges::any_of(
      alliances_, [name](const std::unique_ptr<Alliance>& alliance) {
        return util::EqualsIgnoreCase(alliance->name, name);
      });
}

std::vector<const Guild*> AllianceService::GuildsOf(const Alliance& alliance) {
  std::vector<const Guild*> guilds;
  guilds.reserve(alliance.guild_ids.size());
  for (const uint32_t guild_id : alliance.guild_ids) {
    if (const Guild* guild = guilds_.FindGuild(guild_id)) {
      guilds.push_back(guild);
    }
  }
  return guilds;
}

Alliance* AllianceService::LedBy(const uint32_t character_id,
                                 const bool allow_sub_master) {
  const Guild* guild = guilds_.GuildOf(character_id);
  if (guild == nullptr) {
    return nullptr;
  }
  Alliance* alliance = AllianceOf(*guild);
  if (alliance == nullptr) {
    return nullptr;
  }
  const AllianceGrade grade = guild->FindMember(character_id)->alliance_grade;
  if (grade == AllianceGrade::kMaster ||
      (allow_sub_master && grade == AllianceGrade::kSubMaster)) {
    return alliance;
  }
  return nullptr;
}

bool AllianceService::CanChangeGuild(const Guild& guild) const {
  return std::ranges::none_of(
      alliances_, [&guild](const std::unique_ptr<Alliance>& alliance) {
        return alliance->creating() && alliance->HasGuild(guild.id);
      });
}

void AllianceService::FillMembership(GuildMembership& membership) const {
  if (membership.alliance_id == 0) {
    return;
  }
  const Alliance* alliance = Find(membership.alliance_id);
  if (alliance == nullptr || alliance->creating()) {
    membership.alliance_id = 0;
    membership.alliance_grade = AllianceGrade::kNone;
    return;
  }
  membership.alliance_name = alliance->name;
  membership.alliance_max_member_num = alliance->max_member_num;
}

void AllianceService::Broadcast(const Alliance& alliance, net::OutPacket packet,
                                const uint32_t except_guild_id) {
  const auto shared = std::make_shared<const net::OutPacket>(std::move(packet));
  for (const uint32_t guild_id : alliance.guild_ids) {
    const Guild* guild = guilds_.FindGuild(guild_id);
    if (guild == nullptr || guild_id == except_guild_id) {
      continue;
    }
    for (const GuildMemberState& member : guild->members) {
      if (member.online) {
        guilds_.Send(member.character_id, shared);
      }
    }
  }
}

void AllianceService::SendLoad(const uint32_t character_id,
                               const Guild* guild) {
  const Alliance* alliance = guild != nullptr ? AllianceOf(*guild) : nullptr;
  guilds_.Send(character_id, packets::AllianceLoadDone(alliance));
  if (alliance == nullptr) {
    return;
  }
  const std::vector<const Guild*> members = GuildsOf(*alliance);
  guilds_.Send(character_id, packets::AllianceLoadGuildDone(members));
}

void AllianceService::SendNotice(const uint32_t character_id,
                                 const std::string_view text) {
  guilds_.Send(character_id, SystemLine(text));
}

void AllianceService::Refund(const uint32_t character_id,
                             const uint64_t request_id,
                             const db::PendingMoneySource source,
                             const int32_t money, net::OutPacket packet) {
  guilds_.Refund(character_id, request_id, source, money,
                 std::make_shared<const net::OutPacket>(std::move(packet)));
}

void AllianceService::DeliverRefund(const uint32_t character_id,
                                    const uint64_t request_id,
                                    const int32_t money,
                                    net::OutPacket packet) {
  guilds_.DeliverRefund(
      character_id, request_id, money,
      std::make_shared<const net::OutPacket>(std::move(packet)));
}

void AllianceService::RemoveGuild(Alliance& alliance, Guild& guild,
                                  const bool kicked) {
  const uint32_t guild_id = guild.id;
  util::LogInfo("[Alliance] Guild {} left alliance {} ({}){}.", guild_id,
                alliance.id, alliance.name, kicked ? ", kicked" : "");
  alliance.RemoveGuild(guild_id);
  ClearGuild(guild);
  std::erase_if(invites_, [guild_id](const PendingInvite& invite) {
    return invite.guild_id == guild_id;
  });
  const auto shared = std::make_shared<const net::OutPacket>(
      packets::AllianceWithdrawDone(alliance, guild, kicked));
  for (const uint32_t other_id : alliance.guild_ids) {
    if (const Guild* other = guilds_.FindGuild(other_id)) {
      for (const GuildMemberState& member : other->members) {
        if (member.online) {
          guilds_.Send(member.character_id, shared);
        }
      }
    }
  }
  for (const GuildMemberState& member : guild.members) {
    if (member.online) {
      guilds_.Send(member.character_id, shared);
    }
  }
  PersistGuildAndMembers(guild);
  guilds_.SyncMemberships(guild, false);
}

void AllianceService::DestroyAlliance(Alliance& alliance) {
  const uint32_t alliance_id = alliance.id;
  util::LogInfo("[Alliance] Alliance {} ({}) was destroyed.", alliance_id,
                alliance.name);
  Broadcast(alliance, packets::AllianceDestroyDone(alliance_id));
  for (const uint32_t guild_id : alliance.guild_ids) {
    if (Guild* guild = guilds_.FindGuild(guild_id)) {
      ClearGuild(*guild);
      PersistGuildAndMembers(*guild);
      guilds_.SyncMemberships(*guild, false);
    }
  }
  std::erase_if(invites_, [alliance_id](const PendingInvite& invite) {
    return invite.alliance_id == alliance_id;
  });
  PersistAllianceRemoved(alliance_id);
  std::erase_if(alliances_,
                [alliance_id](const std::unique_ptr<Alliance>& entry) {
                  return entry->id == alliance_id;
                });
}

void AllianceService::SyncAllianceMemberships(const Alliance& alliance) {
  for (const uint32_t guild_id : alliance.guild_ids) {
    if (const Guild* guild = guilds_.FindGuild(guild_id)) {
      guilds_.SyncMemberships(*guild, false);
    }
  }
}

void AllianceService::PersistAlliance(const Alliance& alliance) {
  guilds_.database_.Run(
      guilds_.db_shard_key(),
      [world_id = guilds_.world_id_,
       row = MakeAllianceRow(alliance)](db::Connection& connection) {
        return db::SaveAllianceState(connection, world_id, row);
      });
}

void AllianceService::PersistAllianceRemoved(const uint32_t alliance_id) {
  guilds_.database_.Run(
      guilds_.db_shard_key(),
      [world_id = guilds_.world_id_, alliance_id](db::Connection& connection) {
        return db::DeleteAlliance(connection, world_id, alliance_id);
      });
}

void AllianceService::PersistGuildAndMembers(const Guild& guild) {
  const db::GuildAllianceRow row{.guild_id = guild.id,
                                 .alliance_id = guild.alliance_id,
                                 .alliance_seq = guild.alliance_seq};
  guilds_.database_.Run(
      guilds_.db_shard_key(),
      [world_id = guilds_.world_id_, row](db::Connection& connection) {
        return db::SaveGuildAlliance(connection, world_id, row);
      });
  for (const GuildMemberState& member : guild.members) {
    guilds_.PersistMember(guild, member);
  }
}

void AllianceService::OnMemberOnline(const Guild& guild,
                                     const uint32_t character_id,
                                     const bool online) {
  if (const Alliance* alliance = AllianceOf(guild)) {
    Broadcast(*alliance,
              packets::AllianceNotifyLoginOrLogout(
                  alliance->id, guild.id, character_id, online, online),
              guild.id);
  }
}

void AllianceService::OnMemberChanged(const Guild& guild,
                                      const GuildMemberState& member) {
  if (const Alliance* alliance = AllianceOf(guild)) {
    Broadcast(*alliance,
              packets::AllianceChangeLevelOrJob(alliance->id, guild.id,
                                                member.character_id,
                                                member.level, member.job),
              guild.id);
  }
}

void AllianceService::OnGuildChanged(const Guild& guild) {
  if (const Alliance* alliance = AllianceOf(guild)) {
    Broadcast(*alliance, packets::AllianceUpdateGuildInfo(alliance->id, guild),
              guild.id);
  }
}

AllianceService::MasterChange AllianceService::OnGuildMasterChanging(
    Guild& guild, const uint32_t old_master, const uint32_t new_master) {
  if (AllianceOf(guild) == nullptr) {
    return {};
  }
  GuildMemberState* old_member = guild.FindMember(old_master);
  GuildMemberState* new_member = guild.FindMember(new_master);
  const AllianceGrade moved = old_member->alliance_grade;
  new_member->alliance_grade = moved;
  old_member->alliance_grade = AllianceGrade::kMember1;
  return MasterChange{.alliance_id = guild.alliance_id,
                      .alliance_master = moved == AllianceGrade::kMaster};
}

// ChangeMaster_Done makes the old master grade 2, so 32 follows to fix it
void AllianceService::OnGuildMasterChanged(const Guild& guild,
                                           const uint32_t old_master,
                                           const uint32_t new_master,
                                           const MasterChange change) {
  const Alliance* alliance = Find(change.alliance_id);
  if (alliance == nullptr) {
    return;
  }
  if (change.alliance_master) {
    Broadcast(*alliance, packets::AllianceChangeMasterDone(
                             alliance->id, old_master, new_master));
  }
  Broadcast(*alliance, packets::AllianceUpdateGuildInfo(alliance->id, guild));
}

void AllianceService::OnGuildDisbanding(Guild& guild) {
  Alliance* alliance = AllianceOf(guild);
  if (alliance == nullptr) {
    return;
  }
  if (alliance->guild_ids.size() <= 1) {
    DestroyAlliance(*alliance);
    return;
  }
  const GuildMemberState* master = guild.master();
  if (master != nullptr && master->alliance_grade == AllianceGrade::kMaster) {
    const auto next = std::ranges::find_if(
        alliance->guild_ids,
        [&guild](const uint32_t guild_id) { return guild_id != guild.id; });
    Guild* heir_guild =
        next != alliance->guild_ids.end() ? guilds_.FindGuild(*next) : nullptr;
    const GuildMemberState* heir_master =
        heir_guild != nullptr ? heir_guild->master() : nullptr;
    if (heir_master != nullptr) {
      GuildMemberState* heir =
          heir_guild->FindMember(heir_master->character_id);
      heir->alliance_grade = AllianceGrade::kMaster;
      guilds_.PersistMember(*heir_guild, *heir);
      Broadcast(*alliance,
                packets::AllianceChangeMasterDone(
                    alliance->id, master->character_id, heir->character_id));
      guilds_.SendMembership(*heir_guild, heir->character_id, false);
    }
  }
  RemoveGuild(*alliance, guild, false);
}

void AllianceService::OnUserGone(const uint32_t character_id) {
  std::erase_if(invites_, [character_id](const PendingInvite& invite) {
    return invite.inviter_id == character_id || invite.to_id == character_id;
  });
}

void AllianceService::Load(const uint32_t character_id) {
  guilds_.SubmitClientRequest([this, character_id] {
    if (guilds_.Online(character_id) == nullptr) {
      return;
    }
    SendLoad(character_id, guilds_.GuildOf(character_id));
  });
}

void AllianceService::Withdraw(const uint32_t character_id) {
  guilds_.SubmitClientRequest([this, character_id] {
    Guild* guild = guilds_.GuildOf(character_id);
    if (guild == nullptr) {
      return;
    }
    const GuildMemberState* member = guild->FindMember(character_id);
    Alliance* alliance = AllianceOf(*guild);
    if (alliance == nullptr || member->grade != GuildGrade::kMaster) {
      util::LogWarn("[Alliance] {} may not withdraw guild {}.", character_id,
                    guild->id);
      return;
    }
    if (member->alliance_grade == AllianceGrade::kMaster) {
      guilds_.Send(character_id, packets::AllianceWithdrawFailed());
      return;
    }
    RemoveGuild(*alliance, *guild, false);
  });
}

void AllianceService::Invite(const uint32_t character_id,
                             std::string guild_name) {
  guilds_.SubmitClientRequest([this, character_id,
                               guild_name = std::move(guild_name)] {
    const GuildCharacter* inviter = guilds_.Online(character_id);
    Alliance* alliance = LedBy(character_id, false);
    if (inviter == nullptr || alliance == nullptr || guild_name.empty() ||
        !util::IsPrintableAscii(guild_name, kInviteGuildNameMaxLength)) {
      util::LogWarn("[Alliance] {} sent an invalid alliance invite.",
                    character_id);
      return;
    }
    if (alliance->full()) {
      util::LogWarn("[Alliance] {} invited into full alliance {}.",
                    character_id, alliance->id);
      return;
    }
    const auto target = std::ranges::find_if(
        guilds_.guilds_, [&guild_name](const std::unique_ptr<Guild>& guild) {
          return util::EqualsIgnoreCase(guild->name, guild_name);
        });
    if (target == guilds_.guilds_.end()) {
      guilds_.Send(character_id, packets::AllianceInviteFailed(
                                     AllianceError::kGuildNotExist));
      return;
    }
    const Guild& guild = **target;
    if (guild.alliance_id != 0 || !CanChangeGuild(guild)) {
      guilds_.Send(character_id, packets::AllianceInviteFailed(
                                     AllianceError::kAlreadyInAlliance));
      return;
    }
    const GuildMemberState* master = guild.master();
    const GuildCharacter* master_online =
        master != nullptr ? guilds_.Online(master->character_id) : nullptr;
    if (master_online == nullptr || master_online->cash_shop ||
        master_online->channel_id != inviter->channel_id) {
      guilds_.Send(character_id, packets::AllianceInviteFailed(
                                     AllianceError::kGuildMasterNotInChannel));
      return;
    }
    const AllianceClock::time_point now = AllianceClock::now();
    std::erase_if(invites_, [now](const PendingInvite& invite) {
      return invite.expires <= now;
    });
    if (std::ranges::any_of(invites_, [&guild](const PendingInvite& invite) {
          return invite.guild_id == guild.id;
        })) {
      SendNotice(character_id,
                 std::format("The {} guild already has an alliance invitation.",
                             guild.name));
      return;
    }
    if (invites_.size() >= kMaxPendingAllianceInvites) {
      util::LogWarn("[Alliance] World {} has too many pending invites.",
                    guilds_.world_id_);
      return;
    }
    invites_.push_back(PendingInvite{.alliance_id = alliance->id,
                                     .inviter_id = character_id,
                                     .guild_id = guild.id,
                                     .to_id = master->character_id,
                                     .expires = now + kAllianceInviteTimeout});
    guilds_.Send(master->character_id,
                 packets::AllianceReqInvite(character_id, inviter->name,
                                            alliance->name));
  });
}

void AllianceService::Join(const uint32_t character_id,
                           const uint32_t inviter_id, std::string guild_name) {
  guilds_.SubmitClientRequest([this, character_id, inviter_id,
                               guild_name = std::move(guild_name)] {
    const AllianceClock::time_point now = AllianceClock::now();
    const auto invite =
        std::ranges::find_if(invites_, [&](const PendingInvite& pending) {
          return pending.to_id == character_id &&
                 pending.inviter_id == inviter_id && pending.expires > now;
        });
    if (invite == invites_.end()) {
      util::LogWarn("[Alliance] {} joined with no invite from {}.",
                    character_id, inviter_id);
      return;
    }
    const PendingInvite accepted = *invite;
    invites_.erase(invite);
    Guild* guild = guilds_.GuildOf(character_id);
    if (guild == nullptr || guild->id != accepted.guild_id ||
        guild->FindMember(character_id)->grade != GuildGrade::kMaster ||
        !util::EqualsIgnoreCase(guild->name, guild_name)) {
      util::LogWarn("[Alliance] {} answered an invite for another guild.",
                    character_id);
      return;
    }
    if (guild->alliance_id != 0 || !CanChangeGuild(*guild)) {
      guilds_.Send(character_id, packets::AllianceInviteFailed(
                                     AllianceError::kAlreadyInAlliance));
      return;
    }
    Alliance* alliance = Find(accepted.alliance_id);
    if (alliance == nullptr || alliance->creating() || alliance->full()) {
      guilds_.Send(character_id,
                   packets::AllianceInviteFailed(AllianceError::kUnknown));
      return;
    }
    uint32_t seq = 0;
    for (const uint32_t member_id : alliance->guild_ids) {
      if (const Guild* member = guilds_.FindGuild(member_id)) {
        seq = std::max(seq, member->alliance_seq);
      }
    }
    alliance->AddGuild(guild->id);
    SetGuildGrades(*guild, alliance->id, seq + 1, AllianceGrade::kSubMaster);
    PersistGuildAndMembers(*guild);
    util::LogInfo("[Alliance] Guild {} joined alliance {} ({}).", guild->id,
                  alliance->id, alliance->name);
    Broadcast(*alliance, packets::AllianceInviteDone(*alliance, *guild));
    guilds_.SyncMemberships(*guild, false);
  });
}

void AllianceService::Kick(const uint32_t character_id, const uint32_t guild_id,
                           const uint32_t alliance_id) {
  guilds_.SubmitClientRequest([this, character_id, guild_id, alliance_id] {
    Alliance* alliance = LedBy(character_id, false);
    const Guild* own = guilds_.GuildOf(character_id);
    Guild* target = guilds_.FindGuild(guild_id);
    if (alliance == nullptr || alliance->id != alliance_id ||
        target == nullptr || !alliance->HasGuild(guild_id) ||
        own->id == guild_id) {
      util::LogWarn("[Alliance] {} may not kick guild {} from alliance {}.",
                    character_id, guild_id, alliance_id);
      return;
    }
    RemoveGuild(*alliance, *target, true);
  });
}

void AllianceService::ChangeMaster(const uint32_t character_id,
                                   const uint32_t target_id) {
  guilds_.SubmitClientRequest([this, character_id, target_id] {
    Alliance* alliance = LedBy(character_id, false);
    Guild* own = guilds_.GuildOf(character_id);
    Guild* target_guild = guilds_.GuildOf(target_id);
    if (alliance == nullptr || target_guild == nullptr || target_guild == own ||
        !alliance->HasGuild(target_guild->id)) {
      util::LogWarn("[Alliance] {} may not hand alliance {} to {}.",
                    character_id, alliance != nullptr ? alliance->id : 0,
                    target_id);
      return;
    }
    GuildMemberState* target = target_guild->FindMember(target_id);
    const GuildCharacter* online = guilds_.Online(target_id);
    if (target->alliance_grade != AllianceGrade::kSubMaster ||
        online == nullptr || online->cash_shop) {
      util::LogWarn("[Alliance] {} may not become master of alliance {}.",
                    target_id, alliance->id);
      return;
    }
    GuildMemberState* master = own->FindMember(character_id);
    master->alliance_grade = AllianceGrade::kSubMaster;
    target->alliance_grade = AllianceGrade::kMaster;
    guilds_.PersistMember(*own, *master);
    guilds_.PersistMember(*target_guild, *target);
    util::LogInfo("[Alliance] {} handed alliance {} to {}.", character_id,
                  alliance->id, target_id);
    Broadcast(*alliance, packets::AllianceChangeMasterDone(
                             alliance->id, character_id, target_id));
    guilds_.SendMembership(*own, character_id, false);
    guilds_.SendMembership(*target_guild, target_id, false);
  });
}

void AllianceService::SetGradeNames(
    const uint32_t character_id,
    std::array<std::string, kAllianceGradeCount> names) {
  guilds_.SubmitClientRequest([this, character_id, names = std::move(names)] {
    Alliance* alliance = LedBy(character_id, true);
    if (alliance == nullptr || !IsValidAllianceGradeNames(names)) {
      util::LogWarn("[Alliance] {} sent invalid alliance grade names.",
                    character_id);
      return;
    }
    const std::vector<const Guild*> members = GuildsOf(*alliance);
    for (size_t index = 0; index < names.size(); ++index) {
      if (!names[index].empty()) {
        continue;
      }
      const auto cleared = static_cast<AllianceGrade>(index + 1);
      const bool held = std::ranges::any_of(members, [cleared](const Guild* g) {
        return std::ranges::any_of(g->members,
                                   [cleared](const GuildMemberState& member) {
                                     return member.alliance_grade == cleared;
                                   });
      });
      if (held) {
        util::LogWarn("[Alliance] {} cleared alliance grade {} still held.",
                      character_id, index + 1);
        return;
      }
    }
    alliance->grade_names = names;
    PersistAlliance(*alliance);
    Broadcast(*alliance, packets::AllianceSetGradeNameDone(*alliance));
  });
}

void AllianceService::ChangeGrade(const uint32_t character_id,
                                  const uint32_t target_id, const bool raise,
                                  const uint32_t guild_id) {
  guilds_.SubmitClientRequest([this, character_id, target_id, raise, guild_id] {
    Alliance* alliance = LedBy(character_id, true);
    Guild* guild = guilds_.FindGuild(guild_id);
    if (alliance == nullptr || target_id == character_id) {
      util::LogWarn("[Alliance] {} may not change alliance grades.",
                    character_id);
      return;
    }
    GuildMemberState* target = guild != nullptr && alliance->HasGuild(guild_id)
                                   ? guild->FindMember(target_id)
                                   : nullptr;
    if (target == nullptr) {
      guilds_.Send(character_id,
                   packets::AllianceChangeGradeFail(AllianceError::kUnknown));
      return;
    }
    const auto grade =
        static_cast<int32_t>(std::to_underlying(target->alliance_grade));
    const auto max_grade = static_cast<int32_t>(
        std::to_underlying(GetAllianceMaxGrade(*alliance)));
    const int32_t base =
        static_cast<int32_t>(std::to_underlying(AllianceGrade::kMember1));
    const bool allowed =
        raise ? grade > base : grade >= base && grade < max_grade;
    if (!allowed) {
      util::LogWarn("[Alliance] {} may not move {} from alliance grade {}.",
                    character_id, target_id, grade);
      return;
    }
    target->alliance_grade =
        static_cast<AllianceGrade>(raise ? grade - 1 : grade + 1);
    guilds_.PersistMember(*guild, *target);
    Broadcast(*alliance, packets::AllianceChangeGradeDone(
                             target_id, target->alliance_grade));
    guilds_.SendMembership(*guild, target_id, false);
  });
}

void AllianceService::AnswerInvite(const uint32_t character_id,
                                   const AllianceInviteAnswer answer,
                                   std::string inviter_name) {
  guilds_.SubmitClientRequest([this, character_id, answer,
                               inviter_name = std::move(inviter_name)] {
    const auto invite =
        std::ranges::find_if(invites_, [&](const PendingInvite& pending) {
          const GuildCharacter* inviter = guilds_.Online(pending.inviter_id);
          return pending.to_id == character_id && inviter != nullptr &&
                 util::EqualsIgnoreCase(inviter->name, inviter_name);
        });
    if (invite == invites_.end()) {
      return;
    }
    const PendingInvite answered = *invite;
    invites_.erase(invite);
    const Guild* guild = guilds_.FindGuild(answered.guild_id);
    const std::string_view name =
        guild != nullptr ? std::string_view(guild->name) : "That";
    switch (answer) {
      case AllianceInviteAnswer::kBlockedByOpt:
        SendNotice(answered.inviter_id,
                   std::format("The {} guild master is not accepting "
                               "alliance invitations.",
                               name));
        return;
      case AllianceInviteAnswer::kAlreadyInvited:
        SendNotice(answered.inviter_id,
                   std::format("The {} guild master is answering another "
                               "alliance invitation.",
                               name));
        return;
      case AllianceInviteAnswer::kRejected:
        SendNotice(answered.inviter_id,
                   std::format("The {} guild declined the alliance invitation.",
                               name));
        return;
    }
  });
}

void AllianceService::Chat(const uint32_t character_id, std::string text) {
  guilds_.SubmitClientRequest([this, character_id, text = std::move(text)] {
    const Guild* guild = guilds_.GuildOf(character_id);
    const GuildCharacter* speaker = guilds_.Online(character_id);
    const Alliance* alliance = guild != nullptr ? AllianceOf(*guild) : nullptr;
    if (alliance == nullptr || speaker == nullptr) {
      return;
    }
    const auto shared = std::make_shared<const net::OutPacket>(
        net::packets::field::GroupMessage(
            net::packets::field::GroupMessageType::kAlliance, speaker->name,
            text));
    for (const uint32_t guild_id : alliance->guild_ids) {
      const Guild* member_guild = guilds_.FindGuild(guild_id);
      if (member_guild == nullptr) {
        continue;
      }
      for (const GuildMemberState& member : member_guild->members) {
        if (member.online && member.character_id != character_id) {
          guilds_.Send(member.character_id, shared);
        }
      }
    }
  });
}

void AllianceService::Create(
    const uint32_t character_id, const uint32_t partner_id, std::string name,
    std::shared_ptr<user::CharacterSnapshot> snapshot) {
  guilds_.Submit([this, character_id, partner_id, name = std::move(name),
                  snapshot = std::move(snapshot)] {
    const uint64_t request_id = snapshot->save_seq;
    const auto refuse = [this, character_id,
                         request_id](const std::string_view text) {
      Refund(character_id, request_id, db::PendingMoneySource::kAllianceCreate,
             constants::kAllianceCreateMoney, SystemLine(text));
    };
    const GuildCharacter* creator = guilds_.Online(character_id);
    const GuildCharacter* partner = guilds_.Online(partner_id);
    Guild* creator_guild = guilds_.GuildOf(character_id);
    Guild* partner_guild = guilds_.GuildOf(partner_id);
    if (creator == nullptr || partner == nullptr || partner->cash_shop ||
        partner->channel_id != creator->channel_id) {
      refuse("Both guild masters must be on this channel.");
      return;
    }
    if (creator_guild == nullptr || partner_guild == nullptr ||
        creator_guild == partner_guild ||
        creator_guild->FindMember(character_id)->grade != GuildGrade::kMaster ||
        partner_guild->FindMember(partner_id)->grade != GuildGrade::kMaster) {
      refuse("Only two masters of different guilds can form an alliance.");
      return;
    }
    if (creator_guild->alliance_id != 0 || partner_guild->alliance_id != 0 ||
        !CanChangeGuild(*creator_guild) || !CanChangeGuild(*partner_guild)) {
      refuse("A guild in an alliance cannot form another one.");
      return;
    }
    if (!IsValidAllianceName(name) || IsNameTaken(name)) {
      Refund(character_id, request_id, db::PendingMoneySource::kAllianceCreate,
             constants::kAllianceCreateMoney,
             packets::AllianceChangeNameFailed());
      return;
    }
    auto& alliance = *alliances_.emplace_back(std::make_unique<Alliance>());
    alliance.id = next_alliance_id_++;
    alliance.name = name;
    for (size_t grade = 0; grade < kAllianceGradeCount; ++grade) {
      alliance.grade_names[grade] =
          constants::kAllianceDefaultGradeNames[grade];
    }
    alliance.guild_ids = {creator_guild->id, partner_guild->id};
    alliance.max_member_num = constants::kAllianceInitialMaxMembers;
    alliance.phase = AlliancePhase::kCreating;
    std::array<db::GuildAllianceRow, 2> guild_rows = {
        db::GuildAllianceRow{.guild_id = creator_guild->id,
                             .alliance_id = alliance.id,
                             .alliance_seq = 1},
        db::GuildAllianceRow{.guild_id = partner_guild->id,
                             .alliance_id = alliance.id,
                             .alliance_seq = 2},
    };
    std::ranges::sort(guild_rows, {}, &db::GuildAllianceRow::guild_id);
    std::vector<db::GuildMemberAllianceRow> member_rows;
    member_rows.reserve(creator_guild->members.size() +
                        partner_guild->members.size());
    const auto add_members = [&](const Guild& guild,
                                 const AllianceGrade master_grade) {
      for (const GuildMemberState& member : guild.members) {
        member_rows.push_back(db::GuildMemberAllianceRow{
            .character_id = member.character_id,
            .guild_id = guild.id,
            .alliance_grade = static_cast<int32_t>(
                std::to_underlying(member.grade == GuildGrade::kMaster
                                       ? master_grade
                                       : AllianceGrade::kMember1))});
      }
    };
    add_members(*creator_guild, AllianceGrade::kMaster);
    add_members(*partner_guild, AllianceGrade::kSubMaster);
    std::ranges::sort(member_rows, {},
                      &db::GuildMemberAllianceRow::character_id);
    const db::PendingMoneyRow refund{
        .character_id = character_id,
        .request_id = request_id,
        .source = db::PendingMoneySource::kAllianceCreate,
        .money = constants::kAllianceCreateMoney,
        .created_at = util::NowUnixMillis()};
    guilds_.database_.Run(
        character_id, guilds_.context_.get_executor(),
        [world_id = guilds_.world_id_, row = MakeAllianceRow(alliance),
         guild_rows, member_rows = std::move(member_rows), snapshot,
         refund](db::Connection& connection) {
          return db::CreateAlliance(connection, world_id, row, guild_rows,
                                    member_rows, user::ToRows(*snapshot),
                                    refund);
        },
        [this, character_id, request_id, alliance_id = alliance.id](
            const db::Result<db::AlliancePaidOutcome> outcome) {
          OnCreated(character_id, request_id, alliance_id, outcome);
        });
  });
}

void AllianceService::OnCreated(
    const uint32_t character_id, const uint64_t request_id,
    const uint32_t alliance_id,
    const db::Result<db::AlliancePaidOutcome>& outcome) {
  Alliance* alliance = Find(alliance_id);
  if (alliance == nullptr) {
    return;
  }
  const auto drop = [this, alliance_id] {
    std::erase_if(alliances_,
                  [alliance_id](const std::unique_ptr<Alliance>& entry) {
                    return entry->id == alliance_id;
                  });
  };
  if (!outcome) {
    util::LogError("[Alliance] Alliance {} of {} was not created: {}",
                   alliance->name, character_id, outcome.error().message);
    drop();
    Refund(character_id, request_id, db::PendingMoneySource::kAllianceCreate,
           constants::kAllianceCreateMoney,
           SystemLine("The alliance could not be formed. Please try again."));
    return;
  }
  if (*outcome == db::AlliancePaidOutcome::kNameUsed) {
    drop();
    DeliverRefund(character_id, request_id, constants::kAllianceCreateMoney,
                  packets::AllianceChangeNameFailed());
    return;
  }
  if (*outcome != db::AlliancePaidOutcome::kSaved) {
    util::LogError("[Alliance] Alliance {} of {} was not created: {}",
                   alliance->name, character_id,
                   *outcome == db::AlliancePaidOutcome::kStaleCharacter
                       ? "a newer save is stored"
                       : "a guild was disbanded");
    drop();
    DeliverRefund(
        character_id, request_id, constants::kAllianceCreateMoney,
        SystemLine("The alliance could not be formed. Please try again."));
    return;
  }
  alliance->phase = AlliancePhase::kFormed;
  const std::array<AllianceGrade, 2> master_grades = {
      AllianceGrade::kMaster, AllianceGrade::kSubMaster};
  std::vector<uint32_t> present;
  for (size_t index = 0; index < alliance->guild_ids.size(); ++index) {
    Guild* guild = guilds_.FindGuild(alliance->guild_ids[index]);
    if (guild == nullptr) {
      continue;
    }
    SetGuildGrades(*guild, alliance->id, static_cast<uint32_t>(index + 1),
                   master_grades[std::min(index, master_grades.size() - 1)]);
    PersistGuildAndMembers(*guild);
    present.push_back(guild->id);
  }
  alliance->guild_ids = std::move(present);
  if (alliance->guild_ids.empty()) {
    DestroyAlliance(*alliance);
    Refund(character_id, request_id, db::PendingMoneySource::kAllianceCreate,
           constants::kAllianceCreateMoney,
           SystemLine("The alliance could not be formed. Please try again."));
    return;
  }
  util::LogInfo("[Alliance] {} formed alliance {} ({}).", character_id,
                alliance->name, alliance->id);
  const std::vector<const Guild*> members = GuildsOf(*alliance);
  Broadcast(*alliance, packets::AllianceCreateDone(*alliance, members));
  SyncAllianceMemberships(*alliance);
}

void AllianceService::IncreaseCapacity(
    const uint32_t character_id,
    std::shared_ptr<user::CharacterSnapshot> snapshot) {
  guilds_.Submit([this, character_id, snapshot = std::move(snapshot)] {
    const uint64_t request_id = snapshot->save_seq;
    const auto refuse = [this, character_id,
                         request_id](const std::string_view text) {
      Refund(character_id, request_id,
             db::PendingMoneySource::kAllianceMaxMembers,
             constants::kAllianceIncreaseMaxMembersMoney, SystemLine(text));
    };
    Alliance* alliance = LedBy(character_id, false);
    if (alliance == nullptr || alliance->raising()) {
      refuse("Only the alliance master can add guild slots.");
      return;
    }
    if (alliance->max_member_num >= constants::kAllianceMaxMembers) {
      refuse("The alliance already has the most guild slots.");
      return;
    }
    alliance->phase = AlliancePhase::kRaising;
    const uint32_t alliance_id = alliance->id;
    const uint32_t max_member_num = alliance->max_member_num + 1;
    const db::PendingMoneyRow refund{
        .character_id = character_id,
        .request_id = request_id,
        .source = db::PendingMoneySource::kAllianceMaxMembers,
        .money = constants::kAllianceIncreaseMaxMembersMoney,
        .created_at = util::NowUnixMillis()};
    guilds_.database_.Run(
        character_id, guilds_.context_.get_executor(),
        [world_id = guilds_.world_id_, alliance_id, max_member_num, snapshot,
         refund](db::Connection& connection) {
          return db::SaveAllianceCapacity(connection, world_id, alliance_id,
                                          max_member_num,
                                          user::ToRows(*snapshot), refund);
        },
        [this, character_id, request_id, alliance_id,
         max_member_num](const db::Result<db::AlliancePaidOutcome>& outcome) {
          Alliance* raised = Find(alliance_id);
          if (raised != nullptr) {
            raised->phase = AlliancePhase::kFormed;
          }
          if (!outcome) {
            util::LogError("[Alliance] Alliance {} capacity was not raised: {}",
                           alliance_id, outcome.error().message);
            Refund(character_id, request_id,
                   db::PendingMoneySource::kAllianceMaxMembers,
                   constants::kAllianceIncreaseMaxMembersMoney,
                   SystemLine("The guild slot could not be added. Please try "
                              "again."));
            return;
          }
          if (*outcome != db::AlliancePaidOutcome::kSaved) {
            util::LogError("[Alliance] Alliance {} capacity was not raised.",
                           alliance_id);
            DeliverRefund(
                character_id, request_id,
                constants::kAllianceIncreaseMaxMembersMoney,
                SystemLine("The guild slot could not be added. Please try "
                           "again."));
            return;
          }
          if (raised == nullptr) {
            util::LogError("[Alliance] Alliance {} capacity was not raised.",
                           alliance_id);
            Refund(character_id, request_id,
                   db::PendingMoneySource::kAllianceMaxMembers,
                   constants::kAllianceIncreaseMaxMembersMoney,
                   SystemLine("The guild slot could not be added. Please try "
                              "again."));
            return;
          }
          raised->max_member_num =
              std::max(raised->max_member_num, max_member_num);
          util::LogInfo("[Alliance] Alliance {} now holds {} guilds.",
                        alliance_id, raised->max_member_num);
          Broadcast(*raised, packets::AllianceUpdateAllianceInfo(*raised));
          SyncAllianceMemberships(*raised);
        });
  });
}

void AllianceService::ChangeName(const uint32_t character_id,
                                 std::string name) {
  guilds_.Submit([this, character_id, name = std::move(name)] {
    Alliance* alliance = LedBy(character_id, false);
    const GuildCharacter* changer = guilds_.Online(character_id);
    if (alliance == nullptr || changer == nullptr) {
      return;
    }
    if (!IsValidAllianceName(name) ||
        (IsNameTaken(name) && !util::EqualsIgnoreCase(alliance->name, name))) {
      guilds_.Send(character_id, packets::AllianceChangeNameFailed());
      return;
    }
    alliance->name = name;
    PersistAlliance(*alliance);
    util::LogInfo("[Alliance] {} renamed alliance {} to {}.", character_id,
                  alliance->id, alliance->name);
    Broadcast(*alliance, packets::AllianceChangeNameDone(
                             alliance->id, alliance->name, changer->name));
    SyncAllianceMemberships(*alliance);
  });
}

void AllianceService::SetNotice(const uint32_t character_id,
                                std::string notice) {
  guilds_.Submit([this, character_id, notice = std::move(notice)] {
    Alliance* alliance = LedBy(character_id, true);
    if (alliance == nullptr ||
        !util::IsPrintableAscii(notice, constants::kAllianceNoticeMaxLength)) {
      return;
    }
    alliance->notice = notice;
    PersistAlliance(*alliance);
    Broadcast(*alliance, packets::AllianceSetNoticeDone(*alliance));
  });
}

void AllianceService::Destroy(const uint32_t character_id) {
  guilds_.Submit([this, character_id] {
    Alliance* alliance = LedBy(character_id, false);
    if (alliance == nullptr || alliance->raising()) {
      return;
    }
    DestroyAlliance(*alliance);
  });
}

}  // namespace lonems::world::alliance
