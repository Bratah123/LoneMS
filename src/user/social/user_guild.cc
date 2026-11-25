#include "user/social/user_guild.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <string>
#include <string_view>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/social/guild_constants.h"
#include "game/field/field.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/guild_packet.h"
#include "user/character_save.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "user/world_notifier.h"
#include "util/ascii.h"

namespace lonems::user {

void UserGuild::OpenGuildNameInput() {
  user_.socket().SendPacket(net::packets::wvs_context::GuildResultMessage(
      net::packets::wvs_context::GuildResultType::kInputGuildName));
}

bool UserGuild::DisbandGuild() const {
  if (user_.world_notifier() == nullptr ||
      guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return false;
  }
  user_.world_notifier()->OnGuildDisbandRequested(user_);
  return true;
}

void UserGuild::OpenGuildMarkInput() {
  user_.socket().SendPacket(net::packets::wvs_context::GuildResultMessage(
      net::packets::wvs_context::GuildResultType::kInputMark));
}

namespace {

using world::alliance::AllianceRefusal;

// The fee is in the snapshot, so it is saved with what it paid for
std::shared_ptr<CharacterSnapshot> MakePaidSnapshot(User& user) {
  return std::make_shared<CharacterSnapshot>(
      user.save().SnapshotCharacterData(std::chrono::steady_clock::now()));
}

bool IsAllianceMaster(const world::guild::GuildMembership& membership) {
  return membership.alliance_id != 0 &&
         membership.alliance_grade == world::guild::AllianceGrade::kMaster;
}

}  // namespace

AllianceRefusal UserGuild::CheckAllianceCreate(uint32_t* partner_id) const {
  if (user_.world_notifier() == nullptr || user_.field() == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return AllianceRefusal::kNotGuildMaster;
  }
  if (guild_membership_.alliance_id != 0) {
    return AllianceRefusal::kInAlliance;
  }
  const auto& members = user_.party().party_members().character_ids;
  const auto is_set = [](const uint32_t id) { return id != 0; };
  if (user_.party().party_members().party_id == 0 ||
      std::ranges::count_if(members, is_set) != 2) {
    return AllianceRefusal::kNeedPartner;
  }
  const auto* const other =
      std::ranges::find_if(members, [this](const uint32_t id) {
        return id != 0 && id != user_.character_id();
      });
  const User* partner = other != members.end()
                            ? user_.field()->user_pool().Find(*other)
                            : nullptr;
  if (partner == nullptr ||
      partner->guild().guild_membership().grade !=
          world::guild::GuildGrade::kMaster ||
      partner->guild().guild_membership().guild_id ==
          guild_membership_.guild_id) {
    return AllianceRefusal::kNeedPartner;
  }
  if (partner->guild().guild_membership().alliance_id != 0) {
    return AllianceRefusal::kPartnerInAlliance;
  }
  if (user_.character_data().character_stat().money <
      game::constants::kAllianceCreateMoney) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  if (partner_id != nullptr) {
    *partner_id = partner->character_id();
  }
  return AllianceRefusal::kNone;
}

AllianceRefusal UserGuild::CreateAlliance(const std::string_view name) {
  uint32_t partner_id = 0;
  if (const AllianceRefusal refusal = CheckAllianceCreate(&partner_id);
      refusal != AllianceRefusal::kNone) {
    return refusal;
  }
  if (!world::alliance::IsValidAllianceName(name)) {
    return AllianceRefusal::kInvalidName;
  }
  if (!user_.inventory().IncMoney(
          -int64_t{game::constants::kAllianceCreateMoney}, false)) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  user_.world_notifier()->OnAllianceCreateRequested(
      user_, partner_id, std::string(name), MakePaidSnapshot(user_));
  return AllianceRefusal::kNone;
}

AllianceRefusal UserGuild::CheckAllianceCapacityRaise() const {
  if (user_.world_notifier() == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (!IsAllianceMaster(guild_membership_)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  if (guild_membership_.alliance_max_member_num >=
      game::constants::kAllianceMaxMembers) {
    return AllianceRefusal::kAllianceFull;
  }
  if (user_.character_data().character_stat().money <
      game::constants::kAllianceIncreaseMaxMembersMoney) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  return AllianceRefusal::kNone;
}

AllianceRefusal UserGuild::IncreaseAllianceCapacity() {
  if (const AllianceRefusal refusal = CheckAllianceCapacityRaise();
      refusal != AllianceRefusal::kNone) {
    return refusal;
  }
  if (!user_.inventory().IncMoney(
          -int64_t{game::constants::kAllianceIncreaseMaxMembersMoney}, false)) {
    return AllianceRefusal::kNotEnoughMoney;
  }
  user_.world_notifier()->OnAllianceCapacityRequested(user_,
                                                      MakePaidSnapshot(user_));
  return AllianceRefusal::kNone;
}

AllianceRefusal UserGuild::ChangeAllianceName(
    const std::string_view name) const {
  if (user_.world_notifier() == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (!IsAllianceMaster(guild_membership_)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  if (!world::alliance::IsValidAllianceName(name)) {
    return AllianceRefusal::kInvalidName;
  }
  user_.world_notifier()->OnAllianceNameChangeRequested(user_,
                                                        std::string(name));
  return AllianceRefusal::kNone;
}

AllianceRefusal UserGuild::SetAllianceNotice(
    const std::string_view notice) const {
  if (user_.world_notifier() == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  const world::guild::AllianceGrade grade = guild_membership_.alliance_grade;
  if (guild_membership_.alliance_id == 0 ||
      (grade != world::guild::AllianceGrade::kMaster &&
       grade != world::guild::AllianceGrade::kSubMaster)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  if (!util::IsPrintableAscii(notice,
                              game::constants::kAllianceNoticeMaxLength)) {
    return AllianceRefusal::kInvalidName;
  }
  user_.world_notifier()->OnAllianceNoticeRequested(user_, std::string(notice));
  return AllianceRefusal::kNone;
}

world::guild::GuildRefusal UserGuild::CheckGuildCapacityRaise() const {
  using world::guild::GuildRefusal;
  if (user_.world_notifier() == nullptr) {
    return GuildRefusal::kUnavailable;
  }
  if (guild_membership_.guild_id == 0 ||
      guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return GuildRefusal::kNotGuildMaster;
  }
  if (guild_membership_.max_member_num + game::constants::kGuildMaxMembersStep >
      game::constants::kGuildMaxMembers) {
    return GuildRefusal::kGuildFull;
  }
  if (user_.character_data().character_stat().money <
      game::constants::kGuildIncreaseMaxMembersMoney) {
    return GuildRefusal::kNotEnoughMoney;
  }
  return GuildRefusal::kNone;
}

world::guild::GuildRefusal UserGuild::IncreaseGuildCapacity() {
  using world::guild::GuildRefusal;
  if (const GuildRefusal refusal = CheckGuildCapacityRaise();
      refusal != GuildRefusal::kNone) {
    return refusal;
  }
  if (!user_.inventory().IncMoney(
          -int64_t{game::constants::kGuildIncreaseMaxMembersMoney}, false)) {
    return GuildRefusal::kNotEnoughMoney;
  }
  user_.world_notifier()->OnGuildCapacityRequested(user_,
                                                   MakePaidSnapshot(user_));
  return GuildRefusal::kNone;
}

world::guild::GuildRefusal UserGuild::ChangeGuildName(
    const std::string_view name) const {
  using world::guild::GuildRefusal;
  if (user_.world_notifier() == nullptr) {
    return GuildRefusal::kUnavailable;
  }
  if (guild_membership_.guild_id == 0 ||
      guild_membership_.grade != world::guild::GuildGrade::kMaster) {
    return GuildRefusal::kNotGuildMaster;
  }
  if (!world::guild::IsValidGuildName(name)) {
    return GuildRefusal::kInvalidName;
  }
  user_.world_notifier()->OnGuildNameChangeRequested(user_, std::string(name));
  return GuildRefusal::kNone;
}

bool UserGuild::ShowGuildRanking() const {
  if (user_.world_notifier() == nullptr) {
    return false;
  }
  user_.world_notifier()->OnGuildRankingRequested(user_);
  return true;
}

bool UserGuild::ShowDojangRanking() const {
  if (user_.world_notifier() == nullptr) {
    return false;
  }
  user_.world_notifier()->OnDojangRankingRequested(user_);
  return true;
}

bool UserGuild::ClaimPendingMoney(const uint64_t request_id,
                                  const int64_t money) {
  const int64_t held = user_.character_data().character_stat().money;
  if (money <= 0 || money > game::constants::kMaxMoney - held ||
      !user_.mutable_character_data().AddPendingMoneyClaim(request_id)) {
    return false;
  }
  return user_.inventory().IncMoney(money, false);
}

AllianceRefusal UserGuild::DisbandAlliance() const {
  if (user_.world_notifier() == nullptr) {
    return AllianceRefusal::kUnavailable;
  }
  if (!IsAllianceMaster(guild_membership_)) {
    return AllianceRefusal::kNotAllianceMaster;
  }
  user_.world_notifier()->OnAllianceDestroyRequested(user_);
  return AllianceRefusal::kNone;
}

UserGuild::UserGuild(User& user) : user_(user) {}

}  // namespace lonems::user
