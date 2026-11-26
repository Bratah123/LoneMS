#include "world/guild/guild_service.h"

#include <algorithm>
#include <array>
#include <asio/post.hpp>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/database.h"
#include "db/guild_repository.h"
#include "db/pending_money_repository.h"
#include "game/constants/social/guild_constants.h"
#include "game/skill/guild/guild_skill.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "user/character_save.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/guild/guild.h"
#include "wz/skill_info.h"

namespace lonems::world::guild {

namespace {

namespace packets = net::packets::wvs_context;
namespace constants = game::constants;
using packets::GuildResultType;

constexpr int64_t kDayMillis = 86'400'000;
constexpr std::chrono::seconds kGuildCommitmentFlushInterval{15};
GuildMemberState MakeMemberState(const GuildCharacter& character,
                                 const GuildGrade grade) {
  return GuildMemberState{.character_id = character.character_id,
                          .name = character.name,
                          .job = character.job,
                          .level = character.level,
                          .grade = grade,
                          .online = true,
                          .alliance_grade = AllianceGrade::kNone,
                          .commitment = 0,
                          .day_commitment = 0,
                          .igp = 0,
                          .commitment_inc_time = 0};
}

GuildMemberState MakeMemberState(const db::GuildMemberRow& row) {
  return GuildMemberState{
      .character_id = row.character_id,
      .name = std::string(row.name.view()),
      .job = row.job,
      .level = row.level,
      .grade = static_cast<GuildGrade>(row.grade),
      .online = false,
      .alliance_grade = static_cast<AllianceGrade>(row.alliance_grade),
      .commitment = row.commitment,
      .day_commitment = row.day_commitment,
      .igp = row.igp,
      .commitment_inc_time = row.commitment_inc_time};
}

}  // namespace

db::GuildRow MakeGuildRow(const Guild& guild) {
  db::GuildRow row{
      .id = guild.id,
      .name = {},
      .grade_name_1 = {},
      .grade_name_2 = {},
      .grade_name_3 = {},
      .grade_name_4 = {},
      .grade_name_5 = {},
      .max_member_num = guild.max_member_num,
      .mark_bg = guild.mark_bg,
      .mark_bg_color = guild.mark_bg_color,
      .mark = guild.mark,
      .mark_color = guild.mark_color,
      .notice = {},
      .point = guild.point,
      .point_inc_time = guild.point_inc_time,
      .season_point = guild.season_point,
      .alliance_id = guild.alliance_id,
      .alliance_seq = guild.alliance_seq,
      .level = guild.level,
      .ggp = guild.ggp,
      .battle_sp = guild.battle_sp,
      .join_setting_set = static_cast<uint8_t>(guild.setting.set ? 1 : 0),
      .join_setting = guild.setting.join_setting,
      .join_req_level = guild.setting.join_req_level};
  row.name.assign(guild.name);
  row.grade_name_1.assign(guild.grade_names[0]);
  row.grade_name_2.assign(guild.grade_names[1]);
  row.grade_name_3.assign(guild.grade_names[2]);
  row.grade_name_4.assign(guild.grade_names[3]);
  row.grade_name_5.assign(guild.grade_names[4]);
  row.notice.assign(guild.notice);
  return row;
}

db::GuildMemberRow MakeGuildMemberRow(const uint32_t guild_id,
                                      const GuildMemberState& member) {
  db::GuildMemberRow row{
      .guild_id = guild_id,
      .character_id = member.character_id,
      .name = {},
      .job = static_cast<int16_t>(member.job),
      .level = static_cast<uint8_t>(member.level),
      .grade = std::to_underlying(member.grade),
      .alliance_grade = std::to_underlying(member.alliance_grade),
      .commitment = member.commitment,
      .day_commitment = member.day_commitment,
      .igp = member.igp,
      .commitment_inc_time = member.commitment_inc_time};
  row.name.assign(member.name);
  return row;
}

namespace {

Guild MakeGuild(const db::GuildRow& row) {
  Guild guild;
  guild.id = row.id;
  guild.name = std::string(row.name.view());
  guild.grade_names = {std::string(row.grade_name_1.view()),
                       std::string(row.grade_name_2.view()),
                       std::string(row.grade_name_3.view()),
                       std::string(row.grade_name_4.view()),
                       std::string(row.grade_name_5.view())};
  guild.max_member_num = row.max_member_num;
  guild.mark_bg = row.mark_bg;
  guild.mark_bg_color = row.mark_bg_color;
  guild.mark = row.mark;
  guild.mark_color = row.mark_color;
  guild.notice = std::string(row.notice.view());
  guild.point = row.point;
  guild.point_inc_time = row.point_inc_time;
  guild.season_point = row.season_point;
  guild.alliance_id = row.alliance_id;
  guild.alliance_seq = row.alliance_seq;
  guild.level = row.level;
  guild.ggp = row.ggp;
  guild.battle_sp = row.battle_sp;
  guild.setting = GuildSetting{.set = row.join_setting_set != 0,
                               .join_setting = row.join_setting,
                               .join_req_level = row.join_req_level};
  return guild;
}

int32_t AddClamped(const int32_t value, const int64_t delta) {
  return util::ClampToInt32(int64_t{value} + delta);
}

// Points first, then the earlier rise, then the older guild
bool IsRankedBefore(const Guild* a, const Guild* b) {
  if (a->point != b->point) {
    return a->point > b->point;
  }
  if (a->point_inc_time != b->point_inc_time) {
    return a->point_inc_time < b->point_inc_time;
  }
  return a->id < b->id;
}

uint16_t RankAt(const size_t index) {
  return static_cast<uint16_t>(
      std::min<size_t>(index + 1, std::numeric_limits<uint16_t>::max()));
}

}  // namespace

GuildService::GuildService(asio::io_context& context, db::Database& database,
                           const uint8_t world_id)
    : context_(context),
      database_(database),
      world_id_(world_id),
      commitment_flush_timer_(context),
      requests_(context, "[Guild]", world_id, kMaxQueuedGuildRequests,
                kMaxPostedGuildRequests) {}

void GuildService::RegisterChannel(const uint8_t channel_id,
                                   GuildMailbox& mailbox) {
  mailboxes_.Register(channel_id, mailbox);
}

void GuildService::Start() {
  database_.Run(
      db_shard_key(), context_.get_executor(),
      [world_id = world_id_](db::Connection& connection) {
        return db::LoadGuilds(connection, world_id);
      },
      [this](db::Result<db::GuildRows> rows) {
        if (!rows) {
          util::LogError(
              "[Guild] World {} guilds could not be loaded, guilds are "
              "disabled: {}",
              world_id_, rows.error().message);
          requests_.Fail();
          return;
        }
        OnLoaded(*rows);
      });
}

void GuildService::OnLoaded(const db::GuildRows& rows) {
  guilds_.reserve(rows.guilds.size());
  for (const db::GuildRow& row : rows.guilds) {
    guilds_.push_back(std::make_unique<Guild>(MakeGuild(row)));
    next_guild_id_ = std::max(next_guild_id_, row.id + 1);
  }
  std::ranges::sort(guilds_, {}, [](const std::unique_ptr<Guild>& guild) {
    return guild->id;
  });
  for (const db::GuildMemberRow& row : rows.members) {
    Guild* guild = FindGuild(row.guild_id);
    if (guild == nullptr) {
      continue;
    }
    guild->AddMember(MakeMemberState(row));
    guild_of_.insert_or_assign(row.character_id, row.guild_id);
  }
  for (const db::GuildJoinRequestRow& row : rows.join_requests) {
    Guild* guild = FindGuild(row.guild_id);
    if (guild == nullptr) {
      continue;
    }
    guild->AddRequest(GuildMemberState{.character_id = row.character_id,
                                       .name = std::string(row.name.view()),
                                       .job = row.job,
                                       .level = row.level,
                                       .grade = GuildGrade::kMember3,
                                       .online = false,
                                       .alliance_grade = AllianceGrade::kNone,
                                       .commitment = 0,
                                       .day_commitment = 0,
                                       .igp = 0,
                                       .commitment_inc_time = 0});
    requested_guild_of_.insert_or_assign(row.character_id, row.guild_id);
  }
  for (const db::GuildSkillRow& row : rows.skills) {
    if (Guild* guild = FindGuild(row.guild_id)) {
      guild->SetSkill(GuildSkillEntry{
          .skill_id = row.skill_id,
          .level = row.level,
          .date_expire = row.date_expire,
          .buyer_name = std::string(row.buyer_name.view()),
          .extender_name = std::string(row.extender_name.view())});
    }
  }
  ranked_.reserve(guilds_.size());
  for (const std::unique_ptr<Guild>& guild : guilds_) {
    if (guild->master() == nullptr) {
      util::LogWarn("[Guild] Guild {} ({}) has no master.", guild->id,
                    guild->name);
    }
    ranked_.push_back(guild.get());
  }
  std::ranges::sort(ranked_, IsRankedBefore);
  for (size_t index = 0; index < ranked_.size(); ++index) {
    ranked_[index]->rank_index = index;
    ranked_[index]->rank = RankAt(index);
  }
  bbs_.OnLoaded(rows);
  alliances_.OnLoaded(rows.alliances);
  util::LogInfo("[Guild] World {}: {} guilds loaded.", world_id_,
                guilds_.size());
  requests_.Open();
}

void GuildService::RunOrQueue(std::function<void()> request) {
  requests_.RunOrQueue(std::move(request));
}

void GuildService::Submit(std::function<void()> request) {
  requests_.Submit(std::move(request));
}

void GuildService::SubmitClientRequest(std::function<void()> request) {
  requests_.SubmitClientRequest(std::move(request));
}

void GuildService::Drain() {
  asio::post(context_, [this] {
    stopping_ = true;
    commitment_flush_timer_.cancel();
    commitment_flush_scheduled_ = false;
    FlushCommitmentWrites();
  });
  requests_.Drain();
}

Guild* GuildService::FindGuild(const uint32_t guild_id) {
  const auto found = std::ranges::lower_bound(
      guilds_, guild_id, {},
      [](const std::unique_ptr<Guild>& guild) { return guild->id; });
  if (found == guilds_.end() || found->get()->id != guild_id) {
    return nullptr;
  }
  return found->get();
}

Guild* GuildService::GuildOf(const uint32_t character_id) {
  const auto found = guild_of_.find(character_id);
  return found == guild_of_.end() ? nullptr : FindGuild(found->second);
}

Guild* GuildService::GuildRequestedBy(const uint32_t character_id) {
  const auto found = requested_guild_of_.find(character_id);
  return found == requested_guild_of_.end() ? nullptr
                                            : FindGuild(found->second);
}

const GuildCharacter* GuildService::Online(const uint32_t character_id) const {
  return online_.Find(character_id);
}

const GuildCharacter* GuildService::OnlineByName(
    const std::string_view name) const {
  return online_.FindByName(name);
}

bool GuildService::IsNameTaken(const std::string_view name,
                               const uint32_t except_character) const {
  const auto same = [name](const std::string_view other) {
    return util::EqualsIgnoreCase(name, other);
  };
  const GuildClock::time_point now = GuildClock::now();
  return std::ranges::any_of(guilds_,
                             [&](const std::unique_ptr<Guild>& guild) {
                               return same(guild->name);
                             }) ||
         std::ranges::any_of(creates_, [&](const PendingCreate& create) {
           return create.character_id != except_character &&
                  create.HoldsName(now) && same(create.name);
         });
}

void GuildService::SetOnline(GuildCharacter character) {
  online_.Set(std::move(character));
}

void GuildService::EraseOnline(const uint32_t character_id) {
  online_.Erase(character_id);
}

void GuildService::Deliver(GuildDelivery delivery) {
  const GuildCharacter* character = Online(delivery.character_id);
  if (character == nullptr || character->cash_shop) {
    return;
  }
  if (GuildMailbox* mailbox = mailboxes_.Find(character->channel_id)) {
    mailbox->Post(std::move(delivery));
  }
}

void GuildService::Send(const uint32_t character_id,
                        const std::shared_ptr<const net::OutPacket>& packet) {
  Deliver(GuildDelivery{.character_id = character_id,
                        .packet = packet,
                        .membership = std::nullopt});
}

void GuildService::Send(const uint32_t character_id, net::OutPacket packet) {
  Send(character_id, std::make_shared<const net::OutPacket>(std::move(packet)));
}

void GuildService::Broadcast(const Guild& guild, net::OutPacket packet,
                             const uint32_t also_to) {
  const auto shared = std::make_shared<const net::OutPacket>(std::move(packet));
  for (const GuildMemberState& member : guild.members) {
    if (member.online) {
      Send(member.character_id, shared);
    }
  }
  if (also_to != 0 && guild.FindMember(also_to) == nullptr) {
    Send(also_to, shared);
  }
}

GuildMembership GuildService::MakeMembership(
    const Guild& guild, const uint32_t character_id) const {
  GuildMembership membership = guild.MakeMembership(character_id);
  alliances_.FillMembership(membership);
  return membership;
}

void GuildService::SendMembership(const Guild& guild,
                                  const uint32_t character_id,
                                  const bool remote_view_changed) {
  Deliver(GuildDelivery{.character_id = character_id,
                        .packet = nullptr,
                        .membership = MakeMembership(guild, character_id),
                        .remote_view_changed = remote_view_changed});
}

void GuildService::SyncMemberships(const Guild& guild,
                                   const bool remote_view_changed) {
  for (const GuildMemberState& member : guild.members) {
    if (member.online) {
      SendMembership(guild, member.character_id, remote_view_changed);
    }
  }
}

void GuildService::SendNoGuild(const uint32_t character_id) {
  Deliver(GuildDelivery{.character_id = character_id,
                        .packet = nullptr,
                        .membership = GuildMembership{},
                        .remote_view_changed = true});
}

void GuildService::DropInvites(const uint32_t character_id) {
  std::erase_if(invites_, [character_id](const PendingInvite& invite) {
    return invite.from_id == character_id || invite.to_id == character_id;
  });
}

void GuildService::AddMember(Guild& guild, const GuildCharacter& character) {
  GuildMemberState member = MakeMemberState(character, GuildGrade::kMember3);
  if (guild.alliance_id != 0) {
    member.alliance_grade = AllianceGrade::kMember1;
  }
  if (Guild* requested = GuildRequestedBy(character.character_id)) {
    requested->RemoveRequest(character.character_id);
    requested_guild_of_.erase(character.character_id);
    PersistRequestRemoved(character.character_id);
  }
  DropInvites(character.character_id);
  guild.AddMember(member);
  guild_of_.insert_or_assign(character.character_id, guild.id);
  PersistMember(guild, member);
  Broadcast(guild, packets::JoinGuildDone(guild.id, member));
  SendMembership(guild, character.character_id, true);
  if (guild.alliance_id != 0) {
    alliances_.SendLoad(character.character_id, &guild);
  }
  alliances_.OnGuildChanged(guild);
}

void GuildService::RemoveMember(Guild& guild, const uint32_t character_id,
                                const bool kicked) {
  const GuildMemberState* member = guild.FindMember(character_id);
  if (member == nullptr) {
    return;
  }
  const std::string name = member->name;
  guild.RemoveMember(character_id);
  guild_of_.erase(character_id);
  dirty_commitment_members_.erase(character_id);
  PersistMemberRemoved(character_id);
  Broadcast(guild,
            packets::WithdrawGuildDone(guild.id, character_id, name, kicked),
            character_id);
  SendNoGuild(character_id);
  if (guild.alliance_id != 0) {
    alliances_.SendLoad(character_id, nullptr);
  }
  alliances_.OnGuildChanged(guild);
}

void GuildService::Disband(Guild& guild) {
  alliances_.OnGuildDisbanding(guild);
  const uint32_t guild_id = guild.id;
  Broadcast(guild, packets::RemoveGuildDone(guild_id));
  dirty_commitment_guilds_.erase(guild_id);
  for (const GuildMemberState& member : guild.members) {
    guild_of_.erase(member.character_id);
    dirty_commitment_members_.erase(member.character_id);
    SendNoGuild(member.character_id);
  }
  for (const GuildMemberState& request : guild.join_requests) {
    requested_guild_of_.erase(request.character_id);
  }
  std::erase_if(invites_, [guild_id](const PendingInvite& invite) {
    return invite.guild_id == guild_id;
  });
  EraseRanked(guild_id);
  bbs_.OnGuildRemoved(guild_id);
  PersistGuildRemoved(guild_id);
  std::erase_if(guilds_, [guild_id](const std::unique_ptr<Guild>& entry) {
    return entry->id == guild_id;
  });
}

void GuildService::AddPoint(Guild& guild, const int32_t point) {
  guild.point = AddClamped(guild.point, point);
  guild.season_point = AddClamped(guild.season_point, point);
  if (point > 0) {
    guild.point_inc_time = util::NowUnixMillis();
  }
  while (guild.level < constants::kGuildMaxLevel &&
         guild.point >= constants::kGuildLevelGpTable[guild.level]) {
    ++guild.level;
  }
  Broadcast(guild, packets::IncPointDone(guild));
  UpdateRank(guild);
}

void GuildService::ReRank(const size_t first, const size_t last) {
  for (size_t index = first; index < last && index < ranked_.size(); ++index) {
    Guild& guild = *ranked_[index];
    guild.rank_index = index;
    const uint16_t rank = RankAt(index);
    if (guild.rank != rank) {
      guild.rank = rank;
      Broadcast(guild, packets::RankReflash(rank));
    }
  }
}

void GuildService::InsertRanked(Guild& guild) {
  const auto at = std::ranges::lower_bound(ranked_, &guild, IsRankedBefore);
  const auto index = static_cast<size_t>(at - ranked_.begin());
  ranked_.insert(at, &guild);
  guild.rank_index = index;
  guild.rank = RankAt(index);
  ReRank(index + 1, ranked_.size());
}

void GuildService::EraseRanked(const uint32_t guild_id) {
  size_t index = ranked_.size();
  if (const Guild* guild = FindGuild(guild_id);
      guild != nullptr && guild->rank_index < ranked_.size() &&
      ranked_[guild->rank_index] == guild) {
    index = guild->rank_index;
  } else if (const auto found =
                 std::ranges::find(ranked_, guild_id, &Guild::id);
             found != ranked_.end()) {
    index = static_cast<size_t>(found - ranked_.begin());
  }
  if (index >= ranked_.size()) {
    return;
  }
  ranked_.erase(ranked_.begin() + static_cast<ptrdiff_t>(index));
  ReRank(index, ranked_.size());
}

void GuildService::UpdateRank(Guild& guild) {
  size_t old_index = guild.rank_index;
  if (old_index >= ranked_.size() || ranked_[old_index] != &guild) {
    const auto found = std::ranges::find(ranked_, &guild);
    if (found == ranked_.end()) {
      return;
    }
    old_index = static_cast<size_t>(found - ranked_.begin());
    guild.rank_index = old_index;
  }
  const auto old_it = ranked_.begin() + static_cast<ptrdiff_t>(old_index);
  if (old_index > 0 && IsRankedBefore(&guild, ranked_[old_index - 1])) {
    const auto at =
        std::lower_bound(ranked_.begin(), old_it, &guild, IsRankedBefore);
    const auto new_index = static_cast<size_t>(at - ranked_.begin());
    std::rotate(at, old_it, std::next(old_it));
    ReRank(new_index, old_index + 1);
    return;
  }
  if (old_index + 1 < ranked_.size() &&
      IsRankedBefore(ranked_[old_index + 1], &guild)) {
    const auto at = std::lower_bound(std::next(old_it), ranked_.end(), &guild,
                                     IsRankedBefore);
    const auto new_index = static_cast<size_t>(at - ranked_.begin()) - 1;
    std::rotate(old_it, std::next(old_it), at);
    ReRank(old_index, new_index + 1);
  }
}

void GuildService::Refund(const uint32_t character_id,
                          const uint64_t request_id,
                          const db::PendingMoneySource source,
                          const int32_t money,
                          std::shared_ptr<const net::OutPacket> packet) {
  const db::PendingMoneyRow row{.character_id = character_id,
                                .request_id = request_id,
                                .source = source,
                                .money = money,
                                .created_at = util::NowUnixMillis()};
  database_.Run(
      character_id, context_.get_executor(),
      [row](db::Connection& connection) {
        return db::InsertPendingMoney(connection, row);
      },
      [this, character_id, request_id, money,
       packet = std::move(packet)](const db::Status status) mutable {
        if (!status) {
          util::LogError(
              "[Guild] {} mesos owed to character {} (request {}) were not "
              "stored: {}",
              money, character_id, request_id, status.error().message);
          Send(character_id, packet);
          return;
        }
        DeliverRefund(character_id, request_id, money, std::move(packet));
      });
}

void GuildService::DeliverRefund(const uint32_t character_id,
                                 const uint64_t request_id, const int32_t money,
                                 std::shared_ptr<const net::OutPacket> packet) {
  Deliver(GuildDelivery{.character_id = character_id,
                        .packet = std::move(packet),
                        .membership = std::nullopt,
                        .remote_view_changed = false,
                        .action = GuildDeliveryAction::kRefundMoney,
                        .skill_id = 0,
                        .skill_level = 0,
                        .money = money,
                        .refund_request_id = request_id,
                        .move_to_character_id = 0});
}

void GuildService::SavePaidGuild(
    const uint32_t character_id, const db::GuildPaidRow& paid,
    std::shared_ptr<user::CharacterSnapshot> snapshot,
    const db::PendingMoneySource source, const int32_t money,
    std::shared_ptr<const net::OutPacket> failed,
    std::function<void(Guild*)> finish) {
  const uint64_t request_id = snapshot->save_seq;
  const db::PendingMoneyRow refund{.character_id = character_id,
                                   .request_id = request_id,
                                   .source = source,
                                   .money = money,
                                   .created_at = util::NowUnixMillis()};
  database_.Run(
      character_id, context_.get_executor(),
      [world_id = world_id_, paid, snapshot = std::move(snapshot),
       refund](db::Connection& connection) {
        return db::SaveGuildPaid(connection, world_id, paid,
                                 user::ToRows(*snapshot), refund);
      },
      [this, character_id, guild_id = paid.guild_id, request_id, source, money,
       failed = std::move(failed), finish = std::move(finish)](
          const db::Result<db::AlliancePaidOutcome> outcome) {
        if (!outcome) {
          util::LogError("[Guild] Paid change of guild {} failed: {}", guild_id,
                         outcome.error().message);
          Refund(character_id, request_id, source, money, failed);
          finish(nullptr);
          return;
        }
        if (*outcome != db::AlliancePaidOutcome::kSaved) {
          DeliverRefund(character_id, request_id, money, failed);
          finish(nullptr);
          return;
        }
        Guild* stored = FindGuild(guild_id);
        if (stored == nullptr) {
          util::LogWarn(
              "[Guild] Guild {} was disbanded while character {} paid for it.",
              guild_id, character_id);
          Refund(character_id, request_id, source, money, failed);
          finish(nullptr);
          return;
        }
        finish(stored);
      });
}

namespace {

void ResetDayCommitment(GuildMemberState& member, const int64_t now) {
  if (member.commitment_inc_time / kDayMillis != now / kDayMillis) {
    member.day_commitment = 0;
  }
}

}  // namespace

void GuildService::AddCommitment(Guild& guild, GuildMemberState& member,
                                 const int64_t exp) {
  const int64_t now = util::NowUnixMillis();
  ResetDayCommitment(member, now);
  const int64_t room =
      int64_t{constants::kGuildMaxDayCommitment} - member.day_commitment;
  const int64_t gained = std::min(exp, room);
  if (gained <= 0) {
    return;
  }
  member.commitment = AddClamped(member.commitment, gained);
  member.day_commitment = AddClamped(member.day_commitment, gained);
  member.igp =
      AddClamped(member.igp, gained * constants::kGuildIgpPerCommitmentPercent /
                                 util::kPercent);
  member.commitment_inc_time = now;
  guild.ggp =
      AddClamped(guild.ggp, gained * constants::kGuildGgpPerCommitmentPercent /
                                util::kPercent);
  Broadcast(guild, packets::SetMemberCommitmentDone(guild.id, member));
  Broadcast(guild, packets::SetGgpDone(guild));
  AddPoint(guild, util::ClampToInt32(gained));
  dirty_commitment_members_.insert(member.character_id);
  dirty_commitment_guilds_.insert(guild.id);
  ScheduleCommitmentFlush();
}

void GuildService::ScheduleCommitmentFlush() {
  if (commitment_flush_scheduled_ || stopping_) {
    return;
  }
  commitment_flush_scheduled_ = true;
  commitment_flush_timer_.expires_after(kGuildCommitmentFlushInterval);
  commitment_flush_timer_.async_wait([this](const asio::error_code& error) {
    commitment_flush_scheduled_ = false;
    if (!error) {
      FlushCommitmentWrites();
    }
  });
}

void GuildService::FlushCommitmentWrites() {
  if (dirty_commitment_guilds_.empty() && dirty_commitment_members_.empty()) {
    return;
  }
  std::vector<db::GuildRow> guild_rows;
  guild_rows.reserve(dirty_commitment_guilds_.size());
  for (const uint32_t guild_id : dirty_commitment_guilds_) {
    if (const Guild* guild = FindGuild(guild_id)) {
      guild_rows.push_back(MakeGuildRow(*guild));
    }
  }
  dirty_commitment_guilds_.clear();
  std::vector<db::GuildMemberRow> member_rows;
  member_rows.reserve(dirty_commitment_members_.size());
  for (const uint32_t character_id : dirty_commitment_members_) {
    if (const Guild* guild = GuildOf(character_id)) {
      if (const GuildMemberState* member = guild->FindMember(character_id)) {
        member_rows.push_back(MakeGuildMemberRow(guild->id, *member));
      }
    }
  }
  dirty_commitment_members_.clear();
  if (guild_rows.empty() && member_rows.empty()) {
    return;
  }
  database_.Run(
      db_shard_key(),
      [world_id = world_id_, guild_rows = std::move(guild_rows),
       member_rows =
           std::move(member_rows)](db::Connection& connection) -> db::Status {
        return connection.Transaction([&] -> db::Status {
          for (const db::GuildRow& row : guild_rows) {
            if (auto status = db::SaveGuildState(connection, world_id, row);
                !status) {
              return status;
            }
          }
          for (const db::GuildMemberRow& row : member_rows) {
            if (auto status = db::SaveGuildMember(connection, world_id, row);
                !status) {
              return status;
            }
          }
          return {};
        });
      });
}

void GuildService::PersistGuild(const Guild& guild) {
  dirty_commitment_guilds_.erase(guild.id);
  database_.Run(db_shard_key(),
                [world_id = world_id_,
                 row = MakeGuildRow(guild)](db::Connection& connection) {
                  return db::SaveGuildState(connection, world_id, row);
                });
}

void GuildService::PersistMember(const Guild& guild,
                                 const GuildMemberState& member) {
  dirty_commitment_members_.erase(member.character_id);
  database_.Run(db_shard_key(), [world_id = world_id_,
                                 row = MakeGuildMemberRow(guild.id, member)](
                                    db::Connection& connection) {
    return db::SaveGuildMember(connection, world_id, row);
  });
}

void GuildService::PersistMemberRemoved(const uint32_t character_id) {
  database_.Run(db_shard_key(), [character_id](db::Connection& connection) {
    return db::DeleteGuildMember(connection, character_id);
  });
}

void GuildService::PersistRequest(const Guild& guild,
                                  const GuildMemberState& request,
                                  const int64_t requested_at) {
  db::GuildJoinRequestRow row{.guild_id = guild.id,
                              .character_id = request.character_id,
                              .name = {},
                              .job = static_cast<int16_t>(request.job),
                              .level = static_cast<uint8_t>(request.level),
                              .requested_at = requested_at};
  row.name.assign(request.name);
  database_.Run(db_shard_key(),
                [world_id = world_id_, row](db::Connection& connection) {
                  return db::SaveGuildJoinRequest(connection, world_id, row);
                });
}

void GuildService::PersistRequestRemoved(const uint32_t character_id) {
  database_.Run(db_shard_key(), [character_id](db::Connection& connection) {
    return db::DeleteGuildJoinRequest(connection, character_id);
  });
}

void GuildService::PersistSkill(const Guild& guild,
                                const GuildSkillEntry& skill) {
  db::GuildSkillRow row{.guild_id = guild.id,
                        .skill_id = skill.skill_id,
                        .level = skill.level,
                        .date_expire = skill.date_expire,
                        .buyer_name = {},
                        .extender_name = {}};
  row.buyer_name.assign(skill.buyer_name);
  row.extender_name.assign(skill.extender_name);
  database_.Run(db_shard_key(),
                [world_id = world_id_, row](db::Connection& connection) {
                  return db::SaveGuildSkill(connection, world_id, row);
                });
}

void GuildService::PersistGuildRemoved(const uint32_t guild_id) {
  database_.Run(db_shard_key(),
                [world_id = world_id_, guild_id](db::Connection& connection) {
                  return db::DeleteGuild(connection, world_id, guild_id);
                });
}

void GuildService::OnUserEnter(GuildCharacter character) {
  Submit([this, character = std::move(character)] {
    SetOnline(character);
    Guild* guild = GuildOf(character.character_id);
    if (guild == nullptr) {
      Guild* requested = GuildRequestedBy(character.character_id);
      if (requested != nullptr) {
        GuildMemberState* applicant =
            requested->FindRequest(character.character_id);
        if (applicant != nullptr && applicant->name != character.name) {
          applicant->name = character.name;
          Broadcast(*requested, packets::LoadGuildDone(requested, false));
        }
      }
      Send(character.character_id,
           packets::LoadGuildDone(nullptr, requested != nullptr));
      return;
    }
    GuildMemberState* member = guild->FindMember(character.character_id);
    const bool was_online = member->online;
    const bool renamed = member->name != character.name;
    member->online = true;
    member->name = character.name;
    member->job = character.job;
    member->level = character.level;
    if (renamed) {
      Broadcast(*guild, packets::LoadGuildDone(guild, false));
      alliances_.OnGuildChanged(*guild);
    } else {
      Send(character.character_id, packets::LoadGuildDone(guild, false));
    }
    SendMembership(*guild, character.character_id, true);
    if (!was_online) {
      alliances_.OnMemberOnline(*guild, character.character_id, true);
      const auto shared =
          std::make_shared<const net::OutPacket>(packets::NotifyLoginOrLogout(
              guild->id, character.character_id, true, true));
      for (const GuildMemberState& other : guild->members) {
        if (other.online && other.character_id != character.character_id) {
          Send(other.character_id, shared);
        }
      }
    }
  });
}

void GuildService::OnUserLeave(const uint32_t character_id) {
  Submit([this, character_id] {
    EraseOnline(character_id);
    DropInvites(character_id);
    alliances_.OnUserGone(character_id);
    EraseReservation(character_id);
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr) {
      return;
    }
    GuildMemberState* member = guild->FindMember(character_id);
    member->online = false;
    PersistMember(*guild, *member);
    alliances_.OnMemberOnline(*guild, character_id, false);
    Broadcast(*guild, packets::NotifyLoginOrLogout(guild->id, character_id,
                                                   false, false));
  });
}

