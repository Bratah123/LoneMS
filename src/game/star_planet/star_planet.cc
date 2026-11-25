#include "game/star_planet/star_planet.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <limits>
#include <ranges>
#include <utility>

#include "game/character/timed_record.h"
#include "util/time.h"

namespace lonems::game::star_planet {

namespace {

namespace sp = constants;

[[nodiscard]] uint32_t ElapsedSince(const int64_t then, const int64_t now) {
  return now > then ? static_cast<uint32_t>(std::min<int64_t>(
                          now - then, std::numeric_limits<uint32_t>::max()))
                    : 0;
}

// Util::FTDateTimeFromScriptStr 0xD937F0 sscanf "%02d/%02d/%02d/%02d/%02d"
[[nodiscard]] std::string ScriptDateTime(const int64_t unix_millis) {
  constexpr int32_t kScriptDateCentury = 100;
  const auto at = std::chrono::sys_time<std::chrono::milliseconds>(
      std::chrono::milliseconds(unix_millis));
  const auto day = std::chrono::floor<std::chrono::days>(at);
  const std::chrono::year_month_day date{day};
  const std::chrono::hh_mm_ss time{
      std::chrono::floor<std::chrono::minutes>(at - day)};
  return std::format("{:02}/{:02}/{:02}/{:02}/{:02}",
                     static_cast<int32_t>(date.year()) % kScriptDateCentury,
                     static_cast<uint32_t>(date.month()),
                     static_cast<uint32_t>(date.day()), time.hours().count(),
                     time.minutes().count());
}

// QuestEx 43611 handicap, read by CStarPlanetMatchingMan::OnError code 14
[[nodiscard]] std::string PenaltyDateTime(const int64_t unix_millis) {
  const auto at = std::chrono::sys_time<std::chrono::milliseconds>(
      std::chrono::milliseconds(unix_millis));
  const auto day = std::chrono::floor<std::chrono::days>(at);
  const std::chrono::year_month_day date{day};
  const std::chrono::hh_mm_ss time{
      std::chrono::floor<std::chrono::seconds>(at - day)};
  return std::format(
      "{:04}/{:02}/{:02} {:02}:{:02}:{:02}", static_cast<int32_t>(date.year()),
      static_cast<uint32_t>(date.month()), static_cast<uint32_t>(date.day()),
      time.hours().count(), time.minutes().count(), time.seconds().count());
}

const character::StarPlanetRecord kZeroStarPlanetRecord{};

}  // namespace

std::string_view StarPlanetBoardRow::name_view() const {
  const auto* const end = std::ranges::find(name, '\0');
  return {name.data(), static_cast<size_t>(std::distance(name.begin(), end))};
}

int32_t StarPlanetBoard::RankOf(const size_t index,
                                const uint32_t character_id) const {
  if (index >= by_character.size()) {
    return 0;
  }
  const auto& refs = by_character[index];
  const auto found = std::ranges::lower_bound(refs, character_id, {},
                                              &StarPlanetRankRef::character_id);
  return found != refs.end() && found->character_id == character_id
             ? found->rank
             : 0;
}

int32_t StarPlanetBoard::RankedCount(const size_t index) const {
  return index < rows.size() ? static_cast<int32_t>(rows[index].size()) : 0;
}

const StarPlanetBoardRow* StarPlanetBoard::FindRow(
    const size_t index, const uint32_t character_id) const {
  const int32_t rank = RankOf(index, character_id);
  if (rank <= 0 || static_cast<size_t>(rank) > rows[index].size()) {
    return nullptr;
  }
  return &rows[index][static_cast<size_t>(rank) - 1];
}

const StarPlanetShiningStar* StarPlanetBoard::FindShiningStar(
    const uint32_t character_id) const {
  const auto found = std::ranges::lower_bound(
      shining_stars, character_id, {}, &StarPlanetShiningStar::character_id);
  return found != shining_stars.end() && found->character_id == character_id
             ? &*found
             : nullptr;
}

void StarPlanetBoard::Index() {
  for (size_t index = 0; index < rows.size(); ++index) {
    auto& list = rows[index];
    std::ranges::sort(
        list, [](const StarPlanetBoardRow& a, const StarPlanetBoardRow& b) {
          if (a.point != b.point) {
            return a.point > b.point;
          }
          return a.character_id < b.character_id;
        });
    auto& refs = by_character[index];
    refs.clear();
    refs.reserve(list.size());
    for (size_t i = 0; i < list.size(); ++i) {
      list[i].rank = static_cast<int32_t>(i + 1);
      refs.push_back(
          {.character_id = list[i].character_id, .rank = list[i].rank});
    }
    std::ranges::sort(refs, {}, &StarPlanetRankRef::character_id);
  }
  std::ranges::sort(shining_stars, {}, &StarPlanetShiningStar::character_id);
}

int32_t GradeOfStarPoint(const int32_t star_point) {
  int32_t grade = 0;
  for (size_t i = 0; i < sp::kStarPlanetGradeThresholds.size(); ++i) {
    if (star_point >= sp::kStarPlanetGradeThresholds[i]) {
      grade = static_cast<int32_t>(i);
    }
  }
  return grade;
}

bool IsShiningStar(const character::StarPlanetRecord& record,
                   const int64_t now) {
  return record.shining_star_expire > now;
}

int32_t GradeOf(const character::StarPlanetRecord& record, const int64_t now) {
  return IsShiningStar(record, now) ? sp::kStarPlanetShiningStarGrade
                                    : GradeOfStarPoint(record.star_point);
}

int32_t RetentionNeed(const int32_t grade) {
  if (grade < sp::kStarPlanetRetentionMinGrade ||
      static_cast<size_t>(grade) >= sp::kStarPlanetGradeThresholds.size()) {
    return 0;
  }
  const auto step = static_cast<size_t>(grade);
  return sp::kStarPlanetGradeThresholds[step] -
         sp::kStarPlanetGradeThresholds[step - 1];
}

int32_t RetentionRemaining(const character::StarPlanetRecord& record) {
  const int32_t need = RetentionNeed(GradeOfStarPoint(record.star_point));
  return std::max(0, need - record.round_star_point);
}

int32_t SettleStarPoint(const int32_t star_point,
                        const int32_t round_star_point) {
  const int32_t need = RetentionNeed(GradeOfStarPoint(star_point));
  const int32_t shortfall = std::max(0, need - round_star_point);
  return std::clamp(star_point - shortfall, 0, sp::kStarPointSettleCap);
}

const character::StarPlanetRecord& StarPlanetRecordOf(
    const character::CharacterRecords& records) {
  return records.star_planet_records.empty()
             ? kZeroStarPlanetRecord
             : records.star_planet_records.front();
}

character::StarPlanetRecord& MutableStarPlanetRecord(
    character::CharacterRecords& records) {
  if (records.star_planet_records.empty()) {
    records.star_planet_records.emplace_back();
  }
  return records.star_planet_records.front();
}

const character::StarPlanetGameRecord* FindStarPlanetGame(
    const character::CharacterRecords& records, const StarPlanetMiniGame game) {
  const auto id = std::to_underlying(game);
  const auto found = std::ranges::find(
      records.star_planet_games, id, &character::StarPlanetGameRecord::game_id);
  return found != records.star_planet_games.end() ? &*found : nullptr;
}

character::StarPlanetGameRecord& MutableStarPlanetGame(
    character::CharacterRecords& records, const StarPlanetMiniGame game) {
  const auto id = std::to_underlying(game);
  const auto found = std::ranges::find(
      records.star_planet_games, id, &character::StarPlanetGameRecord::game_id);
  if (found != records.star_planet_games.end()) {
    return *found;
  }
  return records.star_planet_games.emplace_back(
      character::StarPlanetGameRecord{.game_id = id});
}

int32_t PointOf(const character::CharacterRecords& records,
                const size_t index) {
  if (index == sp::kStarPlanetRankIndexTotal) {
    return StarPlanetRecordOf(records).star_point;
  }
  const auto game = sp::ToStarPlanetMiniGame(static_cast<int32_t>(index));
  if (!game) {
    return 0;
  }
  const character::StarPlanetGameRecord* record =
      FindStarPlanetGame(records, *game);
  return record != nullptr ? record->rank_score : 0;
}

void StarPlanetRank::Encode(net::OutPacket& packet) const {
  packet.Encode1(present ? 1 : 0);
  if (!present) {
    return;
  }
  packet.Encode4(static_cast<uint32_t>(round_id));
  packet.Encode1(index);
  const auto encode_entry = [&packet](const Entry& entry) {
    packet.Encode4(static_cast<uint32_t>(entry.point));
    packet.Encode4(static_cast<uint32_t>(entry.ranking));
    packet.Encode4(entry.elapsed_ms);
  };
  if (index >= sp::kStarPlanetRankAll) {
    for (const Entry& entry : entries) {
      encode_entry(entry);
    }
  } else {
    encode_entry(entries[index]);
  }
  packet.Encode8(static_cast<uint64_t>(shining_star_expired_time));
  packet.Encode4(static_cast<uint32_t>(shining_star_picked_count));
  packet.Encode4(static_cast<uint32_t>(round_star_point));
}

StarPlanetRank MakeStarPlanetRank(const character::CharacterRecords& records,
                                  const StarPlanetBoard* board,
                                  const uint32_t character_id,
                                  const int64_t now, const uint8_t index) {
  StarPlanetRank rank;
  if (board == nullptr) {
    return rank;
  }
  const character::StarPlanetRecord& record = StarPlanetRecordOf(records);
  rank.present = true;
  rank.round_id = board->round_id;
  rank.index = std::min(index, sp::kStarPlanetRankAll);
  const uint32_t elapsed = ElapsedSince(board->published_at, now);
  for (size_t i = 0; i < rank.entries.size(); ++i) {
    rank.entries[i] = {.point = PointOf(records, i),
                       .ranking = board->RankOf(i, character_id),
                       .elapsed_ms = elapsed};
  }
  rank.shining_star_expired_time = util::ToFileTime(record.shining_star_expire);
  rank.shining_star_picked_count = record.shining_star_count;
  rank.round_star_point = RetentionRemaining(record);
  return rank;
}

void EncodeStarPlanetRoundInfo(net::OutPacket& packet,
                               const StarPlanetBoard* board) {
  packet.Encode1(board != nullptr ? 1 : 0);
  if (board == nullptr) {
    return;
  }
  packet.Encode4(static_cast<uint32_t>(board->round_id));
  packet.Encode1(std::to_underlying(StarPlanetRoundState::kPlayGame));
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(board->round_end)));
}

