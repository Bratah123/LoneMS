#ifndef LONEMS_WORLD_DOJANG_DOJANG_RANKING_H_
#define LONEMS_WORLD_DOJANG_DOJANG_RANKING_H_

#include <asio/io_context.hpp>
#include <asio/steady_timer.hpp>
#include <asio/system_timer.hpp>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "db/database.h"
#include "db/dojang_ranking_repository.h"
#include "util/load_gate.h"

namespace lonems::world::dojang {

inline constexpr size_t kDojangRankingListSize = 50;

struct DojangRanker {
  uint16_t rank = 0;
  std::string name;
  uint32_t seconds = 0;
};

class DojangRankingMailbox {
 public:
  DojangRankingMailbox() = default;
  DojangRankingMailbox(const DojangRankingMailbox&) = delete;
  DojangRankingMailbox& operator=(const DojangRankingMailbox&) = delete;
  DojangRankingMailbox(DojangRankingMailbox&&) = delete;
  DojangRankingMailbox& operator=(DojangRankingMailbox&&) = delete;
  virtual ~DojangRankingMailbox() = default;
  virtual void PostDojangRanking(uint32_t character_id,
                                 std::vector<DojangRanker> rows) = 0;
  virtual void PostDojangWeekResult(uint32_t character_id, int32_t week,
                                    uint32_t place) = 0;
  virtual void PostDojangNotice(std::string text) = 0;
};

class DojangRankingService {
 public:
  DojangRankingService(asio::io_context& context, db::Database& database,
                       uint8_t world_id);
  void RegisterChannel(uint8_t channel_id, DojangRankingMailbox& channel);
  void Start();
  void Drain();
  void ShowRanking(uint8_t channel_id, uint32_t character_id, std::string name);
  void ReportClear(uint32_t character_id, std::string name, uint32_t seconds,
                   int64_t cleared_at);
  void ForceReset();
  void OnUserEnter(uint8_t channel_id, uint32_t character_id);
  void OnUserLeave(uint8_t channel_id, uint32_t character_id);
  void OnCharacterDeleted(uint32_t character_id);
  [[nodiscard]] uint8_t world_id() const { return world_id_; }

 private:
  enum class WritePhase : uint8_t { kIdle, kWriting, kRetry };
  void Submit(int64_t at, std::function<void()> action,
              bool from_dialog = false);
  void ScheduleMidnight();
  void AdvanceDay(int64_t day);
  void ResetWeek(int32_t week);
  void RememberWrite(const db::DojangRankingRow& row);
  void FlushWrites();
  void DeliverPlace(uint32_t character_id, uint8_t channel_id) const;
  void Notice(std::string_view text) const;
  asio::io_context& context_;
  db::Database& database_;
  uint8_t world_id_;
  asio::system_timer timer_;
  asio::steady_timer retry_timer_;
  WritePhase write_phase_ = WritePhase::kIdle;
  bool stopping_ = false;
  util::LoadGate load_gate_;
  std::atomic<size_t> posted_shows_ = 0;
  int64_t day_ = 0;
  int32_t week_ = 0;
  int32_t week_offset_ = 0;
  int32_t published_week_ = 0;
  std::vector<DojangRankingMailbox*> channels_;
  std::unordered_map<uint32_t, uint8_t> online_;
  std::vector<db::DojangRankingRow> board_;
  std::vector<db::DojangRankingRow> pending_writes_;
  std::unordered_map<uint32_t, uint32_t> last_places_;
};

class DojangRankingServices {
 public:
  void Add(asio::io_context& context, db::Database& database, uint8_t world_id);
  [[nodiscard]] DojangRankingService* Find(uint8_t world_id) const;
  void Start();
  void Drain();

 private:
  std::vector<std::unique_ptr<DojangRankingService>> services_;
};

}  // namespace lonems::world::dojang

#endif  // LONEMS_WORLD_DOJANG_DOJANG_RANKING_H_