void GuildService::OnUserMigrate(const uint32_t character_id,
                                 const bool cash_shop) {
  Submit([this, character_id, cash_shop] {
    DropInvites(character_id);
    alliances_.OnUserGone(character_id);
    if (GuildCharacter* const online = online_.Find(character_id)) {
      online->cash_shop = cash_shop;
    }
  });
}

void GuildService::OnCharacterDeleted(const uint32_t character_id) {
  Submit([this, character_id] {
    EraseOnline(character_id);
    DropInvites(character_id);
    alliances_.OnUserGone(character_id);
    if (Guild* requested = GuildRequestedBy(character_id)) {
      requested->RemoveRequest(character_id);
      requested_guild_of_.erase(character_id);
    }
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr) {
      return;
    }
    const GuildMemberState* member = guild->FindMember(character_id);
    if (member->grade == GuildGrade::kMaster) {
      util::LogWarn("[Guild] Master {} of guild {} was deleted.", character_id,
                    guild->id);
    }
    RemoveMember(*guild, character_id, false);
  });
}

void GuildService::OnMemberChanged(const uint32_t character_id,
                                   const int32_t level, const int32_t job) {
  Submit([this, character_id, level, job] {
    if (GuildCharacter* const online = online_.Find(character_id)) {
      online->level = level;
      online->job = job;
    }
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr) {
      return;
    }
    GuildMemberState* member = guild->FindMember(character_id);
    member->level = level;
    member->job = job;
    PersistMember(*guild, *member);
    Broadcast(*guild, packets::GuildChangeLevelOrJob(guild->id, character_id,
                                                     level, job));
    alliances_.OnMemberChanged(*guild, *member);
  });
}