std::string StarPlanetPointQuestEx(const character::CharacterRecords& records) {
  std::string text;
  for (size_t i = 0; i < sp::kStarPlanetRankIndexCount; ++i) {
    std::format_to(std::back_inserter(text), "{}={};", i, PointOf(records, i));
  }
  std::format_to(std::back_inserter(text), "RSP={}",
                 RetentionRemaining(StarPlanetRecordOf(records)));
  return text;
}

std::string ShiningStarQuestEx(const character::StarPlanetRecord& record) {
  return std::format("SSDT={};SSUI={};SSRS={};RK={}",
                     ScriptDateTime(record.shining_star_expire),
                     record.notice_pending != 0 ? 1 : 0, record.notice_type,
                     record.notice_rank);
}

std::string MatchingPenaltyQuestEx(const character::StarPlanetRecord& record) {
  return std::format("handicap={};sec={}",
                     PenaltyDateTime(record.matching_penalty_until),
                     record.matching_penalty_seconds);
}

std::string HighScoreQuestEx(const character::CharacterRecords& records) {
  std::string text;
  for (const StarPlanetMiniGame game : sp::kStarPlanetMiniGames) {
    const character::StarPlanetGameRecord* record =
        FindStarPlanetGame(records, game);
    if (!text.empty()) {
      text.push_back(';');
    }
    std::format_to(std::back_inserter(text), "{}={}", std::to_underlying(game),
                   record != nullptr ? record->high_score : 0);
  }
  return text;
}

int32_t StarPlanetDay(const int64_t unix_millis) {
  return character::TimedRecordPeriodIndex(
      character::TimedRecordPeriod::kDay,
      util::SystemTimeFromUnixMillis(unix_millis));
}

std::string StarPlanetScriptDate(const int64_t unix_millis) {
  return ScriptDateTime(unix_millis);
}

}  // namespace lonems::game::star_planet
