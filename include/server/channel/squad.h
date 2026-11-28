#ifndef LONEMS_SERVER_CHANNEL_SQUAD_H_
#define LONEMS_SERVER_CHANNEL_SQUAD_H_

#include <asio/steady_timer.hpp>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "game/character/character_records.h"
#include "game/constants/instance/squad_constants.h"
#include "game/field/field_instance.h"
#include "game/field/field_state.h"
#include "util/fixed_string.h"
#include "util/fixed_vector.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::script {
struct SquadEvent;
}  // namespace lonems::script

namespace lonems::server {

class ChannelServer;

using SquadClock = std::chrono::steady_clock;

enum class SquadRefusal : uint8_t {
  kChannel,
  kBusy,
  kCooldown,
  kQuest,
  kItem,
  kMember,
  kNone,
  kFull,
  kClosed,
  kField,
  kLeader,
  kMembers,
  kExists,
};

// The word a script compares, "channel" for kChannel
[[nodiscard]] std::string_view SquadRefusalName(SquadRefusal refusal);
// In the lobby field itself, never an instanced copy of it
[[nodiscard]] bool InSquadLobby(const user::User& user,
                                const game::field::InstanceSquadConfig& config);

struct SquadMember {
  uint32_t character_id = 0;
  util::FixedString<game::character::kRecordNameLength> name;
};

struct SquadRegistering {
  SquadClock::time_point deadline;
};

struct SquadFighting {
  game::field::InstanceId instance = game::field::kSharedInstance;
};

using SquadPhase = std::variant<SquadRegistering, SquadFighting>;

struct Squad {
  std::string event;
  // The boss entry group's name, else the event name
  std::string title;
  game::field::InstanceSquadConfig config;
  // The leader is always the first member
  util::FixedVector<SquadMember, game::constants::kMaxSquadMembers> members;
  SquadPhase phase;

  [[nodiscard]] uint32_t leader_id() const;
  [[nodiscard]] bool registering() const {
    return std::holds_alternative<SquadRegistering>(phase);
  }
  [[nodiscard]] const SquadMember* FindMember(uint32_t character_id) const;
};

// Server-only. One channel's squads, one per event name, on its game context
class SquadRegistry {
 public:
  explicit SquadRegistry(ChannelServer& server);

  // Null when the event has no squad here. Prunes a squad whose run ended
  [[nodiscard]] const Squad* Find(std::string_view event);
  // The event's 1-based channel, nullopt when it runs on any channel
  [[nodiscard]] static std::optional<uint8_t> EventChannel(
      const script::SquadEvent& event);
  [[nodiscard]] bool OnEventChannel(const script::SquadEvent& event) const;
  // A squad of the event fights here, or another run of it is open
  [[nodiscard]] bool IsFighting(const script::SquadEvent& event);

  [[nodiscard]] std::optional<SquadRefusal> Create(
      const user::User& user, const script::SquadEvent& event);
  [[nodiscard]] std::optional<SquadRefusal> Join(
      const user::User& user, const script::SquadEvent& event);
  // The leader's leave disbands the squad
  void Leave(uint32_t character_id, std::string_view event);
  // Leader only, never the leader itself. False when nobody was removed
  [[nodiscard]] bool Remove(const user::User& leader, std::string_view event,
                            std::string_view name);
  [[nodiscard]] std::optional<SquadRefusal> CheckStart(
      const user::User& leader, const script::SquadEvent& event);

  // The start, after its checks: the member is told why and leaves the squad
  void Drop(std::string_view event, uint32_t character_id,
            std::string_view reason);
  // Members leaving the lobby now no longer leave the squad
  void MarkFighting(std::string_view event, game::field::InstanceId instance);
  void Disband(std::string_view event, std::string_view reason);

  // Before the user leaves the channel or enters the cash shop
  void OnUserLeave(uint32_t character_id);
  // After every field change: a registering member outside the lobby leaves
  void OnFieldChanged(const user::User& user);
  void Stop();

 private:
  [[nodiscard]] Squad* FindMutable(std::string_view event);
  [[nodiscard]] bool RunEnded(const Squad& squad) const;
  void RemoveMember(Squad& squad, uint32_t character_id,
                    std::string_view reason);
  void TellMembers(const Squad& squad, std::string_view text) const;
  void Tell(uint32_t character_id, std::string_view text) const;
  void Erase(const Squad& squad);
  void Tick();
  void ScheduleTick();

  ChannelServer& server_;
  asio::steady_timer timer_;
  bool ticking_ = false;
  bool stopped_ = false;
  std::vector<Squad> squads_;
};

}  // namespace lonems::server

#endif  // LONEMS_SERVER_CHANNEL_SQUAD_H_