void GuildService::OnExpGained(const uint32_t character_id, const int64_t exp) {
  Submit([this, character_id, exp] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr || exp <= 0) {
      return;
    }
    AddCommitment(*guild, *guild->FindMember(character_id), exp);
  });
}

void GuildService::LoadGuild(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    const Guild* guild = GuildOf(character_id);
    Send(character_id,
         packets::LoadGuildDone(
             guild,
             guild == nullptr && GuildRequestedBy(character_id) != nullptr));
  });
}

void GuildService::FindGuild(const uint32_t character_id,
                             const uint32_t guild_id) {
  SubmitClientRequest([this, character_id, guild_id] {
    if (const Guild* guild = FindGuild(guild_id)) {
      Send(character_id, packets::FindGuildDone(*guild));
    }
  });
}

void GuildService::CheckGuildName(const uint32_t character_id,
                                  std::string name) {
  SubmitClientRequest([this, character_id, name = std::move(name)] {
    const GuildCharacter* character = Online(character_id);
    if (character == nullptr) {
      return;
    }
    if (character->admin) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kAdminCannotCreate));
      return;
    }
    if (GuildOf(character_id) != nullptr) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kCreateNewGuildAlreadyJoined));
      return;
    }
    if (!IsValidGuildName(name) || IsNameTaken(name, character_id)) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kCheckGuildNameAlreadyUsed));
      return;
    }
    if (std::ranges::any_of(creates_, [character_id](const PendingCreate& c) {
          return c.character_id == character_id && c.saving();
        })) {
      return;
    }
    EraseReservation(character_id);
    creates_.push_back(PendingCreate{
        .character_id = character_id,
        .name = name,
        .phase = NameReserved{.expires =
                                  GuildClock::now() + kGuildNameReservation}});
    Send(character_id, packets::CreateGuildAgree(name));
  });
}

