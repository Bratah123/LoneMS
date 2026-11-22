#ifndef LONEMS_USER_SOCIAL_USER_GUILD_H_
#define LONEMS_USER_SOCIAL_USER_GUILD_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "user/user.h"
#include "world/alliance/alliance.h"
#include "world/guild/guild.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserGuild {
 public:
  explicit UserGuild(User& user);
  UserGuild(const UserGuild&) = delete;
  UserGuild& operator=(const UserGuild&) = delete;
  UserGuild(UserGuild&&) = delete;
  UserGuild& operator=(UserGuild&&) = delete;
  ~UserGuild() = default;
  [[nodiscard]] std::chrono::steady_clock::time_point&
  last_tower_rank_request() {
    return last_tower_rank_request_;
  }
  // The GuildService's view of this user's guild, guild id 0 for none
  [[nodiscard]] const world::guild::GuildMembership& guild_membership() const {
    return guild_membership_;
  }
  void set_guild_membership(const world::guild::GuildMembership& membership) {
    guild_membership_ = membership;
  }
  // LP 105 InputGuildName: the client's name input for a new guild
  void OpenGuildNameInput();
  // LP 105 InputMark: the client's guild mark dialog
  void OpenGuildMarkInput();
  // False when the user is not the guild's master or not on a channel
  [[nodiscard]] bool DisbandGuild() const;
  // Each pays its fee and asks the guild service, which answers with LP 106
  [[nodiscard]] world::alliance::AllianceRefusal CheckAllianceCreate(
      uint32_t* partner_id) const;
  [[nodiscard]] world::alliance::AllianceRefusal CreateAlliance(
      std::string_view name);
  [[nodiscard]] world::alliance::AllianceRefusal CheckAllianceCapacityRaise()
      const;
  [[nodiscard]] world::alliance::AllianceRefusal IncreaseAllianceCapacity();
  [[nodiscard]] world::alliance::AllianceRefusal ChangeAllianceName(
      std::string_view name) const;
  // The master or a sub master
  [[nodiscard]] world::alliance::AllianceRefusal SetAllianceNotice(
      std::string_view notice) const;
  [[nodiscard]] world::alliance::AllianceRefusal DisbandAlliance() const;
  // Heracle's guild requests. The capacity raise pays its fee here
  [[nodiscard]] world::guild::GuildRefusal CheckGuildCapacityRaise() const;
  [[nodiscard]] world::guild::GuildRefusal IncreaseGuildCapacity();
  [[nodiscard]] world::guild::GuildRefusal ChangeGuildName(
      std::string_view name) const;
  // Case 106, the ranking dialog. False when not on a channel
  [[nodiscard]] bool ShowGuildRanking() const;
  [[nodiscard]] bool ShowDojangRanking() const;
  // Pays a pending_money debt once. False when it would pass the meso cap
  [[nodiscard]] bool ClaimPendingMoney(uint64_t request_id, int64_t money);
  // EXP gained since the last report, the guild's commitment source
  [[nodiscard]] int64_t TakeGuildCommitment() {
    return std::exchange(pending_guild_commitment_, 0);
  }

  [[nodiscard]] world::guild::GuildMembership& mutable_guild_membership() {
    return guild_membership_;
  }
  [[nodiscard]] const int64_t& last_guild_commitment_report() const {
    return last_guild_commitment_report_;
  }
  [[nodiscard]] int64_t& mutable_last_guild_commitment_report() {
    return last_guild_commitment_report_;
  }
  [[nodiscard]] const int64_t& pending_guild_commitment() const {
    return pending_guild_commitment_;
  }
  [[nodiscard]] int64_t& mutable_pending_guild_commitment() {
    return pending_guild_commitment_;
  }

 private:
  User& user_;
  std::chrono::steady_clock::time_point last_tower_rank_request_;
  world::guild::GuildMembership guild_membership_;
  int64_t pending_guild_commitment_ = 0;
  int64_t last_guild_commitment_report_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_SOCIAL_USER_GUILD_H_
