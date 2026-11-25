#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/social/guild_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/skill/guild/guild_skill.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "server/channel/channel_server.h"
#include "user/character_save.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/social/user_guild.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "world/guild/guild.h"
#include "world/guild/guild_bbs.h"
#include "world/guild/guild_service.h"

namespace lonems::server {

namespace {

namespace packets = net::packets::wvs_context;
namespace constants = game::constants;
using world::guild::GuildService;

// CP 327 nType, KMST GuildReq_* (the senders are in each line)
enum class GuildRequestType : uint8_t {
  // after JoinGuild_Done for the local user: empty
  kLoadGuild = 0,
  // CWvsContext::RequestGuildInfoByUser 0x1718AC0 and CUIUserInfo: u32 guild id
  kFindGuildByCid = 1,
  // the guild search view: u32 guild id
  kFindGuildByGid = 2,
  // CField::InputGuildName 0x79CE80: str name
  kCheckGuildName = 4,
  // CField::SendInviteGuildMsg 0x7AD0A0: str name
  kInviteGuild = 7,
  // KMST JoinGuild: u32 guild id
  kJoinGuild = 8,
  // CField::SendWithdrawGuildMsg 0x7AD270: u32 own id, str own name
  kWithdrawGuild = 11,
  // 0x7AD430: u32 id, str name
  kKickGuild = 12,
  // KMST RemoveGuild: empty
  kRemoveGuild = 13,
  // CField::SendSetGradeNameMsg 0x79CF90: 5 x str
  kSetGradeName = 18,
  // SendSetMemberGradeRequest 0x78FB90: u32 id, u8 grade
  kSetMemberGrade = 19,
  // CField::SendSetGuildMarkMsg 0x78FC30: u16, u8, u16, u8
  kSetMark = 20,
  // KMST SetNotice: str
  kSetNotice = 21,
  // SendGuildSkillLevelSetUpRequest 0x16DAFF0: u32 skill, u8 up
  kSkillLevelSetUp = 35,
  // CUserLocal::DoActiveGuildSkill 0x1537FB0: u32 skill, then by skill
  kUseActiveSkill = 37,
  // CField::SendGuildMasterChange 0x78FCE0: u32 id
  kChangeGuildMaster = 40,
  kBattleSkillOpen = 44,
  // CGuildSearch::OnButtonClicked 0xFC00B0: u8 by range, then the query
  kSearch = 45,
  // CField::SendCreateGuildAgreeMsg 0x78FB00: u8 agree to CreateGuildAgree
  kCreateGuildAgree = 54,
};

// CP 327 type 45 u8: 1 sends the six range edits, 0 the name search
constexpr uint8_t kSearchByRange = 1;
constexpr uint8_t kSearchByName = 0;

// SKILLLEVELSETUP u8: 1 raises the level, any other value lowers it
constexpr uint8_t kSkillLevelUp = 1;

// CP 328 nType, str inviter, str own name (CFadeWnd::SendCloseMessage 87)
enum class GuildResultAnswer : uint8_t {
  kInviteRejected = 87,
};

bool IsValidMemberName(const std::string_view name) {
  return !name.empty() && name.size() < world::guild::kGuildMemberNameSize;
}

GuildService* GuildOf(ChannelServer& server) { return server.guild_service(); }

// Takes a fee and snapshots the character with it, so the guild service
// saves the fee with what it paid for. nullptr when the user cannot pay
std::shared_ptr<user::CharacterSnapshot> TakeFee(user::User& client,
                                                 const int32_t money) {
  if (client.character_data().character_stat().money < money ||
      !client.inventory().IncMoney(-int64_t{money}, false)) {
    return nullptr;
  }
  return std::make_shared<user::CharacterSnapshot>(
      client.save().SnapshotCharacterData(std::chrono::steady_clock::now()));
}

void OnCreateGuildAgree(user::User& client, GuildService& guilds,
                        const bool agree) {
  const uint32_t character_id = client.character_id();
  if (!agree) {
    guilds.CancelCreate(character_id);
    return;
  }
  std::shared_ptr<user::CharacterSnapshot> snapshot =
      TakeFee(client, constants::kGuildCreateMoney);
  if (snapshot == nullptr) {
    guilds.CancelCreate(character_id);
    client.socket().SendPacket(packets::GuildResultMessage(
        packets::GuildResultType::kCreateNewGuildUnknown));
    return;
  }
  guilds.CreateGuild(character_id, std::move(snapshot));
}

void OnSetMark(user::User& client, GuildService& guilds,
               net::InPacket& packet) {
  const uint16_t mark_bg = packet.Decode2();
  const uint8_t mark_bg_color = packet.Decode1();
  const uint16_t mark = packet.Decode2();
  const uint8_t mark_color = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0) {
    return;
  }
  std::shared_ptr<user::CharacterSnapshot> snapshot;
  if (client.guild().guild_membership().grade ==
      world::guild::GuildGrade::kMaster) {
    snapshot = TakeFee(client, constants::kGuildMarkMoney);
  }
  if (snapshot == nullptr) {
    client.socket().SendPacket(
        packets::GuildResultMessage(packets::GuildResultType::kSetMarkUnknown));
    return;
  }
  guilds.SetMark(client.character_id(), mark_bg, mark_bg_color, mark,
                 mark_color, std::move(snapshot));
}

bool IsSummonAnswer(const int32_t skill_id) {
  return skill_id == constants::kGuildSummonAnswerISummonThee ||
         skill_id == constants::kGuildSummonAnswerGuildMeetUp;
}

// CUserLocal::DoActiveGuildSkill 0x1537FB0 and the OnGuildRequest answers
void OnUseActiveSkill(ChannelServer& server, user::User& client,
                      GuildService& guilds, net::InPacket& packet) {
  using game::skill::SkillId;
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed()) {
    return;
  }
  const uint32_t character_id = client.character_id();
  if (IsSummonAnswer(skill_id)) {
    const uint32_t requester_id = packet.Decode4();
    if (!packet.failed() && packet.remaining() == 0) {
      guilds.AnswerSkillSummon(character_id, skill_id, requester_id);
    }
    return;
  }
  const auto refuse = [&client](const packets::GuildSkillUseError error) {
    client.socket().SendPacket(packets::UseGuildSkillErr(error));
  };
  if (!game::skill::IsUsableGuildActiveSkill(skill_id)) {
    util::LogWarn("[Guild] Guild skill {} of character {} is not built.",
                  skill_id, character_id);
    refuse(packets::GuildSkillUseError::kCannotUse);
    return;
  }
  world::guild::GuildSkillUse use{.skill_id = skill_id,
                                  .target_id = 0,
                                  .message = {},
                                  .whisper_icon = false};
  const auto skill = static_cast<SkillId>(skill_id);
  if (skill == SkillId::kGuildOnMyWay || skill == SkillId::kGuildISummonThee) {
    use.target_id = packet.Decode4();
  } else if (skill == SkillId::kGuildGuildMegaphone) {
    use.message = packet.DecodeStr();
    use.whisper_icon = packet.Decode1() != 0;
  }
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[Guild] Character {} sent a malformed use of skill {}.",
                  character_id, skill_id);
    return;
  }
  if (skill == SkillId::kGuildGuildMegaphone &&
      (use.message.empty() ||
       !util::IsPrintableAscii(use.message,
                               constants::kGuildMegaphoneMaxLength))) {
    refuse(packets::GuildSkillUseError::kCannotUse);
    return;
  }
  const user::User* target =
      use.target_id != 0 ? server.FindUser(use.target_id) : nullptr;
  if (const std::optional<packets::GuildSkillUseError> error =
          game::skill::CheckGuildActiveSkill(
              client, skill_id, target, std::chrono::steady_clock::now())) {
    refuse(*error);
    return;
  }
  guilds.UseSkill(character_id, std::move(use));
}