void GuildService::CancelCreate(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] { EraseReservation(character_id); });
}

void GuildService::EraseReservation(const uint32_t character_id) {
  std::erase_if(creates_, [character_id](const PendingCreate& create) {
    return create.character_id == character_id && !create.saving();
  });
}

void GuildService::CreateGuild(
    const uint32_t character_id,
    std::shared_ptr<user::CharacterSnapshot> snapshot) {
  Submit([this, character_id, snapshot = std::move(snapshot)] {
    const uint64_t request_id = snapshot->save_seq;
    const auto refuse = [this, character_id,
                         request_id](const GuildResultType type) {
      EraseReservation(character_id);
      Refund(character_id, request_id, db::PendingMoneySource::kGuildCreate,
             constants::kGuildCreateMoney,
             std::make_shared<const net::OutPacket>(
                 packets::GuildResultMessage(type)));
    };
    const GuildCharacter* character = Online(character_id);
    const auto pending =
        std::ranges::find(creates_, character_id, &PendingCreate::character_id);
    if (character == nullptr || pending == creates_.end() ||
        !pending->reserved(GuildClock::now())) {
      refuse(GuildResultType::kCreateNewGuildUnknown);
      return;
    }
    if (GuildOf(character_id) != nullptr) {
      refuse(GuildResultType::kCreateNewGuildAlreadyJoined);
      return;
    }
    pending->phase = CreateSaving{};
    const auto guild = std::make_shared<Guild>();
    guild->id = next_guild_id_++;
    guild->name = pending->name;
    for (size_t grade = 0; grade < kGuildGradeCount; ++grade) {
      guild->grade_names[grade] = constants::kGuildDefaultGradeNames[grade];
    }
    guild->max_member_num = constants::kGuildInitialMaxMembers;
    guild->level = constants::kGuildInitialLevel;
    guild->AddMember(MakeMemberState(*character, GuildGrade::kMaster));
    const db::PendingMoneyRow refund{
        .character_id = character_id,
        .request_id = request_id,
        .source = db::PendingMoneySource::kGuildCreate,
        .money = constants::kGuildCreateMoney,
        .created_at = util::NowUnixMillis()};
    database_.Run(
        character_id, context_.get_executor(),
        [world_id = world_id_, row = MakeGuildRow(*guild),
         master = MakeGuildMemberRow(guild->id, guild->members.front()),
         snapshot, refund](db::Connection& connection) {
          return db::CreateGuild(connection, world_id, row, master,
                                 user::ToRows(*snapshot), refund);
        },
        [this, character_id, request_id,
         guild](const db::Result<db::GuildCreateOutcome> outcome) {
          std::erase_if(creates_, [character_id](const PendingCreate& create) {
            return create.character_id == character_id;
          });
          if (!outcome) {
            util::LogError("[Guild] Guild {} of {} was not created: {}",
                           guild->name, character_id, outcome.error().message);
            Refund(character_id, request_id,
                   db::PendingMoneySource::kGuildCreate,
                   constants::kGuildCreateMoney,
                   std::make_shared<const net::OutPacket>(
                       packets::GuildResultMessage(
                           GuildResultType::kCreateNewGuildUnknown)));
            return;
          }
          if (*outcome == db::GuildCreateOutcome::kNameUsed) {
            DeliverRefund(
                character_id, request_id, constants::kGuildCreateMoney,
                std::make_shared<const net::OutPacket>(
                    packets::GuildResultMessage(
                        GuildResultType::kCreateNewGuildNameAlreadyExist)));
            return;
          }
          if (*outcome == db::GuildCreateOutcome::kStaleCharacter) {
            DeliverRefund(character_id, request_id,
                          constants::kGuildCreateMoney,
                          std::make_shared<const net::OutPacket>(
                              packets::GuildResultMessage(
                                  GuildResultType::kCreateNewGuildUnknown)));
            return;
          }
          const Guild& created =
              *guilds_.emplace_back(std::make_unique<Guild>(std::move(*guild)));
          const uint32_t guild_id = created.id;
          std::ranges::sort(guilds_, {}, [](const std::unique_ptr<Guild>& g) {
            return g->id;
          });
          guild_of_.insert_or_assign(character_id, guild_id);
          Guild* stored = FindGuild(guild_id);
          if (!online_.contains(character_id)) {
            stored->FindMember(character_id)->online = false;
          }
          util::LogInfo("[Guild] {} created guild {} ({}).", character_id,
                        stored->name, guild_id);
          InsertRanked(*stored);
          Send(character_id, packets::CreateNewGuildDone(*stored));
          SendMembership(*stored, character_id, true);
        });
  });
}

