#ifndef LONEMS_WZ_P_QUEST_INFO_H_
#define LONEMS_WZ_P_QUEST_INFO_H_

#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// LoadPartyQuestInfo 0xC06570 buttonCode default: no slide menu button
inline constexpr int32_t kNoPartyQuestButton = -1;

// CQuestMan::LoadPartyQuestInfo 0xC06570, Quest.wz/PQuest.img/<quest>/info
struct PQInfo {
  int32_t quest_id = 0;
  int32_t member_min = 1;
  int32_t member_max = 6;
  int32_t level_min = 1;
  // 0 sets no upper bound
  int32_t level_max = 0;
  int32_t recommendation_level_min = 1;
  int32_t recommendation_level_max = 250;
  // Seconds, 0 when the quest sets none
  int32_t time_out = 0;
  // The quest whose QR holds today's entry count, 0 for none
  uint16_t daily_challenge = 0;
  // UI/UIWindow2.img/SlideMenu/0/BtMain/<code>
  int32_t button_code = kNoPartyQuestButton;
};

// CQuestMan::LoadPartyQuestInfo 0xC13B0B keeps only quests with an info node
class PQuestInfo {
 public:
  [[nodiscard]] static PQuestInfo Load(const WzPackage& quest_wz);
  [[nodiscard]] static const PQuestInfo& Get();

  // CQuestMan::GetPartyQuestInfo 0xBF6BB0
  [[nodiscard]] const PQInfo* GetPartyQuestInfo(int32_t quest_id) const;
  // CQuestMan::GetPartyQuestInfoByButton 0xBFC2F0, the lowest quest id wins
  [[nodiscard]] const PQInfo* GetPartyQuestInfoByButton(
      int32_t button_code) const;
  [[nodiscard]] std::span<const PQInfo> infos() const { return infos_; }

 private:
  // Sorted by quest id
  std::vector<PQInfo> infos_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_P_QUEST_INFO_H_
