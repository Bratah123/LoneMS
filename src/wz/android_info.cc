#include "wz/android_info.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// A cap on each costume list, the longest in Etc.wz holds 40
constexpr size_t kMaxCostumeEntries = 256;

std::optional<int32_t> ParseImageId(std::string_view name) {
  if (!name.ends_with(".img")) {
    return std::nullopt;
  }
  name.remove_suffix(4);
  return util::ParseInt32(name);
}

std::pair<uint32_t, uint16_t> AppendIds(const WzProperty list,
                                        std::vector<int32_t>& ids) {
  const auto offset = static_cast<uint32_t>(ids.size());
  uint16_t count = 0;
  for (const WzProperty entry : list) {
    const int32_t id = entry.GetInt(0);
    if (id <= 0 || count >= kMaxCostumeEntries) {
      continue;
    }
    ids.push_back(id);
    ++count;
  }
  return {offset, count};
}

}  // namespace

AndroidInfo AndroidInfo::Load(const WzPackage& etc_wz) {
  AndroidInfo info;
  info.index_.fill(kNoTemplate);
  for (const WzProperty image : etc_wz.root()["Android"]) {
    const std::optional<int32_t> id = ParseImageId(image.name());
    if (!id || !std::in_range<uint8_t>(*id) ||
        info.templates_.size() >= kNoTemplate) {
      continue;
    }
    AndroidTemplate android{
        .template_id = static_cast<uint8_t>(*id),
        .gender = static_cast<uint8_t>(image["info"].GetInt("gender", 0))};
    const WzProperty costume = image["costume"];
    std::tie(android.skin_offset, android.skin_count) =
        AppendIds(costume["skin"], info.ids_);
    std::tie(android.hair_offset, android.hair_count) =
        AppendIds(costume["hair"], info.ids_);
    std::tie(android.face_offset, android.face_count) =
        AppendIds(costume["face"], info.ids_);
    if (info.index_[android.template_id] != kNoTemplate) {
      util::LogError("[Wz] Etc.wz/Android/{} is listed twice", image.name());
      continue;
    }
    info.index_[android.template_id] =
        static_cast<uint8_t>(info.templates_.size());
    info.templates_.push_back(android);
  }
  info.templates_.shrink_to_fit();
  info.ids_.shrink_to_fit();
  return info;
}

const AndroidInfo& AndroidInfo::Get() { return GameData::Get().android_info(); }

const AndroidTemplate* AndroidInfo::Find(const uint8_t template_id) const {
  const uint8_t index = index_[template_id];
  return index < templates_.size() ? &templates_[index] : nullptr;
}

}  // namespace lonems::wz
