#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"
#include "world/alliance/alliance.h"
#include "world/alliance/alliance_service.h"
#include "world/guild/guild.h"
#include "world/guild/guild_service.h"

namespace lonems::server {

namespace {

using world::alliance::AllianceInviteAnswer;
using world::alliance::AllianceService;

// CP 356 nType, KMST AllianceReq_* (the senders are in each line)
enum class AllianceRequestType : uint8_t {
  // OnGuildResult 0x171B9B2 and OnAllianceResult 0x171EA1B: empty
  kLoad = 1,
  // CGuildContentUnion::OnButtonClicked 0xFCE8A4: empty
  kWithdraw = 2,
  // CGuildContentUnion::OnButtonClicked 0xFCE633: str guild name
  kInvite = 3,
  // CUIFadeYesNo::OnButtonClicked 0x735D30 at 0x73620E: u32 inviter, str guild
  kJoin = 4,
  // CGuildContentMemberMenu 0xFCC9AC: u32 guild, u32 own alliance
  kKick = 6,
  // CGuildContentMemberMenu 0xFCCAC1: u32 character
  kChangeMaster = 7,
  // CWndAllianceGrade 0x13E63D7, CGuildUnionConfigDlg::OnSaveGradeName: 5 x str
  kSetGradeName = 8,
  // CGuildContentMemberMenu 0xFCC6D5 / 0xFCC81A: u32, u8 raise, u32 guild
  kChangeGrade = 9,
};

// CP 356 9 raise: 1 raises the grade (grade - 1), 0 lowers it
constexpr uint8_t kAllianceGradeRaise = 1;

// The client caps a guild name at 12 and a grade name at 12
constexpr size_t kMaxAllianceRequestString = 12;

bool IsShortString(const std::string_view text) {
  return text.size() <= kMaxAllianceRequestString;
}

AllianceService* AlliancesOf(ChannelServer& server) {
  world::guild::GuildService* guilds = server.guild_service();
  return guilds != nullptr ? &guilds->alliances() : nullptr;
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAllianceRequest) {
  AllianceService* alliances = AlliancesOf(server);
  const auto type = static_cast<AllianceRequestType>(packet.Decode1());
  if (alliances == nullptr || packet.failed()) {
    return;
  }
  const uint32_t character_id = client.character_id();
  switch (type) {
    case AllianceRequestType::kLoad:
      if (packet.remaining() == 0) {
        alliances->Load(character_id);
      }
      return;
    case AllianceRequestType::kWithdraw:
      if (packet.remaining() == 0) {
        alliances->Withdraw(character_id);
      }
      return;
    case AllianceRequestType::kInvite: {
      const std::string_view name = packet.DecodeStr();
      if (!packet.failed() && packet.remaining() == 0 && IsShortString(name)) {
        alliances->Invite(character_id, std::string(name));
      }
      return;
    }
    case AllianceRequestType::kJoin: {
      const uint32_t inviter_id = packet.Decode4();
      const std::string_view guild_name = packet.DecodeStr();
      if (!packet.failed() && packet.remaining() == 0 &&
          IsShortString(guild_name) && inviter_id != character_id) {
        alliances->Join(character_id, inviter_id, std::string(guild_name));
      }
      return;
    }
    case AllianceRequestType::kKick: {
      const uint32_t guild_id = packet.Decode4();
      const uint32_t alliance_id = packet.Decode4();
      if (!packet.failed() && packet.remaining() == 0) {
        alliances->Kick(character_id, guild_id, alliance_id);
      }
      return;
    }
    case AllianceRequestType::kChangeMaster: {
      const uint32_t target_id = packet.Decode4();
      if (!packet.failed() && packet.remaining() == 0 &&
          target_id != character_id) {
        alliances->ChangeMaster(character_id, target_id);
      }
      return;
    }
    case AllianceRequestType::kSetGradeName: {
      std::array<std::string, world::alliance::kAllianceGradeCount> names;
      bool valid = true;
      for (std::string& name : names) {
        const std::string_view decoded = packet.DecodeStr();
        valid = valid && IsShortString(decoded);
        name = decoded;
      }
      if (!packet.failed() && packet.remaining() == 0 && valid) {
        alliances->SetGradeNames(character_id, std::move(names));
      }
      return;
    }
    case AllianceRequestType::kChangeGrade: {
      const uint32_t target_id = packet.Decode4();
      const uint8_t raise = packet.Decode1();
      const uint32_t guild_id = packet.Decode4();
      if (!packet.failed() && packet.remaining() == 0) {
        alliances->ChangeGrade(character_id, target_id,
                               raise == kAllianceGradeRaise, guild_id);
      }
      return;
    }
  }
  util::LogWarn("[Alliance] Character {} sent an unhandled CP 356 type {}.",
                character_id, static_cast<int>(type));
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kAllianceResult) {
  AllianceService* alliances = AlliancesOf(server);
  const auto code = static_cast<AllianceInviteAnswer>(packet.Decode1());
  const std::string_view inviter_name = packet.DecodeStr();
  const std::string_view guild_name = packet.DecodeStr();
  if (alliances == nullptr || packet.failed() || packet.remaining() != 0 ||
      inviter_name.size() >= world::guild::kGuildMemberNameSize ||
      !IsShortString(guild_name)) {
    return;
  }
  switch (code) {
    case AllianceInviteAnswer::kBlockedByOpt:
    case AllianceInviteAnswer::kAlreadyInvited:
    case AllianceInviteAnswer::kRejected:
      alliances->AnswerInvite(client.character_id(), code,
                              std::string(inviter_name));
      return;
  }
  util::LogWarn("[Alliance] Character {} sent CP 357 code {}.",
                client.character_id(), static_cast<int>(code));
}

}  // namespace lonems::server
