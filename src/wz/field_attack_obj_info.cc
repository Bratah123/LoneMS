#include "wz/field_attack_obj_info.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>

#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

std::optional<int32_t> ParseId(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

}  // namespace

FieldAttackObjInfo FieldAttackObjInfo::Load(const WzPackage& etc_wz) {
  FieldAttackObjInfo info;
  for (const WzProperty entry : etc_wz.root()["FieldAttackObjInfo.img"]) {
    const std::optional<int32_t> template_id = ParseId(entry.name());
    const WzProperty data = entry["info"];
    if (!template_id || !data) {
      continue;
    }
    info.templates_.push_back({.template_id = *template_id,
                               .type = data.GetInt("type", 0),
                               .board_able = data.GetInt("boardAble", 0) != 0,
                               .board_x = data.GetInt("boardX", 0),
                               .board_y = data.GetInt("boardY", 0),
                               .range = data.GetInt("range", 0),
                               .page_idx = data.GetInt("pageIdx", 0)});
    for (const WzProperty attack : data["attackInfo"]) {
      const std::optional<int32_t> index = ParseId(attack.name());
      const int32_t skill_id = attack.GetInt("skill", 0);
      if (!index || *index < 0 ||
          std::cmp_greater(*index, kMaxFieldAttackObjAttackIndex) ||
          skill_id == 0) {
        continue;
      }
      info.attack_infos_.push_back({.template_id = *template_id,
                                    .index = static_cast<uint8_t>(*index),
                                    .skill_id = skill_id,
                                    .repeat = attack.GetInt("repeat", 0) != 0});
    }
  }
  info.templates_.shrink_to_fit();
  info.attack_infos_.shrink_to_fit();
  std::ranges::sort(info.templates_, {}, &FieldAttackObjTemplate::template_id);
  std::ranges::sort(
      info.attack_infos_, {}, [](const FieldAttackObjAttackInfo& attack) {
        return std::tuple(attack.skill_id, attack.template_id, attack.index);
      });
  return info;
}

const FieldAttackObjInfo& FieldAttackObjInfo::Get() {
  return GameData::Get().field_attack_obj_info();
}

const FieldAttackObjTemplate* FieldAttackObjInfo::GetTemplate(
    const int32_t template_id) const {
  const auto found = std::ranges::lower_bound(
      templates_, template_id, {}, &FieldAttackObjTemplate::template_id);
  return found != templates_.end() && found->template_id == template_id
             ? &*found
             : nullptr;
}

const FieldAttackObjAttackInfo* FieldAttackObjInfo::FindAttackInfo(
    const int32_t skill_id) const {
  const auto found = std::ranges::lower_bound(
      attack_infos_, skill_id, {}, &FieldAttackObjAttackInfo::skill_id);
  return found != attack_infos_.end() && found->skill_id == skill_id ? &*found
                                                                     : nullptr;
}

}  // namespace lonems::wz
