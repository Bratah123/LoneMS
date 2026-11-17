#include "wz/p_quest_info.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// LoadPartyQuestInfo 0xC06570 get_int32 defaults
constexpr int32_t kDefaultMemberMin = 1;
constexpr int32_t kDefaultMemberMax = 6;
constexpr int32_t kDefaultLevelMin = 1;
constexpr int32_t kDefaultLevelMax = 0;
constexpr int32_t kDefaultRecommendationLevelMin = 1;
constexpr int32_t kDefaultRecommendationLevelMax = 250;
constexpr int32_t kDefaultTimeOut = 0;
constexpr int32_t kNoDailyChallenge = 0;

}  // namespace

PQuestInfo PQuestInfo::Load(const WzPackage& quest_wz) {
  PQuestInfo info;
  for (const WzProperty quest : quest_wz.root()["PQuest.img"]) {
    const WzProperty data = quest["info"];
    const std::optional<int32_t> quest_id = util::ParseInt32(quest.name());
    if (!data || !quest_id) {
      continue;
    }
    const int32_t daily = data.GetInt("dailyChallenge", kNoDailyChallenge);
    info.infos_.push_back(
        {.quest_id = *quest_id,
         .member_min = data.GetInt("memberMin", kDefaultMemberMin),
         .member_max = data.GetInt("memberMax", kDefaultMemberMax),
         .level_min = data.GetInt("levelMin", kDefaultLevelMin),
         .level_max = data.GetInt("levelMax", kDefaultLevelMax),
         .recommendation_level_min = data.GetInt(
             "recommendationLevelMin", kDefaultRecommendationLevelMin),
         .recommendation_level_max = data.GetInt(
             "recommendationLevelMax", kDefaultRecommendationLevelMax),
         .time_out = data.GetInt("timeOut", kDefaultTimeOut),
         .daily_challenge = std::in_range<uint16_t>(daily)
                                ? static_cast<uint16_t>(daily)
                                : uint16_t{0},
         .button_code = data.GetInt("buttonCode", kNoPartyQuestButton)});
  }
  std::ranges::sort(info.infos_, {}, &PQInfo::quest_id);
  info.infos_.shrink_to_fit();
  return info;
}

const PQuestInfo& PQuestInfo::Get() { return GameData::Get().p_quest_info(); }

const PQInfo* PQuestInfo::GetPartyQuestInfo(const int32_t quest_id) const {
  const auto found =
      std::ranges::lower_bound(infos_, quest_id, {}, &PQInfo::quest_id);
  return found != infos_.end() && found->quest_id == quest_id ? &*found
                                                              : nullptr;
}

const PQInfo* PQuestInfo::GetPartyQuestInfoByButton(
    const int32_t button_code) const {
  if (button_code == kNoPartyQuestButton) {
    return nullptr;
  }
  const auto found =
      std::ranges::find(infos_, button_code, &PQInfo::button_code);
  return found != infos_.end() ? &*found : nullptr;
}

}  // namespace lonems::wz