void OnSearch(const user::User& client, GuildService& guilds,
              net::InPacket& packet) {
  world::guild::GuildSearchQuery query;
  const uint8_t mode = packet.Decode1();
  if (mode == kSearchByRange) {
    query.by_range = true;
    query.level_min = packet.Decode1();
    query.level_max = packet.Decode1();
    query.member_min = packet.Decode1();
    query.member_max = packet.Decode1();
    query.average_min = packet.Decode1();
    query.average_max = packet.Decode1();
  } else if (mode == kSearchByName) {
    const uint16_t by = packet.Decode2();
    query.exact = packet.Decode1() != 0;
    query.text = packet.DecodeStr();
    if (by < std::to_underlying(world::guild::GuildSearchBy::kAll) ||
        by > std::to_underlying(world::guild::GuildSearchBy::kMaster) ||
        query.text.empty() ||
        !util::IsPrintableAscii(query.text,
                                constants::kGuildSearchMaxTextLength)) {
      return;
    }
    query.by = static_cast<world::guild::GuildSearchBy>(by);
  } else {
    return;
  }
  if (!packet.failed() && packet.remaining() == 0) {
    guilds.Search(client.character_id(), std::move(query));
  }
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildRequest) {
  GuildService* guilds = GuildOf(server);
  const auto type = static_cast<GuildRequestType>(packet.Decode1());
  if (guilds == nullptr || packet.failed()) {
    if (type == GuildRequestType::kSkillLevelSetUp) {
      client.socket().SendPacket(packets::SetSkillLevelSetUnknown(
          packets::GuildSkillLevelSetError::kLevelUp));
    }
    return;
  }
  const uint32_t character_id = client.character_id();
  switch (type) {
    case GuildRequestType::kLoadGuild:
      guilds->LoadGuild(character_id);
      return;
    case GuildRequestType::kFindGuildByCid:
    case GuildRequestType::kJoinGuild: {
      const uint32_t guild_id = packet.Decode4();
      if (!packet.failed()) {
        guilds->AnswerInvite(character_id, guild_id, true);
      }
      return;
    }
    case GuildRequestType::kFindGuildByGid: {
      const uint32_t guild_id = packet.Decode4();
      if (!packet.failed()) {
        guilds->FindGuild(character_id, guild_id);
      }
      return;
    }
    case GuildRequestType::kCheckGuildName: {
      const std::string_view name = packet.DecodeStr();
      if (!packet.failed()) {
        guilds->CheckGuildName(character_id, std::string(name));
      }
      return;
    }
    case GuildRequestType::kCreateGuildAgree: {
      const uint8_t agree = packet.Decode1();
      if (!packet.failed()) {
        OnCreateGuildAgree(client, *guilds, agree != 0);
      }
      return;
    }
    case GuildRequestType::kInviteGuild: {
      const std::string_view name = packet.DecodeStr();
      if (!packet.failed() && IsValidMemberName(name)) {
        guilds->Invite(character_id, std::string(name));
      }
      return;
    }
    case GuildRequestType::kWithdrawGuild: {
      const uint32_t own_id = packet.Decode4();
      std::ignore = packet.DecodeStr();
      if (!packet.failed() && own_id == character_id) {
        guilds->Withdraw(character_id);
      }
      return;
    }
    case GuildRequestType::kKickGuild: {
      const uint32_t target_id = packet.Decode4();
      std::ignore = packet.DecodeStr();
      if (!packet.failed() && target_id != character_id) {
        guilds->Kick(character_id, target_id);
      }
      return;
    }
    case GuildRequestType::kRemoveGuild:
      guilds->RemoveGuild(character_id);
      return;
    case GuildRequestType::kSetGradeName: {
      std::array<std::string, world::guild::kGuildGradeCount> names;
      for (std::string& name : names) {
        name = packet.DecodeStr();
      }
      if (!packet.failed()) {
        guilds->SetGradeNames(character_id, std::move(names));
      }
      return;
    }
    case GuildRequestType::kSetMemberGrade: {
      const uint32_t target_id = packet.Decode4();
      const uint8_t grade = packet.Decode1();
      if (!packet.failed()) {
        guilds->SetMemberGrade(character_id, target_id,
                               static_cast<world::guild::GuildGrade>(grade));
      }
      return;
    }
    case GuildRequestType::kSetMark:
      OnSetMark(client, *guilds, packet);
      return;
    case GuildRequestType::kSetNotice: {
      const std::string_view notice = packet.DecodeStr();
      if (!packet.failed()) {
        guilds->SetNotice(character_id, std::string(notice));
      }
      return;
    }
    case GuildRequestType::kSkillLevelSetUp: {
      const auto skill_id = static_cast<int32_t>(packet.Decode4());
      const uint8_t up = packet.Decode1();
      if (packet.failed() || packet.remaining() != 0 ||
          (client.field() != nullptr &&
           game::constants::IsStarPlanetField(client.field()->field_id()))) {
        client.socket().SendPacket(packets::SetSkillLevelSetUnknown(
            up == kSkillLevelUp
                ? packets::GuildSkillLevelSetError::kLevelUp
                : packets::GuildSkillLevelSetError::kLevelDown));
        return;
      }
      if (up == kSkillLevelUp) {
        guilds->SkillLevelUp(character_id, skill_id);
      } else {
        guilds->SkillLevelDown(character_id, skill_id);
      }
      return;
    }
    case GuildRequestType::kUseActiveSkill:
      OnUseActiveSkill(server, client, *guilds, packet);
      return;
    case GuildRequestType::kSearch:
      OnSearch(client, *guilds, packet);
      return;
    case GuildRequestType::kBattleSkillOpen:
      break;
    case GuildRequestType::kChangeGuildMaster: {
      const uint32_t target_id = packet.Decode4();
      if (!packet.failed()) {
        guilds->ChangeMaster(character_id, target_id);
      }
      return;
    }
  }
  util::LogWarn("[Guild] Character {} sent an unhandled CP 327 type {}.",
                character_id, std::to_underlying(type));
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildResult) {
  GuildService* guilds = GuildOf(server);
  const auto type = static_cast<GuildResultAnswer>(packet.Decode1());
  if (guilds == nullptr || packet.failed() ||
      type != GuildResultAnswer::kInviteRejected) {
    return;
  }
  const std::string_view inviter_name = packet.DecodeStr();
  std::ignore = packet.DecodeStr();
  if (!packet.failed()) {
    guilds->RejectInvite(client.character_id(), std::string(inviter_name));
  }
}

