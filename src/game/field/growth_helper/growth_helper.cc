#include "game/field/growth_helper/growth_helper.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::game::field {

namespace {

// GrowHelp.img marks an entry with no field with 999999999
constexpr int32_t kNoGrowthHelperField = 999999999;

void CollectFields(const wz::WzProperty& node, std::vector<int32_t>& fields) {
  for (const wz::WzProperty child : node) {
    const std::string_view name = child.name();
    // GrowHelp.img/field is a folder of hunting grounds, not a field id
    if ((name == "field" || name == "nfield") && child.child_count() == 0) {
      const int32_t field_id = child.GetInt();
      if (field_id > 0 && field_id != kNoGrowthHelperField) {
        fields.push_back(field_id);
      }
      continue;
    }
    CollectFields(child, fields);
  }
}

std::vector<int32_t> LoadGrowthHelperFields() {
  std::vector<int32_t> fields;
  const wz::WzPackage* etc = wz::GameData::Get().package("Etc.wz");
  if (etc != nullptr) {
    CollectFields(etc->root()["GrowHelp.img"], fields);
  }
  std::ranges::sort(fields);
  const auto [first, last] = std::ranges::unique(fields);
  fields.erase(first, last);
  fields.shrink_to_fit();
  return fields;
}

}  // namespace

bool IsGrowthHelperField(const int32_t field_id) {
  static const std::vector<int32_t> fields = LoadGrowthHelperFields();
  return std::ranges::binary_search(fields, field_id);
}

}  // namespace lonems::game::field