void GuildService::Invite(const uint32_t character_id,
                          std::string invitee_name) {
  SubmitClientRequest([this, character_id,
                       invitee_name = std::move(invitee_name)] {
    const GuildCharacter* inviter = Online(character_id);
    Guild* guild = GuildOf(character_id);
    if (inviter == nullptr || guild == nullptr ||
        !IsGuildManager(guild->FindMember(character_id)->grade)) {
      return;
    }
    if (inviter->admin) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kAdminCannotInvite));
      return;
    }
    const GuildCharacter* invitee = OnlineByName(invitee_name);
    if (invitee == nullptr || invitee->cash_shop ||
        invitee->character_id == character_id) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kJoinGuildUnknownUser));
      return;
    }
    if (GuildOf(invitee->character_id) != nullptr) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kJoinGuildAlreadyJoined));
      return;
    }
    if (guild->full()) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kJoinGuildAlreadyFull));
      return;
    }
    const GuildClock::time_point now = GuildClock::now();
    std::erase_if(invites_, [now](const PendingInvite& invite) {
      return invite.expires <= now;
    });
    if (std::ranges::any_of(invites_, [&](const PendingInvite& invite) {
          return invite.guild_id == guild->id &&
                 invite.to_id == invitee->character_id;
        })) {
      Send(character_id,
           packets::InviteGuildRefused(
               GuildResultType::kInviteGuildAlreadyInvited, invitee->name));
      return;
    }
    if (invites_.size() >= kMaxPendingGuildInvites) {
      util::LogWarn("[Guild] World {} has too many pending invites.",
                    world_id_);
      return;
    }
    invites_.push_back(PendingInvite{.guild_id = guild->id,
                                     .from_id = character_id,
                                     .to_id = invitee->character_id,
                                     .expires = now + kGuildInviteTimeout});
    Send(invitee->character_id,
         packets::InviteGuild(guild->id, inviter->name, inviter->level,
                              inviter->job, inviter->sub_job));
  });
}

void GuildService::AnswerInvite(const uint32_t character_id,
                                const uint32_t guild_id, const bool accepted) {
  SubmitClientRequest([this, character_id, guild_id, accepted] {
    const GuildClock::time_point now = GuildClock::now();
    const auto invite =
        std::ranges::find_if(invites_, [&](const PendingInvite& pending) {
          return pending.guild_id == guild_id &&
                 pending.to_id == character_id && pending.expires > now;
        });
    const GuildCharacter* invitee = Online(character_id);
    if (invitee == nullptr) {
      return;
    }
    if (invite == invites_.end()) {
      // CUIUserInfo sends the same request to look a guild up
      if (const Guild* guild = FindGuild(guild_id); guild != nullptr) {
        Send(character_id, packets::FindGuildDone(*guild));
      }
      return;
    }
    const uint32_t inviter_id = invite->from_id;
    invites_.erase(invite);
    if (!accepted) {
      Send(inviter_id,
           packets::InviteGuildRefused(GuildResultType::kInviteGuildRejected,
                                       invitee->name));
      return;
    }
    Guild* guild = FindGuild(guild_id);
    if (guild == nullptr) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kJoinGuildUnknownUser));
      return;
    }
    if (GuildOf(character_id) != nullptr) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kJoinGuildAlreadyJoined));
      return;
    }
    if (guild->full()) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kJoinGuildAlreadyFull));
      return;
    }
    AddMember(*guild, *invitee);
  });
}

void GuildService::RejectInvite(const uint32_t character_id,
                                std::string inviter_name) {
  SubmitClientRequest(
      [this, character_id, inviter_name = std::move(inviter_name)] {
        const GuildCharacter* inviter = OnlineByName(inviter_name);
        const GuildCharacter* invitee = Online(character_id);
        if (inviter == nullptr || invitee == nullptr) {
          return;
        }
        const auto invite =
            std::ranges::find_if(invites_, [&](const PendingInvite& pending) {
              return pending.to_id == character_id &&
                     pending.from_id == inviter->character_id;
            });
        if (invite == invites_.end()) {
          return;
        }
        invites_.erase(invite);
        Send(inviter->character_id,
             packets::InviteGuildRefused(GuildResultType::kInviteGuildRejected,
                                         invitee->name));
      });
}

void GuildService::Withdraw(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kWithdrawGuildNotJoined));
      return;
    }
    if (guild->FindMember(character_id)->grade == GuildGrade::kMaster) {
      util::LogWarn("[Guild] Master {} tried to withdraw from guild {}.",
                    character_id, guild->id);
      return;
    }
    RemoveMember(*guild, character_id, false);
  });
}

void GuildService::Kick(const uint32_t character_id, const uint32_t target_id) {
  SubmitClientRequest([this, character_id, target_id] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr) {
      return;
    }
    const GuildMemberState* actor = guild->FindMember(character_id);
    const GuildMemberState* target = guild->FindMember(target_id);
    if (target == nullptr) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kKickGuildNotJoined));
      return;
    }
    if (!IsGuildManager(actor->grade) || target->grade <= actor->grade) {
      return;
    }
    RemoveMember(*guild, target_id, true);
  });
}

void GuildService::RemoveGuild(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr ||
        guild->FindMember(character_id)->grade != GuildGrade::kMaster ||
        !alliances_.CanChangeGuild(*guild)) {
      return;
    }
    util::LogInfo("[Guild] {} disbanded guild {} ({}).", character_id,
                  guild->name, guild->id);
    Disband(*guild);
  });
}

void GuildService::SetGradeNames(
    const uint32_t character_id,
    std::array<std::string, kGuildGradeCount> names) {
  SubmitClientRequest([this, character_id, names = std::move(names)] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr ||
        guild->FindMember(character_id)->grade != GuildGrade::kMaster ||
        !std::ranges::all_of(names, [](const std::string& name) {
          return !name.empty() &&
                 util::IsPrintableAscii(name,
                                        constants::kGuildGradeNameMaxLength);
        })) {
      return;
    }
    guild->grade_names = names;
    PersistGuild(*guild);
    Broadcast(*guild, packets::SetGradeNameDone(*guild));
    alliances_.OnGuildChanged(*guild);
  });
}

void GuildService::SetMemberGrade(const uint32_t character_id,
                                  const uint32_t target_id,
                                  const GuildGrade grade) {
  SubmitClientRequest([this, character_id, target_id, grade] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr || character_id == target_id) {
      return;
    }
    const GuildMemberState* actor = guild->FindMember(character_id);
    GuildMemberState* target = guild->FindMember(target_id);
    if (target == nullptr || !IsGuildManager(actor->grade) ||
        grade <= actor->grade || grade > GuildGrade::kMember3 ||
        target->grade <= actor->grade) {
      return;
    }
    target->grade = grade;
    PersistMember(*guild, *target);
    Broadcast(*guild, packets::SetMemberGradeDone(guild->id, target_id, grade));
    SendMembership(*guild, target_id, false);
    alliances_.OnGuildChanged(*guild);
  });
}

void GuildService::SetMark(const uint32_t character_id, const uint16_t mark_bg,
                           const uint8_t mark_bg_color, const uint16_t mark,
                           const uint8_t mark_color,
                           std::shared_ptr<user::CharacterSnapshot> snapshot) {
  Submit([this, character_id, mark_bg, mark_bg_color, mark, mark_color,
          snapshot = std::move(snapshot)] mutable {
    auto failed = std::make_shared<const net::OutPacket>(
        packets::GuildResultMessage(GuildResultType::kSetMarkUnknown));
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr ||
        guild->FindMember(character_id)->grade != GuildGrade::kMaster) {
      Refund(character_id, snapshot->save_seq,
             db::PendingMoneySource::kGuildMark, constants::kGuildMarkMoney,
             std::move(failed));
      return;
    }
    const db::GuildPaidRow paid{.guild_id = guild->id,
                                .change = db::GuildPaidChange::kMark,
                                .max_member_num = 0,
                                .mark_bg = mark_bg,
                                .mark_bg_color = mark_bg_color,
                                .mark = mark,
                                .mark_color = mark_color};
    SavePaidGuild(
        character_id, paid, std::move(snapshot),
        db::PendingMoneySource::kGuildMark, constants::kGuildMarkMoney,
        std::move(failed),
        [this, mark_bg, mark_bg_color, mark, mark_color](Guild* stored) {
          if (stored == nullptr) {
            return;
          }
          stored->mark_bg = mark_bg;
          stored->mark_bg_color = mark_bg_color;
          stored->mark = mark;
          stored->mark_color = mark_color;
          Broadcast(*stored, packets::SetMarkDone(*stored));
          SyncMemberships(*stored, true);
          alliances_.OnGuildChanged(*stored);
        });
  });
}

