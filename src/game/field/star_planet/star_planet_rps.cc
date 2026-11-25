#include "game/field/star_planet/star_planet_rps.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/star_planet/star_planet.h"
#include "net/client_socket.h"
#include "net/packets/field/star_planet_rps_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field::star_planet {

namespace {

namespace rps = net::packets::star_planet_rps;
using RpsGoal = RpsMissionGoal;

constexpr std::string_view kRpsReadyTimer = "rpsReady";
constexpr std::string_view kRpsStartTimer = "rpsStart";
constexpr std::string_view kRpsSelectTimer = "rpsSelect";
constexpr std::string_view kRpsNextTimer = "rpsNext";
constexpr int32_t kRpsHands = 3;

constexpr RpsMission RpsOne(const RpsMissionGoal goal) {
  return {.sub_count = 1, .subs = {goal}};
}
constexpr RpsMission RpsTwo(const RpsMissionGoal first,
                            const RpsMissionGoal second) {
  return {.sub_count = 2, .subs = {first, second}};
}
constexpr RpsMission RpsThree(const RpsMissionGoal first,
                              const RpsMissionGoal second,
                              const RpsMissionGoal third) {
  return {.sub_count = 3, .subs = {first, second, third}};
}

// UIMiniGame.img/starPlanetRPS/mission. "Don't lose. Draw" means draw
constexpr std::array<RpsMission, 36> kRpsMissions{
    RpsOne(RpsGoal::kNotWin),
    RpsOne(RpsGoal::kNotDraw),
    RpsOne(RpsGoal::kNotLose),
    RpsOne(RpsGoal::kRock),
    RpsOne(RpsGoal::kPaper),
    RpsOne(RpsGoal::kScissors),
    RpsOne(RpsGoal::kWin),
    RpsOne(RpsGoal::kLose),
    RpsOne(RpsGoal::kDraw),
    RpsOne(RpsGoal::kWin),
    RpsOne(RpsGoal::kLose),
    RpsOne(RpsGoal::kDraw),
    RpsOne(RpsGoal::kWin),
    RpsOne(RpsGoal::kLose),
    RpsOne(RpsGoal::kDraw),
    RpsTwo(RpsGoal::kDraw, RpsGoal::kWin),
    RpsTwo(RpsGoal::kWin, RpsGoal::kDraw),
    RpsTwo(RpsGoal::kWin, RpsGoal::kLose),
    RpsTwo(RpsGoal::kLose, RpsGoal::kWin),
    RpsTwo(RpsGoal::kDraw, RpsGoal::kLose),
    RpsTwo(RpsGoal::kLose, RpsGoal::kDraw),
    RpsTwo(RpsGoal::kDraw, RpsGoal::kWin),
    RpsTwo(RpsGoal::kWin, RpsGoal::kDraw),
    RpsTwo(RpsGoal::kWin, RpsGoal::kLose),
    RpsTwo(RpsGoal::kLose, RpsGoal::kWin),
    RpsTwo(RpsGoal::kDraw, RpsGoal::kLose),
    RpsTwo(RpsGoal::kLose, RpsGoal::kDraw),
    RpsThree(RpsGoal::kLose, RpsGoal::kNotWin, RpsGoal::kLose),
    RpsThree(RpsGoal::kNotDraw, RpsGoal::kDraw, RpsGoal::kLose),
    RpsThree(RpsGoal::kLose, RpsGoal::kLose, RpsGoal::kLose),
    RpsThree(RpsGoal::kLose, RpsGoal::kDraw, RpsGoal::kNotWin),
    RpsThree(RpsGoal::kLose, RpsGoal::kLose, RpsGoal::kNotLose),
    RpsThree(RpsGoal::kLose, RpsGoal::kWin, RpsGoal::kLose),
    RpsThree(RpsGoal::kWin, RpsGoal::kLose, RpsGoal::kDraw),
    RpsThree(RpsGoal::kNotWin, RpsGoal::kNotDraw, RpsGoal::kNotLose),
    RpsThree(RpsGoal::kLose, RpsGoal::kNotLose, RpsGoal::kLose),
};

constexpr size_t CountRpsPictures() {
  size_t pictures = 0;
  for (const RpsMission& mission : kRpsMissions) {
    pictures += mission.sub_count;
  }
  return pictures;
}
static_assert(CountRpsPictures() == 66);

std::unique_ptr<StarPlanetRun> MakeStarPlanetRpsRun(StarPlanetRunStart start) {
  return std::make_unique<StarPlanetRpsRun>(std::move(start));
}

[[maybe_unused]] const bool kStarPlanetRpsRegistered = RegisterStarPlanetRun(
    constants::StarPlanetMiniGame::kSpeedRps, &MakeStarPlanetRpsRun);

}  // namespace

