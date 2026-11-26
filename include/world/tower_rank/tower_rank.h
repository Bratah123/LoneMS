#ifndef LONEMS_WORLD_TOWER_RANK_TOWER_RANK_H_
#define LONEMS_WORLD_TOWER_RANK_TOWER_RANK_H_

#include <array>
#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "db/database.h"
#include "db/tower_rank_repository.h"
#include "game/constants/social/friend_constants.h"
#include "net/packet.h"
#include "util/load_gate.h"
#include "world/friends/friend.h"
#include "world/world_service.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::world::tower_rank {

// Rows in LP 320
inline constexpr size_t kTowerRankTopCount = 100;
// Rows of friends in LP 321, the requester's own row comes on top of them
inline constexpr size_t kTowerRankFriendCount =
    game::constants::kFriendMaxLimit;
// The shortest gap between two CP 334 of one user
inline constexpr std::chrono::milliseconds kTowerRankRequestGap{2000};
inline constexpr std::chrono::seconds kTowerRankFlushInterval{30};
// The floors a rank row can hold
inline constexpr int32_t kTowerRankLowestFloor = 1;
inline constexpr int32_t kTowerRankHighestFloor = 50;
// Item.wz Equip 1142684 "Ozzed" and 1142685 "The Wizard"
inline constexpr int32_t kTowerFirstDorothyDeathMedal = 1142684;
inline constexpr int32_t kTowerFirstDorothyKillMedal = 1142685;

// The tower_world_firsts kind of each first
enum class TowerWorldFirst : uint8_t {
  kDorothyDeath = 1,
  kDorothyKill = 2,
};

// 0 for a kind that has no medal
[[nodiscard]] int32_t TowerWorldFirstMedal(TowerWorldFirst kind);

class TowerRankMailbox {
 public:
  TowerRankMailbox() = default;
  TowerRankMailbox(const TowerRankMailbox&) = delete;
  TowerRankMailbox& operator=(const TowerRankMailbox&) = delete;
  TowerRankMailbox(TowerRankMailbox&&) = delete;
  TowerRankMailbox& operator=(TowerRankMailbox&&) = delete;
  virtual ~TowerRankMailbox() = default;
  // LP 320 and LP 321 for one user, sent in that order
  virtual void PostTowerRanking(uint32_t character_id, net::OutPacket top,
                                net::OutPacket friends) = 0;
  // The first is stored: the character gets the medal, online or not
  virtual void PostTowerWorldFirst(uint32_t character_id,
                                   TowerWorldFirst kind) = 0;
  virtual void PostTowerRankNotice(std::string text) = 0;
};

struct TowerRunReport {
  uint32_t character_id = 0;
  uint32_t account_id = 0;
  std::string name;
  int32_t floor = 0;
  uint32_t seconds = 0;
  int64_t recorded_at = 0;
};

class TowerRankService {
 public:
  TowerRankService(asio::io_context& context, db::Database& database,
                   uint8_t world_id);
  void RegisterChannel(uint8_t channel_id, TowerRankMailbox& channel);
  void Start();
  void Drain();
  // Keeps the better of the stored row and the report, refreshes the name
  void ReportRun(TowerRunReport report);
  void ShowRanking(uint8_t channel_id, uint32_t character_id,
                   const friends::FriendIds& friends);
  void ReportWorldFirst(uint8_t channel_id, TowerWorldFirst kind,
                        uint32_t character_id, std::string name);
  // Empties this world's board, the world firsts stay
  void Reset();
  void OnCharacterDeleted(uint32_t character_id);
  [[nodiscard]] uint8_t world_id() const { return world_id_; }

 private:
  enum class WritePhase : uint8_t { kIdle, kWriting };
  void Submit(std::function<void()> action, bool from_client = false);
  void ScheduleFlush();
  void RebuildIndex();
  void AddAccountCharacter(uint32_t account_id, uint32_t character_id);
  void RemoveAccountCharacter(uint32_t account_id, uint32_t character_id);
  void MarkDirty(uint32_t character_id);
  void FlushWrites();
  void Notice(std::string_view text) const;
  [[nodiscard]] TowerRankMailbox* Channel(uint8_t channel_id) const;
  asio::io_context& context_;
  db::Database& database_;
  uint8_t world_id_;
  asio::steady_timer flush_timer_;
  WritePhase write_phase_ = WritePhase::kIdle;
  bool stopping_ = false;
  bool drain_failed_ = false;
  util::LoadGate load_gate_;
  std::atomic<size_t> posted_requests_ = 0;
  std::vector<TowerRankMailbox*> channels_;
  std::vector<db::TowerRankingRow> board_;
  std::unordered_map<uint32_t, size_t> index_by_character_;
  std::unordered_map<uint32_t, std::vector<uint32_t>> characters_by_account_;
  std::vector<uint32_t> dirty_;
  std::vector<uint32_t> deleted_;
  bool reset_pending_ = false;
  std::array<bool, std::to_underlying(TowerWorldFirst::kDorothyKill) + 1>
      firsts_taken_{};
};

using TowerRankServices = WorldServices<TowerRankService>;

// Each goes through the user's channel. False when the user has none
bool ReportTowerRun(const user::User& user, int32_t floor, uint32_t seconds);
// Sends LP 320 and LP 321 now, without the CP 334 gap
bool ShowTowerRank(const user::User& user);
bool ReportTowerWorldFirst(const user::User& user, TowerWorldFirst kind);
bool ResetTowerRank(const user::User& user);

}  // namespace lonems::world::tower_rank

#endif  // LONEMS_WORLD_TOWER_RANK_TOWER_RANK_H_