void GuildService::SetNotice(const uint32_t character_id, std::string notice) {
  SubmitClientRequest([this, character_id, notice = std::move(notice)] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr ||
        !IsGuildManager(guild->FindMember(character_id)->grade) ||
        !util::IsPrintableAscii(notice, constants::kGuildNoticeMaxLength)) {
      return;
    }
    guild->notice = notice;
    PersistGuild(*guild);
    Broadcast(*guild, packets::SetNoticeDone(*guild));
    alliances_.OnGuildChanged(*guild);
  });
}

void GuildService::ChangeMaster(const uint32_t character_id,
                                const uint32_t target_id) {
  SubmitClientRequest([this, character_id, target_id] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr || character_id == target_id) {
      return;
    }
    GuildMemberState* master = guild->FindMember(character_id);
    GuildMemberState* target = guild->FindMember(target_id);
    if (master->grade != GuildGrade::kMaster || target == nullptr ||
        !alliances_.CanChangeGuild(*guild)) {
      return;
    }
    master->grade = GuildGrade::kMember1;
    target->grade = GuildGrade::kMaster;
    const alliance::AllianceService::MasterChange change =
        alliances_.OnGuildMasterChanging(*guild, character_id, target_id);
    PersistMember(*guild, *master);
    PersistMember(*guild, *target);
    Broadcast(*guild, packets::ChangeMasterDone(guild->id, character_id,
                                                target_id, change.alliance_id));
    SendMembership(*guild, character_id, false);
    SendMembership(*guild, target_id, false);
    alliances_.OnGuildMasterChanged(*guild, character_id, target_id, change);
  });
}

void GuildService::JoinRequest(const uint32_t character_id,
                               const uint32_t guild_id) {
  SubmitClientRequest([this, character_id, guild_id] {
    const GuildCharacter* character = Online(character_id);
    Guild* guild = FindGuild(guild_id);
    if (character == nullptr || guild == nullptr) {
      return;
    }
    if (GuildOf(character_id) != nullptr) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kJoinGuildAlreadyJoined));
      return;
    }
    if (guild->full() || guild->join_requests.size() >= kMaxGuildJoinRequests) {
      Send(character_id, packets::GuildResultMessage(
                             GuildResultType::kJoinRequestAlreadyFull));
      return;
    }
    if (guild->setting.set &&
        std::cmp_less(character->level, guild->setting.join_req_level)) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kJoinRequestUnknown));
      return;
    }
    if (Guild* previous = GuildRequestedBy(character_id)) {
      previous->RemoveRequest(character_id);
    }
    const GuildMemberState request =
        MakeMemberState(*character, GuildGrade::kMember3);
    guild->AddRequest(request);
    requested_guild_of_.insert_or_assign(character_id, guild_id);
    PersistRequest(*guild, request, util::NowUnixMillis());
    const auto shared = std::make_shared<const net::OutPacket>(
        packets::JoinRequestDone(guild_id, request));
    Send(character_id, shared);
    for (const GuildMemberState& member : guild->members) {
      if (member.online && IsGuildManager(member.grade)) {
        Send(member.character_id, shared);
      }
    }
  });
}

void GuildService::CancelJoinRequest(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    Guild* guild = GuildRequestedBy(character_id);
    if (guild == nullptr) {
      return;
    }
    guild->RemoveRequest(character_id);
    requested_guild_of_.erase(character_id);
    PersistRequestRemoved(character_id);
    const auto shared = std::make_shared<const net::OutPacket>(
        packets::JoinCancelRequestDone(character_id));
    Send(character_id, shared);
    for (const GuildMemberState& member : guild->members) {
      if (member.online && IsGuildManager(member.grade)) {
        Send(member.character_id, shared);
      }
    }
  });
}

void GuildService::AnswerJoinRequests(const uint32_t character_id,
                                      std::vector<uint32_t> applicant_ids,
                                      const bool accepted) {
  SubmitClientRequest(
      [this, character_id, applicant_ids = std::move(applicant_ids), accepted] {
        Guild* guild = GuildOf(character_id);
        if (guild == nullptr ||
            !IsGuildManager(guild->FindMember(character_id)->grade)) {
          return;
        }
        for (const uint32_t applicant_id : applicant_ids) {
          GuildMemberState* request = guild->FindRequest(applicant_id);
          if (request == nullptr) {
            continue;
          }
          if (!accepted) {
            guild->RemoveRequest(applicant_id);
            requested_guild_of_.erase(applicant_id);
            PersistRequestRemoved(applicant_id);
            const auto shared = std::make_shared<const net::OutPacket>(
                packets::JoinCancelRequestDone(applicant_id));
            Send(applicant_id, shared);
            for (const GuildMemberState& member : guild->members) {
              if (member.online && IsGuildManager(member.grade)) {
                Send(member.character_id, shared);
              }
            }
            continue;
          }
          if (guild->full()) {
            Send(character_id, packets::GuildResultMessage(
                                   GuildResultType::kJoinGuildAlreadyFull));
            return;
          }
          const GuildCharacter* online = Online(applicant_id);
          const GuildCharacter applicant =
              online != nullptr ? *online
                                : GuildCharacter{.character_id = applicant_id,
                                                 .name = request->name,
                                                 .job = request->job,
                                                 .sub_job = 0,
                                                 .level = request->level,
                                                 .channel_id = 0,
                                                 .cash_shop = false,
                                                 .admin = false};
          AddMember(*guild, applicant);
          if (online == nullptr) {
            guild->FindMember(applicant_id)->online = false;
          }
        }
      });
}

void GuildService::SkillLevelUp(const uint32_t character_id,
                                const int32_t skill_id) {
  SubmitClientRequest([this, character_id, skill_id] {
    Guild* guild = GuildOf(character_id);
    const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
    const bool battle = IsGuildBattleSkill(skill_id);
    const auto refuse = [&] {
      Send(character_id, packets::SetSkillLevelSetUnknown(
                             packets::GuildSkillLevelSetError::kLevelUp));
    };
    if (guild == nullptr || entry == nullptr ||
        (!battle && !IsGuildSkill(skill_id))) {
      refuse();
      return;
    }
    const GuildMemberState* master = guild->FindMember(character_id);
    const int32_t level = guild->GetSkillLevel(skill_id);
    const int32_t remain = battle
                               ? guild->battle_sp - GetUsedGuildBattleSp(*guild)
                               : GetRemainGuildSp(*guild);
    const bool requirements_met =
        GetUsedGuildSp(*guild) >= entry->req_user_level().req_tier_point &&
        std::ranges::all_of(
            entry->requirements(),
            [&](const wz::SkillRequirement& requirement) {
              return guild->GetSkillLevel(requirement.skill_id) >=
                     requirement.level;
            });
    if (master->grade != GuildGrade::kMaster || level >= entry->max_level() ||
        remain <= 0 || !requirements_met) {
      refuse();
      return;
    }
    GuildSkillEntry skill =
        guild->FindSkill(skill_id) != nullptr
            ? *guild->FindSkill(skill_id)
            : GuildSkillEntry{
                  .skill_id = skill_id, .buyer_name = {}, .extender_name = {}};
    skill.level = static_cast<uint16_t>(level + 1);
    skill.buyer_name = master->name;
    guild->SetSkill(skill);
    PersistSkill(*guild, skill);
    Broadcast(*guild, packets::SetSkillDone(guild->id, skill, character_id));
    SyncMemberships(*guild, false);
  });
}

void GuildService::SkillLevelDown(const uint32_t character_id,
                                  const int32_t skill_id) {
  SubmitClientRequest([this, character_id, skill_id] {
    Guild* guild = GuildOf(character_id);
    const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
    const auto refuse = [&] {
      Send(character_id, packets::SetSkillLevelSetUnknown(
                             packets::GuildSkillLevelSetError::kLevelDown));
    };
    if (guild == nullptr || entry == nullptr || !IsGuildSkill(skill_id)) {
      refuse();
      return;
    }
    const GuildMemberState* master = guild->FindMember(character_id);
    const int32_t level = guild->GetSkillLevel(skill_id);
    if (master->grade != GuildGrade::kMaster || level < 1 ||
        guild->ggp < constants::kGuildSkillResetGgp ||
        IsMasterSkillCoolingDown(*guild, skill_id, util::NowUnixMillis())) {
      refuse();
      return;
    }
    const int32_t used_after = GetUsedGuildSp(*guild) - 1;
    const bool held_up =
        std::ranges::any_of(guild->skills, [&](const GuildSkillEntry& other) {
          const wz::SkillEntry* other_entry =
              wz::SkillInfo::Get().GetSkill(other.skill_id);
          if (other.skill_id == skill_id || other.level == 0 ||
              other_entry == nullptr) {
            return false;
          }
          return other_entry->req_user_level().req_tier_point > used_after ||
                 std::ranges::any_of(
                     other_entry->requirements(),
                     [&](const wz::SkillRequirement& requirement) {
                       return requirement.skill_id == skill_id &&
                              requirement.level > level - 1;
                     });
        });
    if (held_up) {
      refuse();
      return;
    }
    guild->ggp -= constants::kGuildSkillResetGgp;
    GuildSkillEntry skill = *guild->FindSkill(skill_id);
    skill.level = static_cast<uint16_t>(level - 1);
    skill.buyer_name = master->name;
    guild->SetSkill(skill);
    PersistSkill(*guild, skill);
    PersistGuild(*guild);
    Broadcast(*guild, packets::SetGgpDone(*guild));
    Broadcast(*guild, packets::SetSkillDone(guild->id, skill, character_id));
    SyncMemberships(*guild, false);
  });
}

