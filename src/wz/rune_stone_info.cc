#include "wz/rune_stone_info.h"

#include <algorithm>
#include <cstdint>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// Field ids have nine decimal digits once zero padded (000010000)
constexpr int32_t kFieldIdDigits = 9;
constexpr int32_t kDecimalBase = 10;

int32_t DigitCount(int32_t value) {
  int32_t digits = 1;
  while (value >= kDecimalBase) {
    value /= kDecimalBase;
    ++digits;
  }
  return digits;
}

}  // namespace

RuneStoneInfo RuneStoneInfo::Load(const WzPackage& etc_wz) {
  RuneStoneInfo info;
  const WzProperty image = etc_wz.root()["RuneStone.img"];
  const WzProperty settings = image["info"];
  if (!settings) {
    return info;
  }
  info.loaded_ = true;
  info.min_level_ = settings.GetInt("minLevel", 0);
  info.max_level_ = settings.GetInt("maxLevel", 0);
  info.max_rune_stone_at_field_ = settings.GetInt("maxRuneStoneAtField", 0);
  for (const WzProperty entry : image["exceptMap"]) {
    const int32_t prefix = entry.GetInt(-1);
    if (prefix < 0) {
      continue;
    }
    int32_t divisor = 1;
    for (int32_t digit = DigitCount(prefix); digit < kFieldIdDigits; ++digit) {
      divisor *= kDecimalBase;
    }
    info.except_maps_.push_back({.prefix = prefix, .divisor = divisor});
  }
  info.except_maps_.shrink_to_fit();
  return info;
}

const RuneStoneInfo& RuneStoneInfo::Get() {
  return GameData::Get().rune_stone_info();
}

bool RuneStoneInfo::IsExceptMap(const int32_t field_id) const {
  return std::ranges::any_of(
      except_maps_, [field_id](const RuneStoneExceptMap& except) {
        return field_id / except.divisor == except.prefix;
      });
}

}  // namespace lonems::wz
