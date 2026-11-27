#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/combat/active_skill_consume.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/job/job_event.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/party_skill_summon_packet.h"
#include "server/channel/channel_server.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/field_info.h"
#include "wz/string_info.h"

namespace lonems::server {

namespace {

using net::packets::wvs_context::PartySkillSummonFail;
using net::packets::wvs_context::PartySkillSummonRequestType;

// 112111011's SkillValues on an invited member: who asked, and until when
constexpr size_t kRegroupInviteRequesterValue = 0;
constexpr size_t kRegroupInviteExpiresValue = 1;
// SendPartySkillSummonRequest 0x1544490: CField+860 0x40 / 0x2 -> 11906
constexpr uint32_t kRegroupFieldLimit = 0x40 | 0x2;
// CField::IsEventMap 0x78E280: id / 100000000 in 5..8 is never an event map
constexpr int32_t kRegroupEventMapContinentDivisor = 100'000'000;
constexpr int32_t kRegroupEventMapFirstFreeContinent = 5;
constexpr int32_t kRegroupEventMapLastFreeContinent = 8;
// CField::IsEventMap 0x78E280: (id / 1000000) % 100 == 9 is an event map
constexpr int32_t kRegroupEventMapAreaDivisor = 1'000'000;
constexpr int32_t kRegroupEventMapAreaModulus = 100;
constexpr int32_t kRegroupEventMapArea = 9;
// Its text: party members above Lv. 9
constexpr int32_t kRegroupMinMemberLevel = 10;

// CField::IsEventMap 0x78E280 with a2 0, as 0x1544490 calls it
[[nodiscard]] bool IsRegroupEventMap(const int32_t field_id) {
  const int32_t continent = field_id / kRegroupEventMapContinentDivisor;
  if (continent >= kRegroupEventMapFirstFreeContinent &&
      continent <= kRegroupEventMapLastFreeContinent) {
    return false;
  }
  return (field_id / kRegroupEventMapAreaDivisor) %
             kRegroupEventMapAreaModulus ==
         kRegroupEventMapArea;
}

// The caster's 0x1544490 field test, also asked of every member's field
[[nodiscard]] bool IsRegroupField(const game::field::Field* field) {
  if (field == nullptr || field->instance() != nullptr) {
    return false;
  }
  const auto limit =
      static_cast<uint32_t>(field->field_template().field_limit());
  return (limit & kRegroupFieldLimit) == 0 &&
         !IsRegroupEventMap(field->field_id());
}

[[nodiscard]] bool IsRegroupReady(const user::User& user) {
  return user.state() == user::UserState::kInField &&
         IsRegroupField(user.field()) && !user.dead();
}

void SendRegroupFail(const user::User& user,
                     const PartySkillSummonFail reason) {
  user.socket().SendPacket(
      net::packets::wvs_context::PartySkillSummonResultFail(reason));
}

// Sends LP 348 type 2 to every member who can answer, returns how many
size_t InviteRegroupMembers(const ChannelServer& server,
                            const user::User& caster, const int64_t now_ms) {
  const world::party::PartyMembers& party = caster.party().party_members();
  const int32_t regroup =
      game::skill::SkillIdValue(game::skill::SkillId::kBeastTamer3Regroup);
  const std::string_view name =
      caster.character_data().character_stat().character_name;
  const std::string_view field_name =
      wz::StringInfo::Get().GetMapName(caster.field()->field_id());
  const int64_t expires = now_ms + game::constants::kRegroupInviteLife.count();
  size_t invited = 0;
  for (const uint32_t member_id : party.character_ids) {
    if (invited >= game::constants::kMaxRegroupInvites) {
      break;
    }
    if (member_id == 0 || member_id == caster.character_id()) {
      continue;
    }
    user::User* member = server.FindUser(member_id);
    if (member == nullptr || !IsRegroupReady(*member) ||
        member->character_data().character_stat().level <
            kRegroupMinMemberLevel ||
        member->party().party_members().party_id != party.party_id ||
        !member->party().party_members().FindSlot(caster.character_id())) {
      continue;
    }
    if (!member->skills().SetSkillValue(regroup, kRegroupInviteRequesterValue,
                                        caster.character_id()) ||
        !member->skills().SetSkillValue(regroup, kRegroupInviteExpiresValue,
                                        expires)) {
      continue;
    }
    member->socket().SendPacket(
        net::packets::wvs_context::PartySkillSummonResultInvite(
            caster.character_id(), name, field_name));
    ++invited;
  }
  return invited;
}

// CUserLocal::SendPartySkillSummonRequest 0x1544490: u32 skill id
void OnRegroupRequest(const ChannelServer& server, user::User& user,
                      net::InPacket& packet) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[BeastTamer] {} CP 625 request malformed",
                  user.character_id());
    return;
  }
  const int32_t regroup =
      game::skill::SkillIdValue(game::skill::SkillId::kBeastTamer3Regroup);
  const game::stat::LearnedSkill learned =
      user.skills().GetLearnedSkill(regroup);
  if (skill_id != regroup || !learned.learned()) {
    util::LogWarn("[BeastTamer] {} CP 625 for skill {} not learned",
                  user.character_id(), skill_id);
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  std::optional<std::string_view> refusal =
      game::job::CheckJobSkillGates(user, regroup);
  if (!refusal && user.party().party_members().party_id == 0) {
    refusal = std::string_view("no party");
  }
  if (!refusal && !IsRegroupReady(user)) {
    refusal = std::string_view("the field forbids it");
  }
  if (!refusal && user.skills().IsSkillCoolingDown(regroup, now)) {
    refusal = std::string_view("cooling down");
  }
  game::combat::ActiveSkillConsume consume;
  if (!refusal) {
    game::combat::ConsumeContext context;
    context.now = now;
    consume = game::combat::CheckConsumeForActiveSkill(
        user.character_data(), user.stat().basic_stat(),
        user.stat().secondary_stat(), user.buffs().temporary_stats(),
        user.stat().passive_skill_data(), regroup, learned.level, context);
    if (consume.result != game::combat::ConsumeResult::kOk) {
      refusal = std::string_view("the cost cannot be paid");
    }
  }
  if (refusal) {
    util::LogInfo("[BeastTamer] {} Regroup refused: {}", user.character_id(),
                  *refusal);
    SendRegroupFail(user, PartySkillSummonFail::kCannotSummonHere);
    return;
  }
  if (InviteRegroupMembers(server, user, util::SteadyMillis(now)) == 0) {
    SendRegroupFail(user, PartySkillSummonFail::kMembersCannotRespond);
    return;
  }
  user.stat().IncMp(-consume.mp);
  std::ignore =
      user.skills().TakeSkillCooltime(*learned.entry, learned.level, now);
}

