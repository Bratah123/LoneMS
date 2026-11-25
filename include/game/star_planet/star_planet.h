#ifndef LONEMS_GAME_STAR_PLANET_STAR_PLANET_H_
#define LONEMS_GAME_STAR_PLANET_STAR_PLANET_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "net/packet.h"

namespace lonems::game::star_planet {

using constants::StarPlanetMiniGame;

inline constexpr size_t kStarPlanetNameLength = 13;
inline constexpr size_t kPackedLookLength = 24;

// KMST StarPlanetRoundState. No v162 reader
enum class StarPlanetRoundState : uint8_t {
  kStop = 0,
  kPlayGame = 1,
};

// One ranked row of an index of the board
struct StarPlanetBoardRow {
  uint32_t character_id = 0;
  int32_t rank = 0;
  int32_t star_point = 0;
  int32_t point = 0;
  std::array<char, kStarPlanetNameLength> name{};
  std::array<uint8_t, kPackedLookLength> packed_look{};

  [[nodiscard]] std::string_view name_view() const;
};

struct StarPlanetRankRef {
  uint32_t character_id = 0;
  int32_t rank = 0;
};

struct StarPlanetShiningStar {
  uint32_t character_id = 0;
  int32_t notice_type = 0;
  int32_t notice_rank = 0;
};

// Immutable once published. Channels read it with no service round trip
struct StarPlanetBoard {
  int32_t round_id = 0;
  int64_t round_end = 0;
  int64_t published_at = 0;
  int32_t version = 0;
  // Per rank index: rows by rank, and the same ranks sorted by character id
  std::array<std::vector<StarPlanetBoardRow>,
             constants::kStarPlanetRankIndexCount>
      rows;
  std::array<std::vector<StarPlanetRankRef>,
             constants::kStarPlanetRankIndexCount>
      by_character;
  // Sorted by character id: the selection of the round that ended last
  std::vector<StarPlanetShiningStar> shining_stars;

  [[nodiscard]] int32_t RankOf(size_t index, uint32_t character_id) const;
  [[nodiscard]] int32_t RankedCount(size_t index) const;
  [[nodiscard]] const StarPlanetBoardRow* FindRow(size_t index,
                                                  uint32_t character_id) const;
  [[nodiscard]] const StarPlanetShiningStar* FindShiningStar(
      uint32_t character_id) const;
  // Sorts every index and builds by_character, after rows were filled
  void Index();
};

using StarPlanetBoardPtr = std::shared_ptr<const StarPlanetBoard>;

// get_starplanet_grade_from_starpoint 0xC3E5E0
[[nodiscard]] int32_t GradeOfStarPoint(int32_t star_point);
[[nodiscard]] bool IsShiningStar(const character::StarPlanetRecord& record,
                                 int64_t now);
// ctx::GetStarPlanetGrade 0x165D550: Shining Star is grade 12
[[nodiscard]] int32_t GradeOf(const character::StarPlanetRecord& record,
                              int64_t now);
// What a grade must earn in a round to keep its Star Points: its own step
[[nodiscard]] int32_t RetentionNeed(int32_t grade);
[[nodiscard]] int32_t RetentionRemaining(
    const character::StarPlanetRecord& record);
[[nodiscard]] int32_t SettleStarPoint(int32_t star_point,
                                      int32_t round_star_point);

[[nodiscard]] const character::StarPlanetRecord& StarPlanetRecordOf(
    const character::CharacterRecords& records);
[[nodiscard]] character::StarPlanetRecord& MutableStarPlanetRecord(
    character::CharacterRecords& records);
[[nodiscard]] const character::StarPlanetGameRecord* FindStarPlanetGame(
    const character::CharacterRecords& records, StarPlanetMiniGame game);
[[nodiscard]] character::StarPlanetGameRecord& MutableStarPlanetGame(
    character::CharacterRecords& records, StarPlanetMiniGame game);
// anPoint of an index: 0 the Star Point, a game its rank score, 7 / 8 zero
[[nodiscard]] int32_t PointOf(const character::CharacterRecords& records,
                              size_t index);

// CUser::StarPlanetRank::Decode 0xCF1B70
struct StarPlanetRank {
  struct Entry {
    int32_t point = 0;
    int32_t ranking = 0;
    uint32_t elapsed_ms = 0;
  };

  bool present = false;
  int32_t round_id = 0;
  uint8_t index = constants::kStarPlanetRankAll;
  std::array<Entry, constants::kStarPlanetRankIndexCount> entries{};
  int64_t shining_star_expired_time = 0;
  int32_t shining_star_picked_count = 0;
  int32_t round_star_point = 0;

  void Encode(net::OutPacket& packet) const;
};

// board null: Star Planet is closed and the rank encodes as absent
[[nodiscard]] StarPlanetRank MakeStarPlanetRank(
    const character::CharacterRecords& records, const StarPlanetBoard* board,
    uint32_t character_id, int64_t now,
    uint8_t index = constants::kStarPlanetRankAll);

// CWvsContext::DecodeStarPlanetRoundInfo 0x1663D00
void EncodeStarPlanetRoundInfo(net::OutPacket& packet,
                               const StarPlanetBoard* board);

// The QuestEx strings the client reads in the lobbies, built from the record
[[nodiscard]] std::string StarPlanetPointQuestEx(
    const character::CharacterRecords& records);
[[nodiscard]] std::string ShiningStarQuestEx(
    const character::StarPlanetRecord& record);
[[nodiscard]] std::string MatchingPenaltyQuestEx(
    const character::StarPlanetRecord& record);
[[nodiscard]] std::string HighScoreQuestEx(
    const character::CharacterRecords& records);

// The daily period index of the [reset] schedule in server.toml
[[nodiscard]] int32_t StarPlanetDay(int64_t unix_millis);
// The YY/MM/DD/HH/MM form Util::FTDateTimeFromScriptStr 0xD937F0 reads
[[nodiscard]] std::string StarPlanetScriptDate(int64_t unix_millis);

}  // namespace lonems::game::star_planet

#endif  // LONEMS_GAME_STAR_PLANET_STAR_PLANET_H_