bool GuildService::IsMasterSkillCoolingDown(const Guild& guild,
                                            const int32_t skill_id,
                                            const int64_t now) {
  if (!game::skill::IsGuildMasterOnlySkill(skill_id)) {
    return false;
  }
  const GuildSkillEntry* skill = guild.FindSkill(skill_id);
  return skill != nullptr && skill->date_expire > now;
}

void GuildService::PaySkillCost(Guild& guild, GuildMemberState& member,
                                const int32_t gp, const int32_t igp) {
  if (gp > 0) {
    guild.ggp -= gp;
    Broadcast(guild, packets::SetGgpDone(guild));
    PersistGuild(guild);
  }
  if (igp > 0) {
    member.igp -= igp;
    Broadcast(guild, packets::SetIgpDone(guild.id, member));
    PersistMember(guild, member);
  }
}

void GuildService::UseSummonSkill(const GuildCharacter& requester,
                                  const int32_t skill_id,
                                  const uint32_t target_id) {
  const GuildClock::time_point now = GuildClock::now();
  std::erase_if(summons_, [&](const PendingSummon& summon) {
    return summon.expires <= now ||
           (summon.requester_id == requester.character_id &&
            summon.target_id == target_id);
  });
  if (summons_.size() >= kMaxPendingGuildSummons) {
    util::LogWarn("[Guild] World {} has too many pending summons.", world_id_);
    return;
  }
  summons_.push_back(PendingSummon{
      .requester_id = requester.character_id,
      .target_id = target_id,
      .skill_id = skill_id,
      .expires =
          now + std::chrono::milliseconds(constants::kGuildSummonOfferMillis)});
  Send(target_id,
       packets::GuildSkillSummonRequest(skill_id, requester.character_id));
}

void GuildService::UseSkill(const uint32_t character_id, GuildSkillUse use) {
  SubmitClientRequest([this, character_id, use = std::move(use)] {
    using game::skill::SkillId;
    using packets::GuildSkillUseError;
    const auto refuse = [&](const GuildSkillUseError error) {
      Send(character_id, packets::UseGuildSkillErr(error));
    };
    const GuildCharacter* user = Online(character_id);
    Guild* guild = GuildOf(character_id);
    if (user == nullptr) {
      return;
    }
    if (guild == nullptr) {
      refuse(GuildSkillUseError::kNoGuild);
      return;
    }
    const int32_t skill_id = use.skill_id;
    const auto skill = static_cast<SkillId>(skill_id);
    const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
    const int32_t level = guild->GetSkillLevel(skill_id);
    if (entry == nullptr || level <= 0 || level > entry->max_level() ||
        !game::skill::IsUsableGuildActiveSkill(skill_id)) {
      refuse(GuildSkillUseError::kCannotUse);
      return;
    }
    GuildMemberState* member = guild->FindMember(character_id);
    if (game::skill::IsGuildMasterOnlySkill(skill_id) &&
        member->grade != GuildGrade::kMaster) {
      refuse(GuildSkillUseError::kNotMaster);
      return;
    }
    const wz::SkillLevelData data = entry->GetLevelData(level);
    if (guild->ggp < data.gp_con()) {
      refuse(GuildSkillUseError::kNotEnoughGgp);
      return;
    }
    if (member->igp < data.igp_con()) {
      refuse(GuildSkillUseError::kNotEnoughIgp);
      return;
    }
    const int64_t now = util::NowUnixMillis();
    if (IsMasterSkillCoolingDown(*guild, skill_id, now)) {
      refuse(GuildSkillUseError::kCooltime);
      return;
    }
    if (!std::ranges::all_of(entry->requirements(),
                             [&](const wz::SkillRequirement& requirement) {
                               return guild->GetSkillLevel(
                                          requirement.skill_id) >=
                                      requirement.level;
                             })) {
      refuse(GuildSkillUseError::kRequirement);
      return;
    }
    const bool needs_target =
        skill == SkillId::kGuildOnMyWay || skill == SkillId::kGuildISummonThee;
    if (needs_target) {
      const GuildCharacter* target = Online(use.target_id);
      if (target == nullptr || target->cash_shop ||
          target->channel_id != user->channel_id ||
          use.target_id == character_id ||
          guild->FindMember(use.target_id) == nullptr) {
        refuse(GuildSkillUseError::kNoTarget);
        return;
      }
    }
    PaySkillCost(*guild, *member, data.gp_con(), data.igp_con());
    if (game::skill::IsGuildMasterOnlySkill(skill_id)) {
      GuildSkillEntry cooled = *guild->FindSkill(skill_id);
      cooled.date_expire =
          now + int64_t{data.cooltime()} * util::kMillisPerSecond;
      guild->SetSkill(cooled);
      PersistSkill(*guild, cooled);
      Broadcast(*guild, packets::SetSkillDone(guild->id, cooled, character_id));
    }
    switch (skill) {
      case SkillId::kGuildISummonThee:
        UseSummonSkill(*user, skill_id, use.target_id);
        break;
      case SkillId::kGuildGuildMeetUp:
        for (const GuildMemberState& other : guild->members) {
          const GuildCharacter* mate = Online(other.character_id);
          if (mate != nullptr && !mate->cash_shop &&
              mate->channel_id == user->channel_id &&
              mate->character_id != character_id) {
            UseSummonSkill(*user, skill_id, mate->character_id);
          }
        }
        break;
      case SkillId::kGuildGuildMegaphone: {
        const auto shared = std::make_shared<const net::OutPacket>(
            packets::GuildMegaphoneBroadcast(
                user->name, use.message, user->channel_id, use.whisper_icon));
        for (const auto& [listener_id, listener] : online_.characters()) {
          Send(listener_id, shared);
        }
        break;
      }
      default:
        break;
    }
    Deliver(GuildDelivery{
        .character_id = character_id,
        .packet = std::make_shared<const net::OutPacket>(
            packets::GuildResultMessage(GuildResultType::kUseSkillSuccess)),
        .membership = std::nullopt,
        .remote_view_changed = false,
        .action = GuildDeliveryAction::kUseSkill,
        .skill_id = skill_id,
        .skill_level = level,
        .money = 0,
        .refund_request_id = 0,
        .move_to_character_id =
            skill == SkillId::kGuildOnMyWay ? use.target_id : 0});
  });
}

void GuildService::AnswerSkillSummon(const uint32_t character_id,
                                     const int32_t answer_id,
                                     const uint32_t requester_id) {
  SubmitClientRequest([this, character_id, answer_id, requester_id] {
    using game::skill::SkillId;
    int32_t skill_id = 0;
    if (answer_id == constants::kGuildSummonAnswerISummonThee) {
      skill_id = std::to_underlying(SkillId::kGuildISummonThee);
    } else if (answer_id == constants::kGuildSummonAnswerGuildMeetUp) {
      skill_id = std::to_underlying(SkillId::kGuildGuildMeetUp);
    }
    const GuildClock::time_point now = GuildClock::now();
    const auto offer =
        std::ranges::find_if(summons_, [&](const PendingSummon& summon) {
          return summon.target_id == character_id &&
                 summon.requester_id == requester_id &&
                 summon.skill_id == skill_id && summon.expires > now;
        });
    if (skill_id == 0 || offer == summons_.end()) {
      return;
    }
    summons_.erase(offer);
    const GuildCharacter* target = Online(character_id);
    const GuildCharacter* requester = Online(requester_id);
    if (target == nullptr || requester == nullptr || requester->cash_shop ||
        target->cash_shop || requester->channel_id != target->channel_id) {
      Send(character_id,
           packets::UseGuildSkillErr(packets::GuildSkillUseError::kNoTarget));
      return;
    }
    Deliver(GuildDelivery{.character_id = character_id,
                          .packet = nullptr,
                          .membership = std::nullopt,
                          .remote_view_changed = false,
                          .action = GuildDeliveryAction::kNone,
                          .skill_id = 0,
                          .skill_level = 0,
                          .money = 0,
                          .refund_request_id = 0,
                          .move_to_character_id = requester_id});
  });
}

void GuildService::Search(const uint32_t character_id, GuildSearchQuery query) {
  SubmitClientRequest([this, character_id, query = std::move(query)] {
    if (Online(character_id) == nullptr) {
      return;
    }
    const auto in_range = [](const uint32_t value, const uint8_t low,
                             const uint8_t high) {
      return value >= std::min(low, high) && value <= std::max(low, high);
    };
    const auto matches = [&query](const std::string_view field) {
      return query.exact ? util::EqualsIgnoreCase(field, query.text)
                         : util::ContainsIgnoreCase(field, query.text);
    };
    std::vector<packets::GuildSearchEntry> entries;
    for (const std::unique_ptr<Guild>& guild : guilds_) {
      if (entries.size() >= constants::kGuildSearchMaxResults) {
        break;
      }
      const GuildMemberState* master = guild->master();
      const std::string_view master_name = master != nullptr
                                               ? std::string_view(master->name)
                                               : std::string_view();
      const auto count = static_cast<uint32_t>(guild->members.size());
      int64_t total_level = 0;
      for (const GuildMemberState& member : guild->members) {
        total_level += member.level;
      }
      const auto average =
          count == 0 ? 0U : static_cast<uint32_t>(total_level / count);
      bool matched = false;
      if (query.by_range) {
        matched = in_range(guild->level, query.level_min, query.level_max) &&
                  in_range(count, query.member_min, query.member_max) &&
                  in_range(average, query.average_min, query.average_max);
      } else if (query.by == GuildSearchBy::kName) {
        matched = matches(guild->name);
      } else if (query.by == GuildSearchBy::kMaster) {
        matched = matches(master_name);
      } else {
        matched = matches(guild->name) || matches(master_name);
      }
      if (matched) {
        entries.push_back(packets::GuildSearchEntry{.guild_id = guild->id,
                                                    .level = guild->level,
                                                    .name = guild->name,
                                                    .master_name = master_name,
                                                    .member_count = count,
                                                    .average_level = average});
      }
    }
    Send(character_id, packets::GuildSearchResult(entries));
  });
}