const RpsMission* FindRpsMission(const int32_t type) {
  if (type < 0 || std::cmp_greater_equal(type, kRpsMissions.size())) {
    return nullptr;
  }
  return &kRpsMissions[static_cast<size_t>(type)];
}

bool ClearsRpsGoal(const RpsMissionGoal goal, const rps::RpsSelect hand,
                   const rps::RpsResult result) {
  switch (goal) {
    case RpsGoal::kWin:
      return result == rps::RpsResult::kWin;
    case RpsGoal::kDraw:
      return result == rps::RpsResult::kDraw;
    case RpsGoal::kLose:
      return result == rps::RpsResult::kLose;
    case RpsGoal::kNotWin:
      return result == rps::RpsResult::kDraw || result == rps::RpsResult::kLose;
    case RpsGoal::kNotDraw:
      return result == rps::RpsResult::kWin || result == rps::RpsResult::kLose;
    case RpsGoal::kNotLose:
      return result == rps::RpsResult::kWin || result == rps::RpsResult::kDraw;
    case RpsGoal::kRock:
      return hand == rps::RpsSelect::kRock;
    case RpsGoal::kPaper:
      return hand == rps::RpsSelect::kPaper;
    case RpsGoal::kScissors:
      return hand == rps::RpsSelect::kScissors;
  }
  return false;
}

rps::RpsResult RpsOutcome(const rps::RpsSelect user_hand,
                          const rps::RpsSelect server_hand) {
  const int32_t lead = (std::to_underlying(user_hand) -
                        std::to_underlying(server_hand) + kRpsHands) %
                       kRpsHands;
  if (lead == 0) {
    return rps::RpsResult::kDraw;
  }
  return lead == 1 ? rps::RpsResult::kWin : rps::RpsResult::kLose;
}

StarPlanetRpsRun::StarPlanetRpsRun(StarPlanetRunStart start)
    : StarPlanetRun(std::move(start)),
      rng_((uint64_t{std::random_device{}()} << 32U) | std::random_device{}()) {
}

void StarPlanetRpsRun::OnUserSelect(FieldInstance& instance, user::User& user,
                                    const rps::RpsSelect hand) {
  if (phase_ != Phase::kSelect || ended() ||
      FindMember(user.character_id()) == nullptr) {
    return;
  }
  instance.CancelTimer(kRpsSelectTimer);
  Resolve(instance, user, hand);
}

void StarPlanetRpsRun::OnAnswer(FieldInstance& instance, user::User& user) {
  if (phase_ != Phase::kResult || ended() ||
      FindMember(user.character_id()) == nullptr) {
    return;
  }
  instance.CancelTimer(kRpsNextTimer);
  NextRound(instance);
}

void StarPlanetRpsRun::OnLeaveRequest(FieldInstance& instance,
                                      user::User& user) {
  if (ended() || FindMember(user.character_id()) == nullptr) {
    return;
  }
  user.socket().SendPacket(rps::SPRpsGameLeaveAck());
  util::LogInfo("[StarPlanet] RPS {}: stopped at round {} with {}",
                user.character_id(), round_, score_);
  Finish(instance);
}

void StarPlanetRpsRun::OnRunStart(FieldInstance& instance) {
  instance.SetTimeLimit(kRpsTimeLimit, FieldClock::now());
}

void StarPlanetRpsRun::OnAllEntered(FieldInstance& instance) {
  user::User* user = Player(instance);
  if (user == nullptr) {
    return;
  }
  user->socket().SendPacket(rps::SPRpsGameInit(round_, MakeScore(*user)));
  user->socket().SendPacket(rps::SPRpsGameState(rps::RpsGameState::kCountDown));
  phase_ = Phase::kCountDown;
  instance.SetTimer(kRpsReadyTimer, kRpsCountDown, FieldClock::now());
}

void StarPlanetRpsRun::OnGameTimer(FieldInstance& instance,
                                   const std::string_view name) {
  if (name == kRpsReadyTimer && phase_ == Phase::kCountDown) {
    SendReady(instance);
  } else if (name == kRpsStartTimer && phase_ == Phase::kReady) {
    SendStart(instance);
  } else if (name == kRpsSelectTimer && phase_ == Phase::kSelect) {
    if (user::User* user = Player(instance)) {
      Resolve(instance, *user, rps::RpsSelect::kNone);
    }
  } else if (name == kRpsNextTimer && phase_ == Phase::kResult) {
    NextRound(instance);
  }
}

void StarPlanetRpsRun::OnTimeLimit(FieldInstance& instance) {
  phase_ = Phase::kDone;
  AbortGame(instance);
}

