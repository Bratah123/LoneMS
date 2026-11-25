#ifndef LONEMS_WORLD_STAR_PLANET_STAR_PLANET_SERVICE_H_
#define LONEMS_WORLD_STAR_PLANET_STAR_PLANET_SERVICE_H_

#include <array>
#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <asio/system_timer.hpp>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "db/database.h"
#include "db/star_planet_repository.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"
#include "world/world_service.h"

namespace lonems::world::star_planet {

class StarPlanetMailbox {
 public:
  StarPlanetMailbox() = default;
  StarPlanetMailbox(const StarPlanetMailbox&) = delete;
  StarPlanetMailbox& operator=(const StarPlanetMailbox&) = delete;
  StarPlanetMailbox(StarPlanetMailbox&&) = delete;
  StarPlanetMailbox& operator=(StarPlanetMailbox&&) = delete;
  virtual ~StarPlanetMailbox() = default;
  // From the service's context: the channel takes it on its own context
  virtual void PostStarPlanetBoard(
      game::star_planet::StarPlanetBoardPtr board) = 0;
};

// A character's record as its channel last saw it, absolute values only
struct StarPlanetMemberReport {
  uint32_t character_id = 0;
  // Reports of a round the service already settled are dropped
  int32_t settled_round = 0;
  std::array<char, game::star_planet::kStarPlanetNameLength> name{};
  int32_t star_point = 0;
  int32_t round_star_point = 0;
  // The rank score of each game index, index 0 unused
  std::array<int32_t, game::constants::kStarPlanetRankIndexCount> scores{};
  std::array<uint8_t, game::star_planet::kPackedLookLength> packed_look{};
};

class StarPlanetService {
 public:
  StarPlanetService(asio::io_context& context, db::Database& database,
                    uint8_t world_id);

  void RegisterChannel(uint8_t channel_id, StarPlanetMailbox& channel);
  // Before Start, then on every reload, on any thread
  void SetData(std::shared_ptr<const game::star_planet::StarPlanetData> data);
  void Start();
  // Blocks until the first board is published or the load failed
  void WaitUntilReady();
  void Drain();

  void OnUserEnter(uint8_t channel_id, StarPlanetMemberReport report);
  void ReportResult(StarPlanetMemberReport report);
  void OnUserLeave(uint8_t channel_id, uint32_t character_id);
  void OnCharacterDeleted(uint32_t character_id);
  // The round ends now, exactly as at its scheduled time
  void ForceRoundEnd();

  [[nodiscard]] uint8_t world_id() const { return world_id_; }

 private:
  struct Member {
    std::array<char, game::star_planet::kStarPlanetNameLength> name{};
    int32_t star_point = 0;
    int32_t round_star_point = 0;
    std::array<int32_t, game::constants::kStarPlanetRankIndexCount> scores{};
    std::array<uint8_t, game::star_planet::kPackedLookLength> packed_look{};
  };
  struct ScoreKey {
    uint32_t character_id = 0;
    uint8_t game_id = 0;

    bool operator==(const ScoreKey&) const = default;
  };
  struct ScoreKeyHash {
    size_t operator()(const ScoreKey& key) const;
  };
  struct RoundChange {
    db::StarPlanetRoundRow round;
    std::vector<db::StarPlanetSettledMember> members;
    std::vector<db::StarPlanetShiningStarRow> shining_stars;
  };
  struct WriteBatch {
    std::vector<db::StarPlanetMemberRow> members;
    std::vector<db::StarPlanetGameScoreRow> scores;
    std::optional<db::StarPlanetRoundRow> round;
    std::optional<RoundChange> round_change;
  };
  enum class WritePhase : uint8_t { kIdle, kWriting, kRetry };

  void OnLoaded(db::StarPlanetBoardRows rows);
  void Apply(const StarPlanetMemberReport& report);
  void EndRoundsUntil(int64_t now);
  void EndRound(int64_t next_end);
  void ScheduleRoundEnd();
  void MarkChanged();
  void Publish();
  void SchedulePublish();
  void ScheduleFlush();
  void FlushWrites();
  void RequeueWrites(WriteBatch batch);
  [[nodiscard]] static db::StarPlanetMemberRow MemberRow(uint32_t character_id,
                                                         const Member& member);
  [[nodiscard]] std::vector<db::StarPlanetShiningStarRow> PickShiningStars()
      const;
  void MarkReady();

  asio::io_context& context_;
  db::Database& database_;
  uint8_t world_id_;
  WorldRequestGate gate_;
  ChannelMailboxes<StarPlanetMailbox> channels_;
  std::vector<uint8_t> channel_ids_;
  std::shared_ptr<const game::star_planet::StarPlanetData> data_;
  asio::system_timer round_timer_;
  asio::steady_timer publish_timer_;
  asio::steady_timer flush_timer_;
  bool publish_scheduled_ = false;
  bool flush_scheduled_ = false;
  bool changed_ = false;
  bool stopping_ = false;
  WritePhase write_phase_ = WritePhase::kIdle;
  std::chrono::steady_clock::time_point last_publish_;
  int32_t round_id_ = 0;
  int64_t round_end_ = 0;
  int32_t version_ = 0;
  std::unordered_map<uint32_t, Member> members_;
  std::unordered_map<uint32_t, uint8_t> online_;
  std::vector<game::star_planet::StarPlanetShiningStar> shining_stars_;
  std::unordered_set<uint32_t> dirty_members_;
  std::unordered_set<ScoreKey, ScoreKeyHash> dirty_scores_;
  std::optional<db::StarPlanetRoundRow> pending_round_;
  std::optional<RoundChange> pending_round_change_;
  std::promise<void> ready_;
  bool ready_set_ = false;
};

using StarPlanetServices = WorldServices<StarPlanetService>;

// The first round end after after_millis, at the data's local weekday and hour
[[nodiscard]] int64_t NextStarPlanetRoundEnd(
    int64_t after_millis, const game::star_planet::StarPlanetData& data);

}  // namespace lonems::world::star_planet

#endif  // LONEMS_WORLD_STAR_PLANET_STAR_PLANET_SERVICE_H_
