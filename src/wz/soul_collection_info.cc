#include "wz/soul_collection_info.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_loader.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr std::string_view kSoulCollectionImage = "SoulCollection.img";
constexpr std::string_view kSoulSkillKey = "soulSkill";
constexpr std::string_view kSoulSkillHKey = "soulSkillH";
constexpr std::string_view kSoulListKey = "soulList";
constexpr std::string_view kSlotItemKey = "0";
constexpr std::string_view kSlotAlternateItemKey = "1";
// Pages past this are not read, the client's tabs show four
constexpr int32_t kMaxSoulCollectionPages = 64;

}  // namespace

SoulCollectionInfo SoulCollectionInfo::Load(const WzPackage& etc_wz) {
  SoulCollectionInfo info;
  std::vector<Range> ranges;
  for (const WzProperty node : etc_wz.root()[kSoulCollectionImage]) {
    const std::optional<int32_t> page = util::ParseInt32(node.name());
    if (!page || *page < 0 || *page >= kMaxSoulCollectionPages) {
      continue;
    }
    const auto index = static_cast<size_t>(*page);
    if (index >= info.pages_.size()) {
      info.pages_.resize(index + 1);
      ranges.resize(index + 1);
    }
    SoulCollectionPage& entry = info.pages_[index];
    entry.soul_skill = node.GetInt(kSoulSkillKey, 0);
    entry.soul_skill_h = node.GetInt(kSoulSkillHKey, 0);
    const size_t first = info.slots_.size();
    const WzProperty list = node[kSoulListKey];
    for (uint32_t slot = 0; slot < list.child_count(); ++slot) {
      const WzProperty pair = list[std::to_string(slot)];
      if (!pair) {
        break;
      }
      if (slot >= kMaxSoulCollectionSlots) {
        util::LogWarn("[Wz] SoulCollection page {} slot {} dropped: over {}",
                      *page, slot, kMaxSoulCollectionSlots);
        break;
      }
      info.slots_.push_back(
          {.item_id = pair.GetInt(kSlotItemKey, 0),
           .alternate_item_id = pair.GetInt(kSlotAlternateItemKey, 0)});
    }
    ranges[index] = {.offset = first, .count = info.slots_.size() - first};
  }
  info.slots_.shrink_to_fit();
  info.pages_.shrink_to_fit();
  for (size_t i = 0; i < info.pages_.size(); ++i) {
    info.pages_[i].soul_list =
        std::span(info.slots_).subspan(ranges[i].offset, ranges[i].count);
  }
  return info;
}

const SoulCollectionInfo& SoulCollectionInfo::Get() {
  return GameData::Get().soul_collection_info();
}

const SoulCollectionPage* SoulCollectionInfo::GetPage(
    const int32_t page) const {
  if (page < 0 || std::cmp_greater_equal(page, pages_.size())) {
    return nullptr;
  }
  return &pages_[static_cast<size_t>(page)];
}

int32_t SoulCollectionInfo::GetSoulPostion(const int32_t page,
                                           const int32_t item_id) const {
  const SoulCollectionPage* entry = GetPage(page);
  if (entry == nullptr) {
    return kNoSoulPosition;
  }
  for (size_t slot = 0; slot < entry->soul_list.size(); ++slot) {
    const SoulCollectionSlot& pair = entry->soul_list[slot];
    if (pair.item_id == item_id || pair.alternate_item_id == item_id) {
      return static_cast<int32_t>(slot);
    }
  }
  return kNoSoulPosition;
}

bool SoulCollectionInfo::IsCompleteCollectionPage(
    const int32_t page, const int32_t set_soul) const {
  const SoulCollectionPage* entry = GetPage(page);
  if (entry == nullptr || entry->soul_list.empty()) {
    return false;
  }
  const size_t slots = entry->soul_list.size();
  const uint32_t full = slots >= kMaxSoulCollectionSlots
                            ? ~uint32_t{0}
                            : (uint32_t{1} << slots) - 1;
  return std::bit_cast<uint32_t>(set_soul) == full;
}

}  // namespace lonems::wz
