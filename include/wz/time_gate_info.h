#ifndef LONEMS_WZ_TIME_GATE_INFO_H_
#define LONEMS_WZ_TIME_GATE_INFO_H_

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::wz {

class WzPackage;

// _IsEnabledVillage 0x1332090: state 3 passes a started or completed quest
inline constexpr int32_t kTimeGateQuestStartedOrCompleted = 3;
// _IsDowsingVillage 0x1332170: dowsing state -2 passes any quest state
inline constexpr int32_t kTimeGateDowsingAnyState = -2;

// TimeGateInfo::DowsingCondition, the village the dowsing rod points at
struct TimeGateDowsing {
  uint16_t quest_id = 0;
  std::string value;
  int32_t state = kTimeGateDowsingAnyState;
};

// Etc/TimeGate.img/<village>
struct TimeGateVillage {
  std::string key;
  std::string script;
  // No quest: the village is always open
  uint16_t quest_id = 0;
  int32_t quest_state = 0;
  std::string enable;
  std::string disable;
  TimeGateDowsing dowsing;
};

// CTimeGateCommon::Load 0xD92450
class TimeGateInfo {
 public:
  [[nodiscard]] static TimeGateInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const TimeGateInfo& Get();

  // CTimeGateCommon::GetInfo 0x1332390
  [[nodiscard]] const TimeGateVillage* GetInfo(std::string_view key) const;
  [[nodiscard]] std::span<const TimeGateVillage> villages() const {
    return villages_;
  }

 private:
  // Sorted by key
  std::vector<TimeGateVillage> villages_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_TIME_GATE_INFO_H_
