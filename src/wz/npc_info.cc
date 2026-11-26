#include "wz/npc_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/find.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

struct NpcImageEntry {
  std::string_view stem;
  WzProperty image;
};

// CNpcTemplate::RegisterNpc 0xB71910 reads actions from Npc/<info/link>.img
WzProperty ActionImage(const std::span<const NpcImageEntry> images,
                       const WzProperty image, const std::string_view link) {
  if (link.empty()) {
    return image;
  }
  const NpcImageEntry* linked =
      util::FindSorted(images, link, &NpcImageEntry::stem);
  return linked != nullptr ? linked->image : image;
}

}  // namespace

NpcInfo NpcInfo::Load(const WzPackage& npc_wz) {
  NpcInfo info;
  const WzProperty root = npc_wz.root();
  std::vector<NpcImageEntry> images;
  images.reserve(root.child_count());
  for (const WzProperty image : root) {
    const std::string_view name = image.name();
    if (name.ends_with(".img")) {
      images.push_back(
          {.stem = name.substr(0, name.size() - 4), .image = image});
    }
  }
  std::ranges::stable_sort(images, {}, &NpcImageEntry::stem);
  std::vector<std::pair<size_t, size_t>> script_ranges;
  for (const WzProperty image : root) {
    const std::optional<int32_t> template_id = ParseImageId(image.name());
    if (!template_id) {
      continue;
    }
    NpcTemplate npc;
    npc.template_id_ = *template_id;
    npc.property_ = image;
    const WzProperty npc_info = image["info"];
    npc.move_ = static_cast<bool>(
        ActionImage(images, image, npc_info["link"].GetString())["move"]);
#define LONEMS_NPC_LOAD(accessor, key) \
  npc.accessor##_ = npc_info.GetInt(key, 0);
    LONEMS_NPC_INFO_INTS(LONEMS_NPC_LOAD)
#undef LONEMS_NPC_LOAD
#define LONEMS_NPC_LOAD(accessor, key) \
  npc.accessor##_ = npc_info[key].GetString();
    LONEMS_NPC_INFO_STRINGS(LONEMS_NPC_LOAD)
#undef LONEMS_NPC_LOAD
    const size_t first = info.scripts_.size();
    for (const WzProperty script : npc_info["script"]) {
      if (script.type() != WzNodeType::kDirectory) {
        continue;
      }
      info.scripts_.push_back({.script = script["script"].GetString(),
                               .start = script.GetInt("start", 0),
                               .end = script.GetInt("end", 0)});
    }
    script_ranges.emplace_back(first, info.scripts_.size() - first);
    info.npcs_.push_back(npc);
  }
  for (size_t i = 0; i < info.npcs_.size(); ++i) {
    info.npcs_[i].scripts_ =
        std::span(info.scripts_)
            .subspan(script_ranges[i].first, script_ranges[i].second);
  }
  std::ranges::sort(info.npcs_, {}, &NpcTemplate::template_id_);
  for (size_t i = 0; i + 1 < info.npcs_.size(); ++i) {
    if (info.npcs_[i].template_id_ == info.npcs_[i + 1].template_id_) {
      throw std::runtime_error(std::format("Npc.wz npc {} appears twice",
                                           info.npcs_[i].template_id_));
    }
  }
  return info;
}

const NpcTemplate* NpcInfo::GetNpcTemplate(const int32_t template_id) const {
  return util::FindSorted(npcs_, template_id, &NpcTemplate::template_id_);
}

const NpcInfo& NpcInfo::Get() { return GameData::Get().npc_info(); }

}  // namespace lonems::wz
