#ifndef LONEMS_WZ_WAITING_LINES_BOSS_INFO_H_
#define LONEMS_WZ_WAITING_LINES_BOSS_INFO_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::wz {

class WzPackage;

// WaitingLinesBossGradeInfo::GetWaitingQueueType 0x1615380 by waitingType
enum class WaitingQueueType : uint32_t {
  kEvent = 1,
  kBoss = 2,
};

// GetAllowedQuest 0x16174E0: "2" asks for a completed quest, else the value
inline constexpr std::string_view kQuestDemandComplete = "2";
// WaitingLinesBossGradeInfo::LoadData 0x16183A0 levelMax default
inline constexpr int32_t kWaitingLinesDefaultLevelMax = 250;

// BossParty.img/<boss>/<grade>/QuestDamand/<quest id> = state
struct WaitingLinesQuestIdState {
  uint16_t quest_id = 0;
  std::string state;
};

// QuestDamand/Except/<job / 100>: replaces the demand for that job group
struct WaitingLinesExceptJobQuest {
  int32_t job_category = 0;
  std::span<const WaitingLinesQuestIdState> quests;
};

// Etc.wz/BossParty.img/<boss>/<grade>
struct WaitingLinesBossGradeInfo {
  int32_t boss_index = 0;
  int32_t difficulty = 0;
  int32_t level_min = 0;
  int32_t level_max = kWaitingLinesDefaultLevelMax;
  uint32_t waiting_queue_id = 0;
  std::optional<WaitingQueueType> waiting_queue_type;
  int32_t req_item = 0;
  std::span<const WaitingLinesQuestIdState> demand_quests;
  std::span<const WaitingLinesExceptJobQuest> except_job_quests;

  // WaitingLinesBossGradeInfo::IsAllowedLevel 0x1615050
  [[nodiscard]] bool IsAllowedLevel(const int32_t level) const {
    return level >= level_min && level <= level_max;
  }
  // The Except list of the job group when it has one, else QuestDamand
  [[nodiscard]] std::span<const WaitingLinesQuestIdState> DemandQuestsFor(
      int32_t job) const;
};

// Etc.wz/BossParty.img/<boss>
struct WaitingLinesBoss {
  int32_t boss_index = 0;
  std::string name;
  std::span<const WaitingLinesBossGradeInfo> grades;
};

// CWaitingLinesBossMan::LoadBossWaitLineInfo 0x16198D0, the Boss tab data
class WaitingLinesBossInfo {
 public:
  [[nodiscard]] static WaitingLinesBossInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const WaitingLinesBossInfo& Get();

  // CWaitingLinesBossMan::GetBossCon 0x16157C0, by the difficulty value
  [[nodiscard]] const WaitingLinesBossGradeInfo* GetBossCon(
      int32_t boss_index, int32_t difficulty) const;
  [[nodiscard]] const WaitingLinesBossGradeInfo*
  GetBossGradeInfoByWaitingQueueID(uint32_t waiting_queue_id) const;
  [[nodiscard]] const WaitingLinesBoss* GetBossInfo(int32_t boss_index) const;
  [[nodiscard]] std::span<const WaitingLinesBoss> bosses() const {
    return bosses_;
  }
  [[nodiscard]] std::span<const WaitingLinesBossGradeInfo> grades() const {
    return grades_;
  }

 private:
  // Sorted by boss index
  std::vector<WaitingLinesBoss> bosses_;
  // Sorted by boss index, then difficulty
  std::vector<WaitingLinesBossGradeInfo> grades_;
  std::vector<WaitingLinesExceptJobQuest> excepts_;
  std::vector<WaitingLinesQuestIdState> quests_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_WAITING_LINES_BOSS_INFO_H_
