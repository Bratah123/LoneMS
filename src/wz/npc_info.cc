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

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

std::optional<int32_t> ParseImageId(std::string_view name) {
  if (!name.ends_with(".img")) {
    return std::nullopt;
  }
  name.remove_suffix(4);
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(name.data(), name.data() + name.size(), value);
  if (error != std::errc{} || end != name.data() + name.size()) {
    return std::nullopt;
  }
  return value;
}

// CNpcTemplate::RegisterNpc 0xB71910 reads actions from Npc/<info/link>.img
WzProperty ActionImage(const WzPackage& npc_wz, const WzProperty image) {
  const std::string_view link = image["info"]["link"].GetString();
  if (link.empty()) {
    return image;
  }
  const WzProperty linked = npc_wz.root()[std::string(link) + ".img"];
  return linked ? linked : image;
}

}  // namespace

NpcInfo NpcInfo::Load(const WzPackage& npc_wz) {
  NpcInfo info;
  std::vector<std::pair<size_t, size_t>> script_ranges;
  for (const WzProperty image : npc_wz.root()) {
    const std::optional<int32_t> template_id = ParseImageId(image.name());
    if (!template_id) {
      continue;
    }
    NpcTemplate npc;
    npc.template_id_ = *template_id;
    npc.property_ = image;
    const WzProperty npc_info = image["info"];
    npc.move_ = static_cast<bool>(ActionImage(npc_wz, image)["move"]);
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
  const auto found = std::ranges::lower_bound(npcs_, template_id, {},
                                              &NpcTemplate::template_id_);
  return found != npcs_.end() && found->template_id_ == template_id ? &*found
                                                                    : nullptr;
}

const NpcInfo& NpcInfo::Get() { return GameData::Get().npc_info(); }

}  // namespace lonems::wz
