#ifndef LONEMS_USER_WORLD_NOTIFIER_H_
#define LONEMS_USER_WORLD_NOTIFIER_H_

#include <cstdint>
#include <memory>
#include <string>

#include "game/anti_macro/anti_macro.h"
#include "game/field/field_state.h"
#include "game/field/pool/town_portal_pool.h"
#include "world/party/party.h"

namespace lonems::game::alba {
class AlbaRewardTable;
}  // namespace lonems::game::alba

namespace lonems::world::tower_rank {
enum class TowerWorldFirst : uint8_t;
}  // namespace lonems::world::tower_rank

namespace lonems::server {
class SquadRegistry;
class StarPlanetWorldEvents;
}  // namespace lonems::server

namespace lonems::user {

class User;
struct CharacterSnapshot;

// What a User reports to the world services (party, guild) of its channel
class WorldNotifier {
 public:
  WorldNotifier() = default;
  WorldNotifier(const WorldNotifier&) = delete;
  WorldNotifier& operator=(const WorldNotifier&) = delete;
  WorldNotifier(WorldNotifier&&) = delete;
  WorldNotifier& operator=(WorldNotifier&&) = delete;
  virtual ~WorldNotifier() = default;

  virtual void OnLevelOrJobChanged(const User& user) = 0;
  // EXP the user gained since the last report, with the user's id
  virtual void OnExpGained(const User& user, int64_t exp) = 0;
  // The client has no disband request, so a script asks for it
  virtual void OnGuildDisbandRequested(const User& user) = 0;
  // Heracle. The capacity fee is in snapshot, refunded when it is not used
  virtual void OnGuildCapacityRequested(
      const User& user, std::shared_ptr<CharacterSnapshot> snapshot) = 0;
  virtual void OnGuildNameChangeRequested(const User& user,
                                          std::string name) = 0;
  virtual void OnGuildRankingRequested(const User& user) = 0;
  virtual void OnDojangRankingRequested(const User&) {}
  virtual void OnDojangClear(const User&, uint32_t, int64_t) {}
  virtual void OnDojangWeekReset() {}
  virtual void OnTowerRunReported(const User&, int32_t, uint32_t) {}
  virtual void OnTowerRankRequested(const User&) {}
  virtual void OnTowerWorldFirst(const User&,
                                 world::tower_rank::TowerWorldFirst) {}
  virtual void OnTowerRankReset() {}
  // The Star Planet record changed: the board takes its absolute values
  virtual void OnStarPlanetRecordChanged(const User&) {}
  // The user entered or left the Star Planet fields
  virtual void OnStarPlanetPresenceChanged(const User&) {}
  // A game NPC opens the matching window. False when it was not opened
  virtual bool OnStarPlanetMatchingRequested(User&, int32_t) { return false; }
  // The channel's world events, for the event NPC scripts
  virtual server::StarPlanetWorldEvents* FindStarPlanetWorldEvents() {
    return nullptr;
  }
  virtual server::SquadRegistry* FindSquadRegistry() { return nullptr; }
  [[nodiscard]] virtual const game::alba::AlbaRewardTable* FindAlbaRewardTable()
      const {
    return nullptr;
  }
  // The alliance NPC. A fee is in snapshot, refunded when it is not used
  virtual void OnAllianceCreateRequested(
      const User& user, uint32_t partner_id, std::string name,
      std::shared_ptr<CharacterSnapshot> snapshot) = 0;
  virtual void OnAllianceCapacityRequested(
      const User& user, std::shared_ptr<CharacterSnapshot> snapshot) = 0;
  virtual void OnAllianceNameChangeRequested(const User& user,
                                             std::string name) = 0;
  virtual void OnAllianceNoticeRequested(const User& user,
                                         std::string notice) = 0;
  virtual void OnAllianceDestroyRequested(const User& user) = 0;
  // The party door data of the user, sent on by PartyService::SetTownPortal
  virtual void OnTownPortalChanged(
      [[maybe_unused]] const User& user,
      [[maybe_unused]] const world::party::TownPortal& portal) {}
  // The user's door in a field other than the user's own leaves it
  virtual void OnTownPortalRemoved(
      [[maybe_unused]] const User& user,
      [[maybe_unused]] const game::field::FieldKey& field,
      [[maybe_unused]] game::field::TownPortalRemoveType remove) {}
  // A Lie Detector test someone started ended, for that requester's chat
  virtual void OnAntiMacroEnded(
      [[maybe_unused]] const User& user, [[maybe_unused]] uint32_t requester_id,
      [[maybe_unused]] game::anti_macro::AntiMacroEnd end) {}
};

}  // namespace lonems::user

#endif  // LONEMS_USER_WORLD_NOTIFIER_H_