// CUIGuildContentRank::OnCreate 0xFDEF50, empty
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildContentRankRequest) {
  GuildService* guilds = GuildOf(server);
  if (guilds != nullptr && packet.remaining() == 0) {
    guilds->LoadContentRank(client.character_id());
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildBBSRequest) {
  GuildService* guilds = GuildOf(server);
  world::guild::GuildBbsRequest request;
  if (guilds == nullptr || !request.Decode(packet)) {
    return;
  }
  guilds->BbsRequest(client.character_id(), std::move(request));
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildJoinRequest) {
  GuildService* guilds = GuildOf(server);
  const uint32_t guild_id = packet.Decode4();
  if (guilds != nullptr && !packet.failed()) {
    guilds->JoinRequest(client.character_id(), guild_id);
  }
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildJoinCancelRequest) {
  if (GuildService* guilds = GuildOf(server)) {
    guilds->CancelJoinRequest(client.character_id());
  }
}

namespace {

void AnswerJoinRequests(ChannelServer& server, const user::User& client,
                        net::InPacket& packet, const bool accepted) {
  GuildService* guilds = GuildOf(server);
  const uint8_t count = packet.Decode1();
  if (guilds == nullptr || packet.failed() ||
      packet.remaining() != size_t{count} * sizeof(uint32_t)) {
    return;
  }
  std::vector<uint32_t> ids;
  ids.reserve(count);
  for (uint8_t i = 0; i < count; ++i) {
    ids.push_back(packet.Decode4());
  }
  guilds->AnswerJoinRequests(client.character_id(), std::move(ids), accepted);
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildJoinAccept) {
  AnswerJoinRequests(server, client, packet, true);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kGuildJoinReject) {
  AnswerJoinRequests(server, client, packet, false);
}

}  // namespace lonems::server
