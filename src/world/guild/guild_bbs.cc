#include "world/guild/guild_bbs.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "db/connection.h"
#include "db/guild_repository.h"
#include "game/constants/social/guild_constants.h"
#include "net/packet.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "util/log.h"
#include "util/time.h"
#include "world/guild/guild.h"
#include "world/guild/guild_service.h"

namespace lonems::world::guild {

namespace {

namespace packets = net::packets::wvs_context;
namespace constants = game::constants;

// GuildBBSUI emoticons: the basic 0-2 and the cash 100-106
constexpr uint32_t kLastBasicEmoticon = 2;
constexpr uint32_t kFirstCashEmoticon = 100;
constexpr uint32_t kLastCashEmoticon = 106;

bool IsValidEmoticon(const uint32_t emoticon) {
  return emoticon <= kLastBasicEmoticon ||
         (emoticon >= kFirstCashEmoticon && emoticon <= kLastCashEmoticon);
}

bool IsValidText(const std::string_view text, const size_t max_length) {
  return !text.empty() && text.size() <= max_length;
}

GuildBbsRecord* FindRecord(std::vector<GuildBbsRecord>& board,
                           const uint32_t record_id) {
  const auto found = std::ranges::lower_bound(board, record_id, {},
                                              &GuildBbsRecord::record_id);
  return found != board.end() && found->record_id == record_id ? &*found
                                                               : nullptr;
}

const GuildBbsRecord* FindRecord(const std::vector<GuildBbsRecord>& board,
                                 const uint32_t record_id) {
  const auto found = std::ranges::lower_bound(board, record_id, {},
                                              &GuildBbsRecord::record_id);
  return found != board.end() && found->record_id == record_id ? &*found
                                                               : nullptr;
}

packets::GuildBbsEntry MakeEntry(const GuildBbsRecord& record) {
  return packets::GuildBbsEntry{
      .record_id = record.record_id,
      .poster_id = record.poster_id,
      .title = record.title,
      .posted_at = record.posted_at,
      .emoticon = record.emoticon,
      .reply_count = static_cast<uint32_t>(record.replies.size())};
}

}  // namespace

bool GuildBbsRequest::Decode(net::InPacket& packet) {
  type = static_cast<GuildBbsRequestType>(packet.Decode1());
  switch (type) {
    case GuildBbsRequestType::kRegister:
      is_edit = packet.Decode1() != 0;
      if (is_edit) {
        record_id = packet.Decode4();
      }
      is_notice = packet.Decode1() != 0;
      title = std::string(packet.DecodeStr());
      text = std::string(packet.DecodeStr());
      emoticon = packet.Decode4();
      break;
    case GuildBbsRequestType::kDeleteRecord:
    case GuildBbsRequestType::kLoadRecord:
      record_id = packet.Decode4();
      break;
    case GuildBbsRequestType::kLoadPages:
      page = packet.Decode4();
      break;
    case GuildBbsRequestType::kReply:
      record_id = packet.Decode4();
      text = std::string(packet.DecodeStr());
      break;
    case GuildBbsRequestType::kDeleteReply:
      record_id = packet.Decode4();
      reply_id = packet.Decode4();
      break;
    default:
      return false;
  }
  return !packet.failed() && packet.remaining() == 0;
}

void GuildBbs::OnLoaded(const db::GuildRows& rows) {
  for (const db::GuildBbsRecordRow& row : rows.bbs_records) {
    boards_[row.guild_id].push_back(
        GuildBbsRecord{.record_id = row.record_id,
                       .poster_id = row.poster_id,
                       .title = std::string(row.title.view()),
                       .body = std::string(row.body.view()),
                       .emoticon = row.emoticon,
                       .is_notice = row.is_notice != 0,
                       .posted_at = row.posted_at,
                       .replies = {}});
    next_record_id_ = std::max(next_record_id_, row.record_id + 1);
  }
  std::unordered_map<uint32_t, uint32_t> guild_of_record;
  for (const auto& [guild_id, board] : boards_) {
    for (const GuildBbsRecord& record : board) {
      guild_of_record.emplace(record.record_id, guild_id);
    }
  }
  for (const db::GuildBbsReplyRow& row : rows.bbs_replies) {
    next_reply_id_ = std::max(next_reply_id_, row.reply_id + 1);
    const auto guild = guild_of_record.find(row.record_id);
    if (guild == guild_of_record.end()) {
      continue;
    }
    if (GuildBbsRecord* record =
            FindRecord(boards_[guild->second], row.record_id)) {
      record->replies.push_back(
          GuildBbsReply{.reply_id = row.reply_id,
                        .poster_id = row.poster_id,
                        .posted_at = row.posted_at,
                        .text = std::string(row.text.view())});
    }
  }
}

void GuildBbs::Handle(const uint32_t character_id,
                      const GuildBbsRequest& request) {
  const Guild* guild = guilds_.GuildOf(character_id);
  if (guild == nullptr) {
    return;
  }
  const bool privileged =
      IsGuildManager(guild->FindMember(character_id)->grade);
  const uint32_t guild_id = guild->id;
  switch (request.type) {
    case GuildBbsRequestType::kRegister:
      Register(character_id, guild_id, privileged, request);
      return;
    case GuildBbsRequestType::kDeleteRecord:
      DeleteRecord(character_id, guild_id, privileged, request.record_id);
      return;
    case GuildBbsRequestType::kLoadPages:
      SendPage(character_id, boards_[guild_id], request.page);
      return;
    case GuildBbsRequestType::kLoadRecord:
      SendRecord(character_id, boards_[guild_id], request.record_id);
      return;
    case GuildBbsRequestType::kReply:
      Reply(character_id, guild_id, request);
      return;
    case GuildBbsRequestType::kDeleteReply:
      DeleteReply(character_id, guild_id, privileged, request);
      return;
  }
}

void GuildBbs::Register(const uint32_t character_id, const uint32_t guild_id,
                        const bool privileged, const GuildBbsRequest& request) {
  if (!IsValidText(request.title, constants::kGuildBbsTitleMaxLength) ||
      !IsValidText(request.text, constants::kGuildBbsBodyMaxLength) ||
      !IsValidEmoticon(request.emoticon) ||
      (request.is_notice && !privileged)) {
    return;
  }
  Board& board = boards_[guild_id];
  const auto notice = std::ranges::find_if(
      board, [](const GuildBbsRecord& record) { return record.is_notice; });
  if (request.is_notice && notice != board.end() &&
      (!request.is_edit || notice->record_id != request.record_id)) {
    return;
  }
  if (request.is_edit) {
    GuildBbsRecord* record = FindRecord(board, request.record_id);
    if (record == nullptr) {
      guilds_.Send(character_id, packets::GuildBbsDeletedRecord());
      return;
    }
    if (record->poster_id != character_id && !privileged) {
      return;
    }
    record->title = request.title;
    record->body = request.text;
    record->emoticon = request.emoticon;
    record->is_notice = request.is_notice;
    PersistRecord(guild_id, *record);
    SendRecord(character_id, board, record->record_id);
    return;
  }
  if (board.size() >= constants::kGuildBbsMaxRecords) {
    return;
  }
  const GuildBbsRecord& record =
      board.emplace_back(GuildBbsRecord{.record_id = next_record_id_++,
                                        .poster_id = character_id,
                                        .title = request.title,
                                        .body = request.text,
                                        .emoticon = request.emoticon,
                                        .is_notice = request.is_notice,
                                        .posted_at = util::NowUnixMillis(),
                                        .replies = {}});
  PersistRecord(guild_id, record);
  SendRecord(character_id, board, record.record_id);
}

void GuildBbs::DeleteRecord(const uint32_t character_id,
                            const uint32_t guild_id, const bool privileged,
                            const uint32_t record_id) {
  Board& board = boards_[guild_id];
  const GuildBbsRecord* record = FindRecord(board, record_id);
  if (record == nullptr) {
    guilds_.Send(character_id, packets::GuildBbsDeletedRecord());
    return;
  }
  if (record->poster_id != character_id && !privileged) {
    return;
  }
  std::erase_if(board, [record_id](const GuildBbsRecord& entry) {
    return entry.record_id == record_id;
  });
  PersistRecordRemoved(record_id);
}

void GuildBbs::Reply(const uint32_t character_id, const uint32_t guild_id,
                     const GuildBbsRequest& request) {
  if (!IsValidText(request.text, constants::kGuildBbsReplyMaxLength)) {
    return;
  }
  Board& board = boards_[guild_id];
  GuildBbsRecord* record = FindRecord(board, request.record_id);
  if (record == nullptr) {
    guilds_.Send(character_id, packets::GuildBbsDeletedRecord());
    return;
  }
  if (record->replies.size() >= constants::kGuildBbsMaxReplies) {
    return;
  }
  const GuildBbsReply& reply = record->replies.emplace_back(
      GuildBbsReply{.reply_id = next_reply_id_++,
                    .poster_id = character_id,
                    .posted_at = util::NowUnixMillis(),
                    .text = request.text});
  PersistReply(record->record_id, reply);
  SendRecord(character_id, board, record->record_id);
}

void GuildBbs::DeleteReply(const uint32_t character_id, const uint32_t guild_id,
                           const bool privileged,
                           const GuildBbsRequest& request) {
  Board& board = boards_[guild_id];
  GuildBbsRecord* record = FindRecord(board, request.record_id);
  if (record == nullptr) {
    guilds_.Send(character_id, packets::GuildBbsDeletedRecord());
    return;
  }
  const auto reply = std::ranges::find(record->replies, request.reply_id,
                                       &GuildBbsReply::reply_id);
  if (reply == record->replies.end() ||
      (reply->poster_id != character_id && !privileged)) {
    return;
  }
  const uint32_t reply_id = reply->reply_id;
  record->replies.erase(reply);
  PersistReplyRemoved(reply_id);
  SendRecord(character_id, board, record->record_id);
}

void GuildBbs::SendPage(const uint32_t character_id, const Board& board,
                        const uint32_t page) {
  const GuildBbsRecord* notice = nullptr;
  std::vector<packets::GuildBbsEntry> entries;
  uint32_t total = 0;
  const uint64_t first = uint64_t{page} * constants::kGuildBbsPageSize;
  for (const GuildBbsRecord& record : std::ranges::reverse_view(board)) {
    if (record.is_notice) {
      notice = &record;
      continue;
    }
    if (total >= first && entries.size() < constants::kGuildBbsPageSize) {
      entries.push_back(MakeEntry(record));
    }
    ++total;
  }
  if (notice != nullptr) {
    const packets::GuildBbsEntry notice_entry = MakeEntry(*notice);
    guilds_.Send(character_id,
                 packets::GuildBbsLoadPages(&notice_entry, total, entries));
    return;
  }
  guilds_.Send(character_id,
               packets::GuildBbsLoadPages(nullptr, total, entries));
}

void GuildBbs::SendRecord(const uint32_t character_id, const Board& board,
                          const uint32_t record_id) {
  const GuildBbsRecord* record = FindRecord(board, record_id);
  if (record == nullptr) {
    guilds_.Send(character_id, packets::GuildBbsDeletedRecord());
    return;
  }
  std::vector<packets::GuildBbsReplyView> replies;
  replies.reserve(record->replies.size());
  for (const GuildBbsReply& reply : record->replies) {
    replies.push_back(packets::GuildBbsReplyView{.reply_id = reply.reply_id,
                                                 .poster_id = reply.poster_id,
                                                 .posted_at = reply.posted_at,
                                                 .text = reply.text});
  }
  guilds_.Send(character_id,
               packets::GuildBbsLoadRecord(
                   packets::GuildBbsRecordView{.record_id = record->record_id,
                                               .poster_id = record->poster_id,
                                               .posted_at = record->posted_at,
                                               .title = record->title,
                                               .body = record->body,
                                               .emoticon = record->emoticon,
                                               .replies = replies}));
}

void GuildBbs::PersistRecord(const uint32_t guild_id,
                             const GuildBbsRecord& record) {
  db::GuildBbsRecordRow row{
      .record_id = record.record_id,
      .guild_id = guild_id,
      .poster_id = record.poster_id,
      .title = {},
      .body = {},
      .emoticon = record.emoticon,
      .is_notice = static_cast<uint8_t>(record.is_notice ? 1 : 0),
      .posted_at = record.posted_at};
  row.title.assign(record.title);
  row.body.assign(record.body);
  guilds_.database_.Run(guilds_.world_id_, [world_id = guilds_.world_id_,
                                            row](db::Connection& connection) {
    return db::SaveGuildBbsRecord(connection, world_id, row);
  });
}

void GuildBbs::PersistRecordRemoved(const uint32_t record_id) {
  guilds_.database_.Run(
      guilds_.world_id_,
      [world_id = guilds_.world_id_, record_id](db::Connection& connection) {
        return db::DeleteGuildBbsRecord(connection, world_id, record_id);
      });
}

void GuildBbs::PersistReply(const uint32_t record_id,
                            const GuildBbsReply& reply) {
  db::GuildBbsReplyRow row{.reply_id = reply.reply_id,
                           .record_id = record_id,
                           .poster_id = reply.poster_id,
                           .text = {},
                           .posted_at = reply.posted_at};
  row.text.assign(reply.text);
  guilds_.database_.Run(guilds_.world_id_, [world_id = guilds_.world_id_,
                                            row](db::Connection& connection) {
    return db::SaveGuildBbsReply(connection, world_id, row);
  });
}

void GuildBbs::PersistReplyRemoved(const uint32_t reply_id) {
  guilds_.database_.Run(
      guilds_.world_id_,
      [world_id = guilds_.world_id_, reply_id](db::Connection& connection) {
        return db::DeleteGuildBbsReply(connection, world_id, reply_id);
      });
}

}  // namespace lonems::world::guild
