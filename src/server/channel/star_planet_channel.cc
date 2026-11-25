#include <algorithm>
#include <asio/post.hpp>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "game/character/packed_character_look.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/star_planet_packet.h"
#include "server/channel/channel_server.h"
#include "server/star_planet_library.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/star_planet/star_planet_service.h"

namespace lonems::server {

namespace sp = game::star_planet;
namespace spc = game::constants;

void ChannelServer::set_star_planet_library(StarPlanetLibrary& library) {
  star_planet_library_ = &library;
  star_planet_data_ = library.current();
  library.Subscribe(game_context_,
                    [this](std::shared_ptr<const sp::StarPlanetData> data) {
                      star_planet_data_ = std::move(data);
                      users_.ForEach([this](user::User& user) {
                        user.star_planet().SetData(star_planet_data_);
                      });
                    });
}

void ChannelServer::set_star_planet_service(
    world::star_planet::StarPlanetService& service) {
  star_planet_service_ = &service;
  service.RegisterChannel(channel_.channel_id(), *this);
}

void ChannelServer::PostStarPlanetBoard(sp::StarPlanetBoardPtr board) {
  asio::post(game_context_, [this, board = std::move(board)] mutable {
    ApplyStarPlanetBoard(std::move(board));
  });
}

void ChannelServer::ApplyStarPlanetBoard(sp::StarPlanetBoardPtr board) {
  const bool new_round = star_planet_board_ == nullptr ||
                         star_planet_board_->round_id != board->round_id;
  star_planet_board_ = std::move(board);
  if (stopped_) {
    return;
  }
  const int64_t now = util::NowUnixMillis();
  std::vector<std::pair<user::User*, int32_t>> settled;
  users_.ForEach([&](user::User& user) {
    user::UserStarPlanet& star_planet = user.star_planet();
    const int32_t grade_before = star_planet.grade(now);
    star_planet.SetBoard(star_planet_board_);
    if (user.state() == user::UserState::kInField &&
        star_planet.SettleRound()) {
      settled.emplace_back(&user, grade_before);
    }
  });
  if (new_round) {
    BroadcastToChannel(
        net::packets::star_planet::StarPlanetRoundInfo(*star_planet_board_));
  }
  if (settled.empty()) {
    return;
  }
  for (const auto& [user, grade_before] : settled) {
    user::UserStarPlanet& star_planet = user->star_planet();
    star_planet.BroadcastPointInfo(grade_before, now);
    star_planet.SendPointQuestEx();
    star_planet.SendShiningStarQuestEx();
    OnStarPlanetRecordChanged(*user);
  }
  util::LogInfo("[{}] Star Planet round {}: {} users settled.", name(),
                star_planet_board_->round_id, settled.size());
}

void ChannelServer::PrepareStarPlanetEntry(user::User& user) const {
  user::UserStarPlanet& star_planet = user.star_planet();
  star_planet.SetData(star_planet_data_);
  if (star_planet_board_ == nullptr) {
    return;
  }
  star_planet.SetBoard(star_planet_board_);
  star_planet.SettleRound();
}

void ChannelServer::OnStarPlanetUserEnter(const user::User& user) const {
  if (star_planet_service_ != nullptr && star_planet_board_ != nullptr) {
    star_planet_service_->OnUserEnter(channel_.channel_id(),
                                      MakeStarPlanetReport(user));
  }
}

void ChannelServer::OnStarPlanetUserLeave(const user::User& user) const {
  if (star_planet_service_ != nullptr) {
    star_planet_service_->OnUserLeave(channel_.channel_id(),
                                      user.character_id());
  }
}

void ChannelServer::OnStarPlanetRecordChanged(const user::User& user) {
  if (star_planet_service_ != nullptr && star_planet_board_ != nullptr) {
    star_planet_service_->ReportResult(MakeStarPlanetReport(user));
  }
  OnStarPlanetPresenceChanged(user);
}

world::star_planet::StarPlanetMemberReport ChannelServer::MakeStarPlanetReport(
    const user::User& user) {
  const game::character::CharacterRecords& records =
      user.character_data().records();
  const game::character::StarPlanetRecord& record =
      sp::StarPlanetRecordOf(records);
  world::star_planet::StarPlanetMemberReport report{
      .character_id = user.character_id(),
      .settled_round = record.settled_round,
      .star_point = record.star_point,
      .round_star_point = record.round_star_point};
  const std::string& name =
      user.character_data().character_stat().character_name;
  std::copy_n(name.begin(), std::min(name.size(), report.name.size() - 1),
              report.name.begin());
  for (const spc::StarPlanetMiniGame game : spc::kStarPlanetMiniGames) {
    const auto index = size_t{std::to_underlying(game)};
    report.scores[index] = sp::PointOf(records, index);
  }
  report.packed_look = game::character::PackCharacterLook(
      user.character_data().MakeAvatarLook());
  return report;
}

}  // namespace lonems::server