// CWvsContext::OnPartySkillSummonResult 0x1713F50: u32 id, str, u8 accepted
void OnRegroupAnswer(ChannelServer& server, user::User& member,
                     net::InPacket& packet) {
  const uint32_t requester_id = packet.Decode4();
  std::ignore = packet.DecodeStr();
  const bool accepted = packet.Decode1() != 0;
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[BeastTamer] {} CP 625 answer malformed",
                  member.character_id());
    return;
  }
  const int32_t regroup =
      game::skill::SkillIdValue(game::skill::SkillId::kBeastTamer3Regroup);
  const int64_t invited_by =
      member.skills().skill_values().Get(regroup, kRegroupInviteRequesterValue);
  const int64_t expires =
      member.skills().skill_values().Get(regroup, kRegroupInviteExpiresValue);
  if (!member.skills().skill_values().Has(regroup) ||
      invited_by != int64_t{requester_id}) {
    util::LogWarn("[BeastTamer] {} CP 625 answer to no invite from {}",
                  member.character_id(), requester_id);
    return;
  }
  member.skills().ClearSkillValues(regroup);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  if (!accepted) {
    return;
  }
  const user::User* requester = server.FindUser(requester_id);
  if (util::SteadyMillis(now) > expires || requester == nullptr ||
      !IsRegroupReady(*requester) || !IsRegroupReady(member) ||
      requester->party().party_members().party_id == 0 ||
      requester->party().party_members().party_id !=
          member.party().party_members().party_id) {
    SendRegroupFail(member, PartySkillSummonFail::kRequesterUnavailable);
    return;
  }
  if (server.field_manager().TransferUser(
          member,
          game::field::TransferTarget{
              .field_id = requester->field()->field_id(),
              .instance = game::field::kSharedInstance,
              .portal = 0,
              .spawn_position =
                  game::field::FieldPoint{.x = requester->position().x,
                                          .y = requester->position().y},
              .revive = false,
              .white_fade_in_out = false,
              .overlap_screen = false},
          game::field::FieldClock::now())) {
    member.skills().ShowSkillMoveEffect(regroup);
  }
}

}  // namespace

LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kPartySkillSummonRequest) {
  const uint8_t type = packet.Decode1();
  if (type == std::to_underlying(PartySkillSummonRequestType::kRequest)) {
    OnRegroupRequest(server, client, packet);
  } else if (type == std::to_underlying(PartySkillSummonRequestType::kAnswer)) {
    OnRegroupAnswer(server, client, packet);
  } else {
    util::LogWarn("[BeastTamer] {} CP 625 type {} unknown",
                  client.character_id(), type);
  }
}

}  // namespace lonems::server
