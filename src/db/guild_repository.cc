#include "db/guild_repository.h"

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "db/character_repository.h"
#include "db/connection.h"
#include "db/statements.h"

namespace lonems::db {

namespace {

constexpr uint32_t kErrorGuildRollback = 101;
// GUILDMEMBER nGrade 1 is the master
constexpr uint8_t kGuildMasterGrade = 1;

template <typename Row>
Status ReadAll(Rows& rows, std::vector<Row>& out) {
  for (;;) {
    Row row;
    auto found = rows.NextRow(row);
    if (!found) {
      return std::unexpected(std::move(found.error()));
    }
    if (!*found) {
      return {};
    }
    out.push_back(row);
  }
}

template <typename Row>
Status QueryAll(Connection& connection, const StatementId id,
                const uint8_t world_id, std::vector<Row>& out) {
  auto rows = connection.statement(id).Query(world_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  return ReadAll(*rows, out);
}

struct GuildMembership {
  uint32_t guild_id = 0;
  uint8_t grade = 0;
};

Result<std::optional<GuildMembership>> FindMembership(
    Connection& connection, const uint32_t character_id) {
  auto rows = connection.statement(StatementId::kSelectGuildMembership)
                  .Query(character_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  GuildMembership membership;
  auto found = rows->Next(membership.guild_id, membership.grade);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(membership) : std::nullopt;
}

auto GuildParams(const uint8_t& world_id, const GuildRow& guild) {
  return std::tuple_cat(std::tie(world_id), guild.Columns());
}

auto AllianceParams(const uint8_t& world_id, const AllianceRow& alliance) {
  return std::tuple_cat(std::tie(world_id), alliance.Columns());
}

Result<std::optional<uint32_t>> FindAllianceMaxMemberNum(
    Connection& connection, const uint8_t world_id,
    const uint32_t alliance_id) {
  auto rows = connection.statement(StatementId::kSelectAllianceMaxMemberNum)
                  .Query(world_id, alliance_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  uint32_t max_member_num = 0;
  auto found = rows->Next(max_member_num);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(max_member_num) : std::nullopt;
}

struct GuildPaidState {
  uint32_t max_member_num = 0;
  uint16_t mark_bg = 0;
  uint8_t mark_bg_color = 0;
  uint16_t mark = 0;
  uint8_t mark_color = 0;
};

Result<std::optional<GuildPaidState>> FindGuildPaidState(
    Connection& connection, const uint8_t world_id, const uint32_t guild_id) {
  auto rows = connection.statement(StatementId::kSelectGuildPaidState)
                  .Query(world_id, guild_id);
  if (!rows) {
    return std::unexpected(std::move(rows.error()));
  }
  GuildPaidState state;
  auto found = rows->Next(state.max_member_num, state.mark_bg,
                          state.mark_bg_color, state.mark, state.mark_color);
  if (!found) {
    return std::unexpected(std::move(found.error()));
  }
  return *found ? std::optional(state) : std::nullopt;
}

bool IsPaidChangeStored(const GuildPaidState& stored, const GuildRow& guild,
                        const GuildPaidChange change) {
  switch (change) {
    case GuildPaidChange::kMaxMemberNum:
      return stored.max_member_num >= guild.max_member_num;
    case GuildPaidChange::kMark:
      return stored.mark_bg == guild.mark_bg &&
             stored.mark_bg_color == guild.mark_bg_color &&
             stored.mark == guild.mark && stored.mark_color == guild.mark_color;
  }
  return false;
}

Status InsertMember(Connection& connection, const uint8_t world_id,
                    const GuildMemberRow& member) {
  return connection.statement(StatementId::kUpsertGuildMember)
      .Execute(member.character_id, world_id, member.guild_id, member.grade,
               member.alliance_grade, member.commitment, member.day_commitment,
               member.igp, member.commitment_inc_time);
}

}  // namespace

Result<GuildRows> LoadGuilds(Connection& connection, const uint8_t world_id) {
  GuildRows result;
  if (auto status = QueryAll(connection, StatementId::kSelectGuildsByWorld,
                             world_id, result.guilds);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status =
          QueryAll(connection, StatementId::kSelectGuildMembersByWorld,
                   world_id, result.members);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status =
          QueryAll(connection, StatementId::kSelectGuildJoinRequestsByWorld,
                   world_id, result.join_requests);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status = QueryAll(connection, StatementId::kSelectGuildSkillsByWorld,
                             world_id, result.skills);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status = QueryAll(connection, StatementId::kSelectAlliancesByWorld,
                             world_id, result.alliances);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status =
          QueryAll(connection, StatementId::kSelectGuildBbsRecordsByWorld,
                   world_id, result.bbs_records);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  if (auto status =
          QueryAll(connection, StatementId::kSelectGuildBbsRepliesByWorld,
                   world_id, result.bbs_replies);
      !status) {
    return std::unexpected(std::move(status.error()));
  }
  return result;
}

Status SaveGuild(Connection& connection, const uint8_t world_id,
                 const GuildRow& guild) {
  return connection.statement(StatementId::kUpsertGuild)
      .ExecuteTuple(GuildParams(world_id, guild));
}

Status DeleteGuild(Connection& connection, const uint8_t world_id,
                   const uint32_t guild_id) {
  return connection.statement(StatementId::kDeleteGuild)
      .Execute(world_id, guild_id);
}

Status SaveGuildMember(Connection& connection, const uint8_t world_id,
                       const GuildMemberRow& member) {
  return InsertMember(connection, world_id, member);
}

Status DeleteGuildMember(Connection& connection, const uint32_t character_id) {
  return connection.statement(StatementId::kDeleteGuildMember)
      .Execute(character_id);
}

Status SaveGuildJoinRequest(Connection& connection, const uint8_t world_id,
                            const GuildJoinRequestRow& request) {
  return connection.statement(StatementId::kUpsertGuildJoinRequest)
      .Execute(request.character_id, world_id, request.guild_id,
               request.requested_at);
}

Status DeleteGuildJoinRequest(Connection& connection,
                              const uint32_t character_id) {
  return connection.statement(StatementId::kDeleteGuildJoinRequest)
      .Execute(character_id);
}

Status SaveGuildSkill(Connection& connection, const uint8_t world_id,
                      const GuildSkillRow& skill) {
  return connection.statement(StatementId::kUpsertGuildSkill)
      .Execute(world_id, skill.guild_id, skill.skill_id, skill.level,
               skill.date_expire, skill.buyer_name, skill.extender_name);
}

Result<bool> IsGuildMaster(Connection& connection,
                           const uint32_t character_id) {
  auto membership = FindMembership(connection, character_id);
  if (!membership) {
    return std::unexpected(std::move(membership.error()));
  }
  const auto& member = *membership;
  return member.has_value() && member->grade == kGuildMasterGrade;
}

// A rerun after a lost COMMIT ack finds its own save stored, then its guild
Result<GuildCreateOutcome> CreateGuild(Connection& connection,
                                       const uint8_t world_id,
                                       const GuildRow& guild,
                                       const GuildMemberRow& master,
                                       const CharacterRows& creator) {
  GuildCreateOutcome outcome = GuildCreateOutcome::kCreated;
  auto result = connection.Transaction([&] -> Status {
    auto saved = SaveCharacter(connection, creator);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      auto membership = FindMembership(connection, master.character_id);
      if (!membership) {
        return std::unexpected(std::move(membership.error()));
      }
      const auto& member = *membership;
      outcome = member.has_value() && member->guild_id == guild.id &&
                        member->grade == kGuildMasterGrade
                    ? GuildCreateOutcome::kCreated
                    : GuildCreateOutcome::kStaleCharacter;
      return std::unexpected(DbError{.code = kErrorGuildRollback,
                                     .message = "guild create rollback"});
    }
    if (auto status = connection.statement(StatementId::kInsertGuild)
                          .ExecuteTuple(GuildParams(world_id, guild));
        !status) {
      if (status.error().IsDuplicateKey()) {
        outcome = GuildCreateOutcome::kNameUsed;
        return std::unexpected(
            DbError{.code = kErrorGuildRollback, .message = "guild name used"});
      }
      return status;
    }
    return InsertMember(connection, world_id, master);
  });
  if (!result && result.error().code != kErrorGuildRollback) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

Status SaveAlliance(Connection& connection, const uint8_t world_id,
                    const AllianceRow& alliance) {
  return connection.statement(StatementId::kUpsertAlliance)
      .ExecuteTuple(AllianceParams(world_id, alliance));
}

Status DeleteAlliance(Connection& connection, const uint8_t world_id,
                      const uint32_t alliance_id) {
  return connection.statement(StatementId::kDeleteAlliance)
      .Execute(world_id, alliance_id);
}

// A rerun after a lost COMMIT ack finds its own save, then its alliance
Result<AlliancePaidOutcome> CreateAlliance(
    Connection& connection, const uint8_t world_id, const AllianceRow& alliance,
    const std::span<const GuildRow> guilds,
    const std::span<const GuildMemberRow> members,
    const CharacterRows& creator) {
  AlliancePaidOutcome outcome = AlliancePaidOutcome::kSaved;
  auto result = connection.Transaction([&] -> Status {
    auto saved = SaveCharacter(connection, creator);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      auto stored = FindAllianceMaxMemberNum(connection, world_id, alliance.id);
      if (!stored) {
        return std::unexpected(std::move(stored.error()));
      }
      outcome = stored->has_value() ? AlliancePaidOutcome::kSaved
                                    : AlliancePaidOutcome::kStaleCharacter;
      return std::unexpected(DbError{.code = kErrorGuildRollback,
                                     .message = "alliance create rollback"});
    }
    if (auto status = connection.statement(StatementId::kInsertAlliance)
                          .ExecuteTuple(AllianceParams(world_id, alliance));
        !status) {
      if (status.error().IsDuplicateKey()) {
        outcome = AlliancePaidOutcome::kNameUsed;
        return std::unexpected(DbError{.code = kErrorGuildRollback,
                                       .message = "alliance name used"});
      }
      return status;
    }
    for (const GuildRow& guild : guilds) {
      if (auto status = SaveGuild(connection, world_id, guild); !status) {
        return status;
      }
    }
    for (const GuildMemberRow& member : members) {
      if (auto status = InsertMember(connection, world_id, member); !status) {
        return status;
      }
    }
    return {};
  });
  if (!result && result.error().code != kErrorGuildRollback) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

// A rerun after a lost COMMIT ack finds its own save and the raised capacity
Result<AlliancePaidOutcome> SaveAllianceCapacity(Connection& connection,
                                                 const uint8_t world_id,
                                                 const AllianceRow& alliance,
                                                 const CharacterRows& payer) {
  AlliancePaidOutcome outcome = AlliancePaidOutcome::kSaved;
  auto result = connection.Transaction([&] -> Status {
    auto saved = SaveCharacter(connection, payer);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      auto stored = FindAllianceMaxMemberNum(connection, world_id, alliance.id);
      if (!stored) {
        return std::unexpected(std::move(stored.error()));
      }
      const std::optional<uint32_t>& max_member_num = *stored;
      outcome = max_member_num.has_value() &&
                        *max_member_num >= alliance.max_member_num
                    ? AlliancePaidOutcome::kSaved
                    : AlliancePaidOutcome::kStaleCharacter;
      return std::unexpected(DbError{.code = kErrorGuildRollback,
                                     .message = "alliance capacity rollback"});
    }
    return SaveAlliance(connection, world_id, alliance);
  });
  if (!result && result.error().code != kErrorGuildRollback) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

Result<AlliancePaidOutcome> SaveGuildPaid(Connection& connection,
                                          const uint8_t world_id,
                                          const GuildRow& guild,
                                          const GuildPaidChange change,
                                          const CharacterRows& payer) {
  AlliancePaidOutcome outcome = AlliancePaidOutcome::kSaved;
  auto result = connection.Transaction([&] -> Status {
    auto saved = SaveCharacter(connection, payer);
    if (!saved) {
      return std::unexpected(std::move(saved.error()));
    }
    if (!*saved) {
      auto stored = FindGuildPaidState(connection, world_id, guild.id);
      if (!stored) {
        return std::unexpected(std::move(stored.error()));
      }
      const std::optional<GuildPaidState>& state = *stored;
      outcome = state.has_value() && IsPaidChangeStored(*state, guild, change)
                    ? AlliancePaidOutcome::kSaved
                    : AlliancePaidOutcome::kStaleCharacter;
      return std::unexpected(DbError{.code = kErrorGuildRollback,
                                     .message = "guild paid rollback"});
    }
    return SaveGuild(connection, world_id, guild);
  });
  if (!result && result.error().code != kErrorGuildRollback) {
    return std::unexpected(std::move(result.error()));
  }
  return outcome;
}

Status SaveGuildBbsRecord(Connection& connection, const uint8_t world_id,
                          const GuildBbsRecordRow& record) {
  return connection.statement(StatementId::kUpsertGuildBbsRecord)
      .Execute(world_id, record.record_id, record.guild_id, record.poster_id,
               record.title, record.body, record.emoticon, record.is_notice,
               record.posted_at);
}

Status DeleteGuildBbsRecord(Connection& connection, const uint8_t world_id,
                            const uint32_t record_id) {
  return connection.statement(StatementId::kDeleteGuildBbsRecord)
      .Execute(world_id, record_id);
}

Status SaveGuildBbsReply(Connection& connection, const uint8_t world_id,
                         const GuildBbsReplyRow& reply) {
  return connection.statement(StatementId::kInsertGuildBbsReply)
      .Execute(world_id, reply.reply_id, reply.record_id, reply.poster_id,
               reply.text, reply.posted_at);
}

Status DeleteGuildBbsReply(Connection& connection, const uint8_t world_id,
                           const uint32_t reply_id) {
  return connection.statement(StatementId::kDeleteGuildBbsReply)
      .Execute(world_id, reply_id);
}

}  // namespace lonems::db