std::span<const Guild* const> GuildService::RankedFirst(
    const size_t count) const {
  return std::span<const Guild* const>(ranked_).first(
      std::min(count, ranked_.size()));
}

void GuildService::LoadContentRank(const uint32_t character_id) {
  SubmitClientRequest([this, character_id] {
    if (Online(character_id) != nullptr) {
      Send(character_id, packets::GuildContentInitRank(RankedFirst(
                             constants::kGuildContentRankMaxEntries)));
    }
  });
}

void GuildService::ShowRanking(const uint32_t character_id) {
  Submit([this, character_id] {
    Send(character_id, packets::ShowGuildRanking(
                           RankedFirst(constants::kGuildRankingDialogEntries)));
  });
}

void GuildService::IncreaseMaxMembers(
    const uint32_t character_id,
    std::shared_ptr<user::CharacterSnapshot> snapshot) {
  Submit([this, character_id, snapshot = std::move(snapshot)] mutable {
    auto failed = std::make_shared<const net::OutPacket>(
        packets::GuildResultMessage(GuildResultType::kIncMaxMemberNumUnknown));
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr ||
        guild->FindMember(character_id)->grade != GuildGrade::kMaster ||
        guild->max_member_raise_pending ||
        guild->max_member_num + constants::kGuildMaxMembersStep >
            constants::kGuildMaxMembers) {
      Refund(character_id, snapshot->save_seq,
             db::PendingMoneySource::kGuildMaxMembers,
             constants::kGuildIncreaseMaxMembersMoney, std::move(failed));
      return;
    }
    const uint32_t max_member_num =
        guild->max_member_num + constants::kGuildMaxMembersStep;
    const db::GuildPaidRow paid{.guild_id = guild->id,
                                .change = db::GuildPaidChange::kMaxMemberNum,
                                .max_member_num = max_member_num};
    guild->max_member_raise_pending = true;
    SavePaidGuild(character_id, paid, std::move(snapshot),
                  db::PendingMoneySource::kGuildMaxMembers,
                  constants::kGuildIncreaseMaxMembersMoney, std::move(failed),
                  [this, guild_id = guild->id, max_member_num](Guild* stored) {
                    if (Guild* raised = FindGuild(guild_id)) {
                      raised->max_member_raise_pending = false;
                    }
                    if (stored == nullptr) {
                      return;
                    }
                    stored->max_member_num =
                        std::max(stored->max_member_num, max_member_num);
                    util::LogInfo("[Guild] Guild {} now holds {} members.",
                                  stored->id, stored->max_member_num);
                    Broadcast(*stored, packets::IncMaxMemberNumDone(*stored));
                    SyncMemberships(*stored, false);
                  });
  });
}

void GuildService::ChangeName(const uint32_t character_id, std::string name) {
  Submit([this, character_id, name = std::move(name)] {
    Guild* guild = GuildOf(character_id);
    const GuildCharacter* changer = Online(character_id);
    if (guild == nullptr || changer == nullptr ||
        guild->FindMember(character_id)->grade != GuildGrade::kMaster ||
        !IsValidGuildName(name) || IsNameTaken(name, character_id)) {
      Send(character_id,
           packets::GuildResultMessage(GuildResultType::kChangeNameUnknown));
      return;
    }
    util::LogInfo("[Guild] {} renamed guild {} ({}) to {}.", character_id,
                  guild->name, guild->id, name);
    guild->name = name;
    PersistGuild(*guild);
    Broadcast(*guild, packets::ChangeNameDone(*guild, changer->name));
    SyncMemberships(*guild, true);
    alliances_.OnGuildChanged(*guild);
  });
}

void GuildService::BbsRequest(const uint32_t character_id,
                              GuildBbsRequest request) {
  SubmitClientRequest([this, character_id, request = std::move(request)] {
    bbs_.Handle(character_id, request);
  });
}

void GuildService::Chat(const uint32_t character_id, std::string text) {
  SubmitClientRequest([this, character_id, text = std::move(text)] {
    const Guild* guild = GuildOf(character_id);
    const GuildCharacter* speaker = Online(character_id);
    if (guild == nullptr || speaker == nullptr) {
      return;
    }
    const auto shared = std::make_shared<const net::OutPacket>(
        net::packets::field::GroupMessage(
            net::packets::field::GroupMessageType::kGuild, speaker->name,
            text));
    for (const GuildMemberState& member : guild->members) {
      if (member.online && member.character_id != character_id) {
        Send(member.character_id, shared);
      }
    }
  });
}

void GuildService::CheckGuildChatRoom(const uint32_t character_id,
                                      const uint32_t guild_id,
                                      std::function<void(bool)> reply) {
  SubmitClientRequest([this, character_id, guild_id, reply = std::move(reply)] {
    const Guild* guild = GuildOf(character_id);
    reply(guild != nullptr && guild->id == guild_id &&
          Online(character_id) != nullptr);
  });
}

void GuildService::GetGuildChatMembers(
    const uint32_t character_id, const uint32_t guild_id,
    std::function<void(std::vector<uint32_t>)> reply) {
  SubmitClientRequest([this, character_id, guild_id, reply = std::move(reply)] {
    const Guild* guild = GuildOf(character_id);
    std::vector<uint32_t> member_ids;
    if (guild != nullptr && guild->id == guild_id &&
        Online(character_id) != nullptr) {
      member_ids.reserve(guild->members.size());
      for (const GuildMemberState& member : guild->members) {
        member_ids.push_back(member.character_id);
      }
    }
    reply(std::move(member_ids));
  });
}

void GuildService::SendGuildChat(const uint32_t character_id,
                                 std::vector<uint32_t> member_ids,
                                 std::string text) {
  SubmitClientRequest([this, character_id, member_ids = std::move(member_ids),
                       text = std::move(text)] {
    const Guild* guild = GuildOf(character_id);
    const GuildCharacter* speaker = Online(character_id);
    if (guild == nullptr || speaker == nullptr) {
      return;
    }
    std::shared_ptr<const net::OutPacket> shared;
    for (const uint32_t member_id : member_ids) {
      const GuildMemberState* member = guild->FindMember(member_id);
      if (member == nullptr || !member->online || member_id == character_id) {
        continue;
      }
      if (shared == nullptr) {
        shared = std::make_shared<const net::OutPacket>(
            net::packets::field::GroupMessage(
                net::packets::field::GroupMessageType::kGuild, speaker->name,
                text));
      }
      Send(member_id, shared);
    }
  });
}

void GuildService::AdminAddPoint(const uint32_t character_id,
                                 const int32_t point) {
  Submit([this, character_id, point] {
    if (Guild* guild = GuildOf(character_id)) {
      AddPoint(*guild, point);
      PersistGuild(*guild);
    }
  });
}

void GuildService::AdminAddBattleSp(const uint32_t character_id,
                                    const int32_t battle_sp) {
  Submit([this, character_id, battle_sp] {
    if (Guild* guild = GuildOf(character_id)) {
      guild->battle_sp = std::max(0, AddClamped(guild->battle_sp, battle_sp));
      PersistGuild(*guild);
      Broadcast(*guild, packets::BattleSkillOpen(guild->battle_sp));
    }
  });
}

void GuildService::AdminAddGgp(const uint32_t character_id, const int32_t ggp) {
  Submit([this, character_id, ggp] {
    if (Guild* guild = GuildOf(character_id)) {
      guild->ggp = std::max(0, AddClamped(guild->ggp, ggp));
      PersistGuild(*guild);
      Broadcast(*guild, packets::SetGgpDone(*guild));
    }
  });
}

void GuildService::AdminAddIgp(const uint32_t character_id, const int32_t igp) {
  Submit([this, character_id, igp] {
    Guild* guild = GuildOf(character_id);
    GuildMemberState* member =
        guild != nullptr ? guild->FindMember(character_id) : nullptr;
    if (member == nullptr) {
      return;
    }
    member->igp = std::max(0, AddClamped(member->igp, igp));
    PersistMember(*guild, *member);
    Broadcast(*guild, packets::SetIgpDone(guild->id, *member));
  });
}

void GuildService::AdminResetBattleSkills(const uint32_t character_id) {
  Submit([this, character_id] {
    Guild* guild = GuildOf(character_id);
    if (guild == nullptr) {
      return;
    }
    for (GuildSkillEntry& skill : guild->skills) {
      if (IsGuildBattleSkill(skill.skill_id) && skill.level > 0) {
        skill.level = 0;
        PersistSkill(*guild, skill);
      }
    }
    Broadcast(*guild, packets::ResetBattleSkill(guild->id));
    SyncMemberships(*guild, false);
  });
}

}  // namespace lonems::world::guild
