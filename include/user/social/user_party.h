#ifndef LONEMS_USER_SOCIAL_USER_PARTY_H_
#define LONEMS_USER_SOCIAL_USER_PARTY_H_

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
#include "world/party/party.h"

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

class UserParty {
 public:
  explicit UserParty(User& user);
  UserParty(const UserParty&) = delete;
  UserParty& operator=(const UserParty&) = delete;
  UserParty(UserParty&&) = delete;
  UserParty& operator=(UserParty&&) = delete;
  ~UserParty() = default;
  // CP 700 member search and CP 701 party search, for the server cooldown
  [[nodiscard]] std::chrono::steady_clock::time_point& last_party_search(
      const bool members) {
    return members ? last_party_member_search_ : last_party_search_;
  }

  [[nodiscard]] bool party_invitable() const { return party_invitable_; }
  void set_party_invitable(const bool invitable) {
    party_invitable_ = invitable;
  }
  // The PartyService's slots, sent after every membership change
  [[nodiscard]] const world::party::PartyMembers& party_members() const {
    return party_members_;
  }
  // Moves the door data between LP 107 and the party when the party changes
  void set_party_members(const world::party::PartyMembers& members);
  // Party members in this field redraw this user's HP bar
  void SendPartyHP() const;

  [[nodiscard]] world::party::PartyMembers& mutable_party_members() {
    return party_members_;
  }

 private:
  User& user_;
  std::chrono::steady_clock::time_point last_party_member_search_;
  std::chrono::steady_clock::time_point last_party_search_;
  // CConfig m_option.bGameOpt_Party, reported by CP 324 after SetField
  bool party_invitable_ = false;
  world::party::PartyMembers party_members_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_SOCIAL_USER_PARTY_H_
