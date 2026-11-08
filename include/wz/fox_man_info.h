#ifndef LONEMS_WZ_FOX_MAN_INFO_H_
#define LONEMS_WZ_FOX_MAN_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace lonems::wz {

class WzPackage;

// FoxManInfo::GetFoxManType 0x8B8C00: the KannaFox.img child index
enum class FoxManType : uint8_t {
  kDefault = 0,
  kRolePlaying = 1,
};
inline constexpr size_t kFoxManTypeCount = 2;

// CFoxManInfo::GetEvent 0x8B8C90 numbers, the CP 521 action set
enum class FoxManEvent : uint8_t {
  kHeal = 1,
  kFireBarrier = 2,
  kFoxBless = 3,
  kBind = 4,
  kLevelUp = 5,
  kDead = 6,
};
inline constexpr size_t kFoxManEventCount = 6;

// CFoxMan::CheckDemand 0x8B18A0 skips the HP test for a -1 condition
inline constexpr int32_t kNoFoxManHpCondition = -1;

// Etc.wz/KannaFox.img/<type>/Event/<event>, CFoxManInfo::Load 0x8B9590
struct FoxManActionSet {
  // 0 for an event that plays only an emotion
  int32_t skill_id = 0;
  // condition/remainHp: the HP % the owner must be at or below
  int32_t remain_hp = kNoFoxManHpCondition;
};

class FoxManInfo {
 public:
  [[nodiscard]] static FoxManInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const FoxManInfo& Get();

  // CFoxManInfo::GetActionSet by the GetEvent number, nullptr when absent
  [[nodiscard]] const FoxManActionSet* Find(FoxManType type,
                                            uint32_t event) const;
  [[nodiscard]] size_t action_set_count() const;

 private:
  std::array<std::array<std::optional<FoxManActionSet>, kFoxManEventCount>,
             kFoxManTypeCount>
      sets_{};
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_FOX_MAN_INFO_H_
