#ifndef LONEMS_WZ_SOUL_COLLECTION_INFO_H_
#define LONEMS_WZ_SOUL_COLLECTION_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// GW_SoulCollection::nSetSoul is a 32 bit set of filled slots
inline constexpr size_t kMaxSoulCollectionSlots = 32;
// CSoulCollectionInfo::GetSoulPostion 0xCED900 for no slot or a bad page
inline constexpr int32_t kNoSoulPosition = -1;

// soulList/<slot>: the two soul item ids that fill the slot
struct SoulCollectionSlot {
  int32_t item_id = 0;
  int32_t alternate_item_id = 0;
};

// Etc/SoulCollection.img/<page>
struct SoulCollectionPage {
  int32_t soul_skill = 0;
  // soulSkillH, 0 when the page has none
  int32_t soul_skill_h = 0;
  std::span<const SoulCollectionSlot> soul_list;
};

// CSoulCollectionInfo::LoadData 0xCEDBB0
class SoulCollectionInfo {
 public:
  [[nodiscard]] static SoulCollectionInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const SoulCollectionInfo& Get();

  SoulCollectionInfo(const SoulCollectionInfo&) = delete;
  SoulCollectionInfo& operator=(const SoulCollectionInfo&) = delete;
  SoulCollectionInfo(SoulCollectionInfo&&) noexcept = default;
  SoulCollectionInfo& operator=(SoulCollectionInfo&&) noexcept = default;
  ~SoulCollectionInfo() = default;

  [[nodiscard]] size_t page_count() const { return pages_.size(); }
  // CSoulCollectionInfo::GetSoulList 0xCED8D0's page, nullptr outside range
  [[nodiscard]] const SoulCollectionPage* GetPage(int32_t page) const;
  // CSoulCollectionInfo::GetSoulPostion 0xCED900, the Wizet spelling
  [[nodiscard]] int32_t GetSoulPostion(int32_t page, int32_t item_id) const;
  // CUISoulCollection::IsCompleteCollectionPage 0x126CFF0
  [[nodiscard]] bool IsCompleteCollectionPage(int32_t page,
                                              int32_t set_soul) const;
  [[nodiscard]] size_t slot_count() const { return slots_.size(); }

 private:
  SoulCollectionInfo() = default;

  std::vector<SoulCollectionPage> pages_;
  std::vector<SoulCollectionSlot> slots_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_SOUL_COLLECTION_INFO_H_
