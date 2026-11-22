#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/field/field.h"
#include "game/job/job.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/party_packet.h"
#include "server/cash_shop/cash_shop_server.h"
#include "server/channel/channel_server.h"
#include "server/login/login_server.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/log.h"
#include "world/party/party.h"
#include "world/party/party_service.h"

namespace lonems::server {

namespace {

namespace packets = net::packets::wvs_context;

// CP 322 nType, from the senders listed in each line
enum class PartyRequestType : uint8_t {
  // CField::SendCreateNewPartyMsg 0x7AC090: u8 appliable, str name
  kCreateNewParty = 1,
  // CField::SendWithdrawPartyMsg 0x7AC2D0: u8
  kWithdrawParty = 2,
  // CField::SendJoinPartyMsg 0x7AC4B0: str name
  kInviteParty = 4,
  // CField::SendJoinIntrusionMsg 0x7AC730: str name
  kInviteIntrusion = 5,
  // CField::SendKickPartyMsg 0x7ACCC0: u32 character id
  kKickParty = 6,
  // CField::SendChangePartyBossMsg 0x7ACEB0: u32 character id
  kChangePartyBoss = 7,
  // TabPartySearch::SendPartyApply 0x114D0A0: u32 party id
  kApplyParty = 8,
  // CField::SendPartySettingMsg 0x79C9E0: u8 appliable, str name
  kPartySetting = 13,
  kLoadStarPlanetPoint = 14,
};

// The client's own rule before it sends a create (is_beginner_job)
constexpr int32_t kBeginnerPartyLevel = 10;

bool IsPartyBeginner(const user::User& user) {
  const game::character::CharacterStat& stat =
      user.character_data().character_stat();
  return game::job::IsBeginnerJob(stat.job) &&
         stat.job != game::job::JobId(game::job::Job::kNorpgShiningStar) &&
         stat.level < kBeginnerPartyLevel;
}

// CPartyList::Update 0x12BA6E0 resends CP 701 every 10 s, and the search tab
// and CUIPartyInvitation::OnCreate send on a click. 1 s apart
constexpr std::chrono::seconds kPartySearchInterval{1};

bool TakePartySearch(user::User& user, const bool members) {
  const auto now = std::chrono::steady_clock::now();
  std::chrono::steady_clock::time_point& last =
      user.party().last_party_search(members);
  if (now - last < kPartySearchInterval) {
    return false;
  }
  last = now;
  return true;
}

bool IsValidPartyName(const std::string_view name) {
  return name.size() <= world::party::kMaxPartyNameLength;
}

}  // namespace

// CWvsContext::SendPartyInvitableSet 0x1723C30 sends bGameOpt_Party
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPartyInvitableSet) {
  const uint8_t invitable = packet.Decode1();
  if (packet.failed()) {
    return;
  }
  client.party().set_party_invitable(invitable != 0);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPartyRequest) {
  const auto type = static_cast<PartyRequestType>(packet.Decode1());
  world::party::PartyService& parties = server.party_service();
  const uint32_t character_id = client.character_id();
  switch (type) {
    case PartyRequestType::kCreateNewParty:
    case PartyRequestType::kPartySetting: {
      const bool appliable = packet.Decode1() != 0;
      const std::string_view name = packet.DecodeStr();
      if (packet.failed() || !IsValidPartyName(name)) {
        return;
      }
      if (type == PartyRequestType::kPartySetting) {
        parties.ChangeSetting(character_id, appliable, std::string(name));
        return;
      }
      if (IsPartyBeginner(client)) {
        client.socket().SendPacket(packets::PartyResultMessage(
            packets::PartyResultType::kCreateNewPartyBeginner));
        return;
      }
      parties.CreateParty(character_id, appliable, std::string(name));
      return;
    }
    case PartyRequestType::kWithdrawParty:
      parties.Withdraw(character_id);
      return;
    case PartyRequestType::kInviteParty: {
      const std::string_view name = packet.DecodeStr();
      if (packet.failed() || name.empty() ||
          name.size() >= world::party::kPartyMemberNameSize) {
        return;
      }
      parties.Invite(character_id, std::string(name));
      return;
    }
    case PartyRequestType::kKickParty:
    case PartyRequestType::kChangePartyBoss:
    case PartyRequestType::kApplyParty: {
      const uint32_t target = packet.Decode4();
      if (packet.failed()) {
        return;
      }
      if (type == PartyRequestType::kKickParty) {
        parties.Kick(character_id, target);
      } else if (type == PartyRequestType::kChangePartyBoss) {
        parties.ChangeBoss(character_id, target);
      } else {
        parties.Apply(character_id, target);
      }
      return;
    }
    case PartyRequestType::kInviteIntrusion:
    case PartyRequestType::kLoadStarPlanetPoint:
      break;
  }
  util::LogWarn("[{}] Party request {} from character {} is not handled.",
                server.name(), std::to_underlying(type), character_id);
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPartyResult) {
  const auto answer = static_cast<world::party::PartyAnswer>(packet.Decode1());
  const uint32_t key = packet.Decode4();
  if (packet.failed()) {
    return;
  }
  world::party::PartyService& parties = server.party_service();
  switch (answer) {
    case world::party::PartyAnswer::kInviteShown:
    case world::party::PartyAnswer::kInviteBlocked:
    case world::party::PartyAnswer::kInviteWindowOpen:
    case world::party::PartyAnswer::kInviteDialogOpen:
    case world::party::PartyAnswer::kInviteDeclined:
    case world::party::PartyAnswer::kInviteAccepted:
      parties.AnswerInvite(client.character_id(), answer, key);
      return;
    case world::party::PartyAnswer::kApplyShown:
    case world::party::PartyAnswer::kApplyBlocked:
    case world::party::PartyAnswer::kApplyWindowOpen:
    case world::party::PartyAnswer::kApplyDialogOpen:
    case world::party::PartyAnswer::kApplyDeclined:
    case world::party::PartyAnswer::kApplyAccepted:
      parties.AnswerApply(client.character_id(), answer, key);
      return;
    default:
      break;
  }
  util::LogWarn("[{}] Party answer {} from character {} is not handled.",
                server.name(), std::to_underlying(answer),
                client.character_id());
}

// The invite tab lists users in the field who accept invites
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kPartyMemberCandidateRequest) {
  const game::field::Field* field = client.field();
  if (field == nullptr || !TakePartySearch(client, true)) {
    return;
  }
  std::vector<world::party::PartyCharacter> candidates;
  for (const user::User* other : field->user_pool().users()) {
    if (other != &client && other->party().party_invitable()) {
      candidates.push_back(server.MakePartyCharacter(*other));
    }
  }
  server.party_service().SearchMembers(client.character_id(),
                                       std::move(candidates));
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPartyCandidateRequest) {
  if (!TakePartySearch(client, false)) {
    return;
  }
  server.party_service().SearchParties(client.character_id());
}

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kCancelInvitePartyMatch) {}

LONEMS_PACKET_HANDLER(CashShopServer, opcode::Client::kCancelInvitePartyMatch) {
}

// CWvsContext::SendCancelPartyWanted 0x1723630 also runs at the login screen
LONEMS_PACKET_HANDLER(LoginServer, opcode::Client::kCancelInvitePartyMatch) {}

}  // namespace lonems::server
