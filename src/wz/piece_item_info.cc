#include "wz/piece_item_info.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "util/find.h"
#include "util/log.h"
#include "wz/game_data.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

PieceItemInfo PieceItemInfo::Load(const WzPackage& etc_wz) {
  PieceItemInfo info;
  std::vector<Range> ranges;
  for (const WzProperty entry : etc_wz.root()["PieceItemInfo.img"]) {
    const int32_t reward_item_id = entry.GetInt("rewardItemID", 0);
    const size_t first = info.piece_item_ids_.size();
    for (const WzProperty piece : entry["PieceItemID"]) {
      if (const int32_t item_id = piece.GetInt(0); item_id > 0) {
        info.piece_item_ids_.push_back(item_id);
      }
    }
    const size_t count = info.piece_item_ids_.size() - first;
    if (reward_item_id <= 0 || count == 0) {
      util::LogWarn("[WZ] PieceItemInfo {} has no reward or no piece, skipped",
                    entry.name());
      info.piece_item_ids_.resize(first);
      continue;
    }
    info.entries_.push_back({.reward_item_id = reward_item_id,
                             .complete_count = entry.GetInt("completeCount", 0),
                             .piece_item_ids = {}});
    ranges.push_back({.offset = first, .count = count});
  }
  info.piece_item_ids_.shrink_to_fit();
  for (size_t index = 0; index < info.entries_.size(); ++index) {
    info.entries_[index].piece_item_ids =
        Slice(info.piece_item_ids_, ranges[index]);
  }
  std::ranges::stable_sort(info.entries_, {}, &PieceItem::reward_item_id);
  const auto [duplicates, end] =
      std::ranges::unique(info.entries_, {}, &PieceItem::reward_item_id);
  if (duplicates != end) {
    util::LogWarn("[WZ] PieceItemInfo lists a reward twice, the first is kept");
    info.entries_.erase(duplicates, end);
  }
  info.entries_.shrink_to_fit();
  return info;
}

const PieceItemInfo& PieceItemInfo::Get() {
  return GameData::Get().piece_item_info();
}

const PieceItem* PieceItemInfo::Find(const int32_t reward_item_id) const {
  return util::FindSorted(entries_, reward_item_id, &PieceItem::reward_item_id);
}

}  // namespace lonems::wz
