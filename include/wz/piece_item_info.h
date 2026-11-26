#ifndef LONEMS_WZ_PIECE_ITEM_INFO_H_
#define LONEMS_WZ_PIECE_ITEM_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

// CItemInfo::PIECEITEMINFO, one Etc/PieceItemInfo.img entry
struct PieceItem {
  int32_t reward_item_id = 0;
  int32_t complete_count = 0;
  std::span<const int32_t> piece_item_ids;
};

// CItemInfo::RegisterPieceItemInfo 0x999BE0, keyed by rewardItemID
class PieceItemInfo {
 public:
  [[nodiscard]] static PieceItemInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const PieceItemInfo& Get();

  [[nodiscard]] const PieceItem* Find(int32_t reward_item_id) const;
  [[nodiscard]] std::span<const PieceItem> entries() const { return entries_; }

 private:
  std::vector<PieceItem> entries_;
  std::vector<int32_t> piece_item_ids_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_PIECE_ITEM_INFO_H_
