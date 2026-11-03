#ifndef LONEMS_WORLD_GUILD_GUILD_BBS_H_
#define LONEMS_WORLD_GUILD_GUILD_BBS_H_

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "db/guild_repository.h"
#include "net/packet.h"

namespace lonems::world::guild {

class GuildService;

// CP 368 nType, the GuildBBSUI senders
enum class GuildBbsRequestType : uint8_t {
  // GuildBBSUI::SendRegisterRecord 0xFDA340: edit [u32], notice, str, str, u32
  kRegister = 0,
  // GuildBBSUI::SendDeleteRecord 0xFDA640: u32 record
  kDeleteRecord = 1,
  // GuildBBSUI::SendLoadPages 0xFD7060: u32 page
  kLoadPages = 2,
  // GuildBBSUI::SendLoadRecord 0xFD70F0: u32 record
  kLoadRecord = 3,
  // GuildBBSUI::SendReply 0xFDA760: u32 record, str text
  kReply = 4,
  // GuildBBSUI::SendDeleteReply 0xFD74E0: u32 record, u32 reply
  kDeleteReply = 5,
};

// One CP 368 request after the opcode
struct GuildBbsRequest {
  GuildBbsRequestType type = GuildBbsRequestType::kLoadPages;
  bool is_edit = false;
  uint32_t record_id = 0;
  bool is_notice = false;
  std::string title;
  // The record body, or the reply text
  std::string text;
  uint32_t emoticon = 0;
  uint32_t page = 0;
  uint32_t reply_id = 0;

  // False for an unknown type, a short packet or trailing bytes
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

struct GuildBbsReply {
  uint32_t reply_id = 0;
  uint32_t poster_id = 0;
  int64_t posted_at = 0;
  std::string text;
};

struct GuildBbsRecord {
  uint32_t record_id = 0;
  uint32_t poster_id = 0;
  std::string title;
  std::string body;
  uint32_t emoticon = 0;
  bool is_notice = false;
  int64_t posted_at = 0;
  // Sorted by reply id
  std::vector<GuildBbsReply> replies;
};

// Server-only. Every guild board of one world, owned by its GuildService and
// run on its context
class GuildBbs {
 public:
  explicit GuildBbs(GuildService& guilds) : guilds_(guilds) {}

  void OnLoaded(const db::GuildRows& rows);
  void Handle(uint32_t character_id, const GuildBbsRequest& request);
  // The rows go with the guild (ON DELETE CASCADE)
  void OnGuildRemoved(uint32_t guild_id) { boards_.erase(guild_id); }

 private:
  // Sorted by record id
  using Board = std::vector<GuildBbsRecord>;

  void Register(uint32_t character_id, uint32_t guild_id, bool privileged,
                const GuildBbsRequest& request);
  void DeleteRecord(uint32_t character_id, uint32_t guild_id, bool privileged,
                    uint32_t record_id);
  void Reply(uint32_t character_id, uint32_t guild_id,
             const GuildBbsRequest& request);
  void DeleteReply(uint32_t character_id, uint32_t guild_id, bool privileged,
                   const GuildBbsRequest& request);
  void SendPage(uint32_t character_id, const Board& board, uint32_t page);
  void SendRecord(uint32_t character_id, const Board& board,
                  uint32_t record_id);
  void PersistRecord(uint32_t guild_id, const GuildBbsRecord& record);
  void PersistRecordRemoved(uint32_t record_id);
  void PersistReply(uint32_t record_id, const GuildBbsReply& reply);
  void PersistReplyRemoved(uint32_t reply_id);

  GuildService& guilds_;
  std::unordered_map<uint32_t, Board> boards_;
  uint32_t next_record_id_ = 1;
  uint32_t next_reply_id_ = 1;
};

}  // namespace lonems::world::guild

#endif  // LONEMS_WORLD_GUILD_GUILD_BBS_H_
