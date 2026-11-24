#ifndef LONEMS_GAME_MOB_ESCORT_H_
#define LONEMS_GAME_MOB_ESCORT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

using EscortClock = std::chrono::steady_clock;

// CMobTemplate::RegisterMob 0xB04E30 info/escort -> CMobTemplate+772
inline constexpr int32_t kEscortTemplateType = 1;
// The shortest time between two accepted escort nodes
inline constexpr std::chrono::milliseconds kEscortMinNodeMs{300};
// The most escort mobs one field walks at once
inline constexpr size_t kMaxFieldEscorts = 4;
// The most graph steps a random route search walks before it picks
inline constexpr size_t kMaxEscortRouteSearchSteps = 100'000;
// The LP 786 time of a line whose stop gives neither sayTic nor stopDuration
inline constexpr std::chrono::milliseconds kEscortSayFallbackTime{3'000};

// s_sMobAction 0x19CAE40 index 13 "attack1"
inline constexpr int32_t kEscortAttack1Act = 13;
// s_sMobAction 0x19CAE40 index 49 "say"
inline constexpr int32_t kEscortSayAct = 49;
// s_sMobAction 0x19CAE40 index 50 "eye"
inline constexpr int32_t kEscortEyeAct = 50;
// CMob::OnEscortStopSay 0xAE1D90 starts no action for act -1
inline constexpr int32_t kNoEscortSayAct = -1;
// CChatBalloon::MakeMobBalloon 0x5FAB40 -> UI/ChatBalloon.img/mob/0
inline constexpr int32_t kDefaultEscortChatBalloon = 0;

// CMob::IsAbleTargetEscortMob 0xAAB180 reads CMobTemplate+772
[[nodiscard]] bool IsEscortMob(const wz::MobTemplate& mob_template);
// The MOB_ACTION index LP 786 sends for a stopInfo act name
[[nodiscard]] int32_t EscortSayActOf(std::string_view act);

enum class EscortRouteChoice : uint8_t {
  // Fewest nodes. Between equal paths, the lower node keys
  kShortest,
  // Every simple path between the two nodes equally likely
  kRandom,
};

// What Field::StartEscort walks. An unset key is nodeInfo start or end
struct EscortStart {
  std::optional<int32_t> start_key;
  std::optional<int32_t> finish_key;
  EscortRouteChoice choice = EscortRouteChoice::kShortest;
};

// The nodes LP 784 sends, start node first. Points into the map's nodeInfo
class EscortRoute {
 public:
  // nullopt when no path of at most kMaxEscortNodes nodes joins the two
  [[nodiscard]] static std::optional<EscortRoute> Build(
      const wz::EscortNodeInfo& info, int32_t start_key, int32_t finish_key,
      EscortRouteChoice choice, util::Rng* rng);

  [[nodiscard]] size_t size() const { return count_; }
  [[nodiscard]] const wz::EscortNode& node(const size_t index) const {
    return *nodes_[index];
  }
  [[nodiscard]] std::span<const wz::EscortNode* const> nodes() const {
    return std::span(nodes_).first(count_);
  }
  [[nodiscard]] size_t CountStops() const;

 private:
  std::array<const wz::EscortNode*, wz::kMaxEscortNodes> nodes_{};
  size_t count_ = 0;
};

enum class EscortPhase : uint8_t {
  kWalking,
  // Held on a stop node until stop_end, the server's LP 785 releases it
  kStopped,
  // The controller reported the last node
  kArrived,
};

// The CP 651 rule. Every refusal leaves the progress as it was
enum class EscortCollisionCheck : uint8_t {
  kAccepted,
  // Accepted, and the node was the last one
  kArrived,
  kAlreadyArrived,
  kNotNext,
  kStopped,
  kTooFast,
};

class EscortProgress {
 public:
  // dest_index is CVecCtrlMob m_nCurrentDestIndex, the node the mob walks to
  [[nodiscard]] int32_t dest_index() const { return dest_index_; }
  [[nodiscard]] EscortPhase phase() const { return phase_; }
  [[nodiscard]] EscortClock::time_point stop_end() const { return stop_end_; }
  [[nodiscard]] EscortClock::time_point next_say() const { return next_say_; }
  // The node of the stop being served, null while walking
  [[nodiscard]] const wz::EscortNode* stop_node() const { return stop_node_; }
  // The earliest stop end or line, max() while walking
  [[nodiscard]] EscortClock::time_point next_deadline() const;

  // Toward node 1: CollisionDetectEscortDest 0x1600D00 fires only on a cross
  void Start(const EscortRoute& route, EscortClock::time_point now);
  [[nodiscard]] EscortCollisionCheck Check(const EscortRoute& route,
                                           uint32_t dest_index,
                                           EscortClock::time_point now) const;
  // An accepted node. Starts the stop of the node reached, unless it was last
  void Reach(const EscortRoute& route, EscortClock::time_point now);
  void EndStop();
  // CMob::OnEscortReturnBefore 0xAC7850 clears both stop members
  void Return(int32_t dest_index, EscortClock::time_point now);
  void Finish(const EscortRoute& route);
  // The stop's next line, null when it says nothing more. Moves next_say on
  [[nodiscard]] const wz::EscortSayLine* TakeSayLine(
      EscortClock::time_point now, util::Rng* rng);

 private:
  void BeginStop(const wz::EscortNode& node, EscortClock::time_point now);

  int32_t dest_index_ = 0;
  EscortPhase phase_ = EscortPhase::kWalking;
  const wz::EscortNode* stop_node_ = nullptr;
  EscortClock::time_point stop_end_ = EscortClock::time_point::max();
  EscortClock::time_point next_say_ = EscortClock::time_point::max();
  EscortClock::time_point last_node_at_ = EscortClock::time_point::min();
  uint8_t say_cursor_ = 0;
};

// One escort mob's walk, owned by its Mob
struct Escort {
  EscortRoute route;
  EscortProgress progress;
};

// LP 786 time: sayTic, else stopDuration, else kEscortSayFallbackTime
[[nodiscard]] std::chrono::milliseconds EscortSayTime(
    const wz::EscortStopInfo& stop);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_ESCORT_H_