rps::RpsScore StarPlanetRpsRun::MakeScore(const user::User& user) const {
  const character::StarPlanetGameRecord* record =
      game::star_planet::FindStarPlanetGame(
          user.character_data().records(),
          constants::StarPlanetMiniGame::kSpeedRps);
  return {.life = lives_,
          .score = static_cast<uint64_t>(score_),
          .save_score = static_cast<uint64_t>(score_),
          .rank_score = static_cast<uint64_t>(
              record != nullptr ? record->rank_score : 0)};
}

user::User* StarPlanetRpsRun::Player(const FieldInstance& instance) const {
  for (const StarPlanetRunMember& member : members()) {
    if (member.entered && !member.gone) {
      return instance.FindUser(member.character_id);
    }
  }
  return nullptr;
}

int32_t StarPlanetRpsRun::SelectLimitMs() const {
  return std::max(
      kRpsMinSelectLimitMs,
      kRpsFirstSelectLimitMs - ((round_ - 1) * kRpsSelectLimitStepMs));
}

void StarPlanetRpsRun::SendReady(FieldInstance& instance) {
  user::User* user = Player(instance);
  if (user == nullptr) {
    return;
  }
  user->socket().SendPacket(rps::SPRpsGameReady(round_));
  phase_ = Phase::kReady;
  instance.SetTimer(kRpsStartTimer, kRpsReadyToStart, FieldClock::now());
}

void StarPlanetRpsRun::SendStart(FieldInstance& instance) {
  user::User* user = Player(instance);
  if (user == nullptr) {
    return;
  }
  // Which sub of a type comes next is unknown, so any picture is drawn
  mission_type_ =
      rng_.NextInt(0, static_cast<int32_t>(kRpsMissions.size()) - 1);
  const RpsMission& mission = kRpsMissions[static_cast<size_t>(mission_type_)];
  mission_sub_ = rng_.NextInt(0, mission.sub_count - 1);
  server_hand_ = static_cast<rps::RpsSelect>(rng_.NextInt(0, kRpsHands - 1));
  const int32_t limit = SelectLimitMs();
  user->socket().SendPacket(rps::SPRpsGameStart(round_, limit, server_hand_,
                                                mission_type_, mission_sub_));
  phase_ = Phase::kSelect;
  instance.SetTimer(kRpsSelectTimer,
                    std::chrono::milliseconds(limit) + kRpsSelectGrace,
                    FieldClock::now());
}

void StarPlanetRpsRun::Resolve(FieldInstance& instance, user::User& user,
                               const rps::RpsSelect hand) {
  const bool chose = hand != rps::RpsSelect::kNone;
  const rps::RpsResult result =
      chose ? RpsOutcome(hand, server_hand_) : rps::RpsResult::kTimeOver;
  const RpsMission& mission = kRpsMissions[static_cast<size_t>(mission_type_)];
  const RpsMissionGoal goal = mission.subs[static_cast<size_t>(mission_sub_)];
  const bool cleared = chose && ClearsRpsGoal(goal, hand, result);
  std::string message;
  if (cleared) {
    const int32_t gained =
        kRpsStreakScores[static_cast<size_t>(std::min<int32_t>(
            streak_, static_cast<int32_t>(kRpsStreakScores.size()) - 1))];
    score_ += gained;
    ++streak_;
    message = std::format("Mission clear! +{} points", gained);
  } else {
    --lives_;
    streak_ = 0;
    message = chose ? "Mission failed. You lost a life."
                    : "Time over. You lost a life.";
  }
  SetScore(user.character_id(), score_);
  phase_ = Phase::kResult;
  user.socket().SendPacket(rps::SPRpsGameResult(round_, server_hand_, result,
                                                MakeScore(user), message));
  instance.SetTimer(kRpsNextTimer, kRpsResultDialog, FieldClock::now());
}

void StarPlanetRpsRun::NextRound(FieldInstance& instance) {
  if (lives_ <= 0) {
    util::LogInfo("[StarPlanet] RPS instance {}: out of lives at round {}",
                  instance.id(), round_);
    Finish(instance);
    return;
  }
  ++round_;
  SendReady(instance);
}

void StarPlanetRpsRun::Finish(FieldInstance& instance) {
  phase_ = Phase::kDone;
  if (user::User* user = Player(instance)) {
    user->socket().SendPacket(rps::SPRpsGameState(rps::RpsGameState::kClose));
  }
  EndGame(instance);
}

StarPlanetRpsRun* StarPlanetRpsRunOf(const user::User& user) {
  StarPlanetRun* run = StarPlanetRunOf(user);
  if (run == nullptr ||
      run->game() != constants::StarPlanetMiniGame::kSpeedRps) {
    return nullptr;
  }
  return dynamic_cast<StarPlanetRpsRun*>(run);
}

}  // namespace lonems::game::field::star_planet
