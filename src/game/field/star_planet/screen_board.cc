#include "game/field/star_planet/screen_board.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <variant>

#include "game/character/avatar_look.h"
#include "game/character/character_data.h"
#include "game/constants/star_planet/star_planet_reward_constants.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/npc/npc.h"
#include "game/star_planet/star_planet_rewards.h"
#include "net/packets/field/screen_board_packet.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"

namespace lonems::game::field::star_planet {

namespace {

namespace gsp = game::star_planet;

// Npc.wz has no look for an empty board: a plain default face and hair
inline constexpr int32_t kEmptyScreenFace = 20000;
inline constexpr int32_t kEmptyScreenHair = 30000;

[[nodiscard]] StarPlanetMiniGameRanker EmptyScreenRanker() {
  character::AvatarLook look;
  look.face = kEmptyScreenFace;
  look.hair_equip[0] = kEmptyScreenHair;
  StarPlanetMiniGameRanker ranker;
  ranker.look = character::PackCharacterLook(look);
  return ranker;
}

[[nodiscard]] ScreenInfoType TypeOf(const ScreenInfo& info) {
  struct Visitor {
    ScreenInfoType operator()(const ShinningStarMsg&) const {
      return ScreenInfoType::kShinningStarMsg;
    }
    ScreenInfoType operator()(const ShinningStarInfo&) const {
      return ScreenInfoType::kShinningStarInfo;
    }
    ScreenInfoType operator()(const StarPlanetMiniGameRanker&) const {
      return ScreenInfoType::kStarPlanetMiniGameRanker;
    }
  };
  return std::visit(Visitor{}, info);
}

}  // namespace

void ShinningStarMsg::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(world_id));
  packet.Encode4(static_cast<uint32_t>(grade));
  packet.EncodeStr(name);
  packet.EncodeStr(message);
  packet.EncodeBuffer(look);
}

void ShinningStarInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(world_id));
  packet.EncodeStr(name);
  packet.EncodeBuffer(look);
}

void StarPlanetMiniGameRanker::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(game_type));
  packet.Encode4(static_cast<uint32_t>(rank));
  packet.Encode4(static_cast<uint32_t>(star_point));
  packet.EncodeStr(name);
  packet.EncodeBuffer(look);
}

void EncodeScreenInfo(net::OutPacket& packet, const ScreenInfo& info) {
  packet.Encode1(std::to_underlying(TypeOf(info)));
  std::visit([&](const auto& body) { body.Encode(packet); }, info);
}

ScreenBoard::ScreenBoard() : current_(EmptyScreenRanker()) {}

ScreenPostResult ScreenBoard::Post(ShinningStarMsg message,
                                   const int32_t queue_limit) {
  if (std::cmp_greater_equal(queue_.size(), queue_limit)) {
    return ScreenPostResult::kQueueFull;
  }
  queue_.push_back(std::move(message));
  return ScreenPostResult::kPosted;
}

ScreenInfo ScreenBoard::NextRotation(const gsp::StarPlanetBoard* board,
                                     const int32_t world_id) {
  if (board == nullptr) {
    return EmptyScreenRanker();
  }
  const size_t stars = board->shining_stars.size();
  const size_t count = stars + constants::kStarPlanetMiniGames.size();
  for (size_t step = 0; step < count; ++step) {
    const size_t slot = rotation_++ % count;
    if (slot < stars) {
      const gsp::StarPlanetShiningStar& star = board->shining_stars[slot];
      const gsp::StarPlanetBoardRow* row = board->FindRow(
          constants::kStarPlanetRankIndexTotal, star.character_id);
      if (row != nullptr) {
        return ShinningStarInfo{.world_id = world_id,
                                .name = std::string(row->name_view()),
                                .look = row->packed_look};
      }
      continue;
    }
    const constants::StarPlanetMiniGame game =
        constants::kStarPlanetMiniGames[slot - stars];
    const size_t index = std::to_underlying(game);
    if (board->rows[index].empty()) {
      continue;
    }
    const gsp::StarPlanetBoardRow& top = board->rows[index].front();
    return StarPlanetMiniGameRanker{.game_type = std::to_underlying(game),
                                    .rank = top.rank,
                                    .star_point = top.star_point,
                                    .name = std::string(top.name_view()),
                                    .look = top.packed_look};
  }
  return EmptyScreenRanker();
}

void ScreenBoard::Update(Field& field, const Clock::time_point now) {
  if (now < next_change_) {
    return;
  }
  const std::span<user::User* const> users = field.user_pool().users();
  const gsp::StarPlanetData* data =
      users.empty() ? nullptr : users.front()->star_planet().data();
  next_change_ = now + std::chrono::seconds(
                           (data != nullptr ? *data : gsp::StarPlanetRules())
                               .screen_message_show_seconds);
  npc::Npc* npc =
      field.npc_pool().FindByTemplate(constants::kStarPlanetScreenNpc);
  if (npc == nullptr) {
    return;
  }
  npc->set_screen_board(this);
  if (!queue_.empty()) {
    current_ = std::move(queue_.front());
    queue_.pop_front();
  } else {
    if (users.empty()) {
      return;
    }
    const user::User& viewer = *users.front();
    current_ = NextRotation(viewer.star_planet().board(),
                            viewer.character_data().world_id());
  }
  field.user_pool().Broadcast(
      net::packets::npc_pool::NpcSetScreenInfo(npc->object_id(), current_),
      nullptr);
}

}  // namespace lonems::game::field::star_planet
