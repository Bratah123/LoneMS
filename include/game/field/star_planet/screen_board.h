#ifndef LONEMS_GAME_FIELD_STAR_PLANET_SCREEN_BOARD_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_SCREEN_BOARD_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <variant>

#include "game/character/packed_character_look.h"
#include "game/star_planet/star_planet.h"
#include "net/packet.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::field::star_planet {

// CScreenInfo::CreateScreenInfo 0xC3E050. 0 CScreenImage is never sent
enum class ScreenInfoType : uint8_t {
  kShinningStarMsg = 1,
  kShinningStarInfo = 2,
  kStarPlanetMiniGameRanker = 3,
};

// CShinningStarMsg::RawDecode 0xC3E300. WZ names WorldinfoNO and Grade
struct ShinningStarMsg {
  int32_t world_id = 0;
  int32_t grade = 0;
  std::string name;
  std::string message;
  character::PackedCharacterLook look{};

  void Encode(net::OutPacket& packet) const;
};

// CShinningStarInfo::RawDecode 0xC3E450
struct ShinningStarInfo {
  int32_t world_id = 0;
  std::string name;
  character::PackedCharacterLook look{};

  void Encode(net::OutPacket& packet) const;
};

// CStarPlanetMiniGameRanker::RawDecode 0xC3E540
struct StarPlanetMiniGameRanker {
  int32_t game_type = 0;
  int32_t rank = 0;
  int32_t star_point = 0;
  std::string name;
  character::PackedCharacterLook look{};

  void Encode(net::OutPacket& packet) const;
};

using ScreenInfo =
    std::variant<ShinningStarMsg, ShinningStarInfo, StarPlanetMiniGameRanker>;

// CScreenInfo::Decode 0xC3E180: the type byte, then the body
void EncodeScreenInfo(net::OutPacket& packet, const ScreenInfo& info);

enum class ScreenPostResult : uint8_t {
  kPosted,
  kQueueFull,
};

// The Electronic Display of NPC 1540000, owned by the field it stands in
class ScreenBoard {
 public:
  using Clock = std::chrono::steady_clock;

  ScreenBoard();

  [[nodiscard]] const ScreenInfo& current() const { return current_; }
  [[nodiscard]] size_t queued() const { return queue_.size(); }
  [[nodiscard]] ScreenPostResult Post(ShinningStarMsg message,
                                      int32_t queue_limit);
  // Shows the next message or ranker when the current one has run its time
  void Update(Field& field, Clock::time_point now);

 private:
  [[nodiscard]] ScreenInfo NextRotation(
      const game::star_planet::StarPlanetBoard* board, int32_t world_id);

  ScreenInfo current_;
  std::deque<ShinningStarMsg> queue_;
  Clock::time_point next_change_;
  size_t rotation_ = 0;
};

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_SCREEN_BOARD_H_
