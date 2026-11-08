#include "wz/mirror_dungeon_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include "util/log.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// A hidden map's key is this prefix and its field id
constexpr std::string_view kHiddenMapKeyPrefix = "map";
constexpr char kQuestStartedSuffix = 's';
constexpr char kQuestCompletedSuffix = 'e';
constexpr size_t kMaxMirrorDungeonUnits = 16;

std::optional<int32_t> ParseInt(const std::string_view text) {
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

// "40901s": the quest id and whether it must be started or completed
void ReadQuestDemand(const std::string_view text, MirrorDungeon& dungeon) {
  if (text.empty()) {
    return;
  }
  MirrorDungeonQuestDemand demand = MirrorDungeonQuestDemand::kStarted;
  std::string_view digits = text;
  if (digits.back() == kQuestStartedSuffix) {
    digits.remove_suffix(1);
  } else if (digits.back() == kQuestCompletedSuffix) {
    demand = MirrorDungeonQuestDemand::kCompleted;
    digits.remove_suffix(1);
  }
  const std::optional<int32_t> quest_id = ParseInt(digits);
  if (!quest_id || *quest_id <= 0 ||
      std::cmp_greater(*quest_id, std::numeric_limits<uint16_t>::max())) {
    util::LogWarn("[Wz] mirrorDungeonEnter {}: quest '{}' is not a quest id",
                  dungeon.key, text);
    return;
  }
  dungeon.quest_id = static_cast<uint16_t>(*quest_id);
  dungeon.quest_demand = demand;
}

// The last number of String level, "100 - 103" is 103
int32_t ReadLevelMax(const std::string_view text) {
  const size_t last_digit = text.find_last_of("0123456789");
  if (last_digit == std::string_view::npos) {
    return 0;
  }
  const size_t before = text.find_last_not_of("0123456789", last_digit);
  const size_t first = before == std::string_view::npos ? 0 : before + 1;
  return ParseInt(text.substr(first, last_digit + 1 - first)).value_or(0);
}

struct PendingDungeon {
  MirrorDungeon dungeon;
  size_t unit_offset = 0;
  size_t unit_count = 0;
};

void ReadUnits(const WzProperty stages, std::vector<MirrorDungeonUnit>& units,
               PendingDungeon& pending) {
  std::vector<std::pair<int32_t, MirrorDungeonUnit>> numbered;
  for (const WzProperty stage : stages) {
    const std::optional<int32_t> index = ParseInt(stage.name());
    if (!index) {
      continue;
    }
    numbered.emplace_back(
        *index, MirrorDungeonUnit{.x = stage.GetInt("x", 0),
                                  .y = stage.GetInt("y", 0),
                                  .field_id = stage.GetInt("map", 0),
                                  .boss = stage.GetInt("boss", 0) != 0});
  }
  std::ranges::sort(numbered, {},
                    &std::pair<int32_t, MirrorDungeonUnit>::first);
  if (numbered.size() > kMaxMirrorDungeonUnits) {
    util::LogWarn("[Wz] mirrorDungeonMap {}: {} stages, keeping {}",
                  pending.dungeon.key, numbered.size(), kMaxMirrorDungeonUnits);
    numbered.resize(kMaxMirrorDungeonUnits);
  }
  pending.unit_offset = units.size();
  for (const auto& [index, unit] : numbered) {
    units.push_back(unit);
  }
  pending.unit_count = numbered.size();
}

}  // namespace

MirrorDungeonInfo MirrorDungeonInfo::Load(const WzPackage& etc_wz,
                                          const WzPackage& string_wz) {
  MirrorDungeonInfo info;
  const WzProperty maps = etc_wz.root()["mirrorDungeonMap.img"];
  const WzProperty strings = string_wz.root()["mirrorDungeon.img"];
  std::vector<PendingDungeon> pending;
  for (const WzProperty town : etc_wz.root()["mirrorDungeonEnter.img"]) {
    const std::optional<int32_t> town_field_id = ParseInt(town.name());
    if (!town_field_id) {
      continue;
    }
    for (const WzProperty entry : town) {
      PendingDungeon next;
      MirrorDungeon& dungeon = next.dungeon;
      dungeon.key = std::string(entry.name());
      dungeon.town_field_id = *town_field_id;
      dungeon.record_id = entry.GetInt("recordID", 0);
      dungeon.day = entry.GetInt("day", 0);
      dungeon.item_id = entry.GetInt("item", 0);
      dungeon.hidden = entry.GetInt("hidden", 0) != 0;
      ReadQuestDemand(entry["quest"].GetString(), dungeon);
      const WzProperty quest_ex = entry["questEX"];
      const int32_t info_number = quest_ex.GetInt("infoNumber", 0);
      if (info_number > 0 &&
          std::cmp_less_equal(info_number,
                              std::numeric_limits<uint16_t>::max())) {
        dungeon.quest_ex_id = static_cast<uint16_t>(info_number);
        dungeon.quest_ex_variable =
            std::string(quest_ex["exVariable"].GetString());
        dungeon.quest_ex_value = std::string(quest_ex["value"].GetString());
      }
      const WzProperty text = strings[dungeon.key];
      dungeon.name = std::string(text["name"].GetString());
      dungeon.desc = std::string(text["desc"].GetString());
      dungeon.level_max = ReadLevelMax(text["level"].GetString());
      const WzProperty stages = maps[dungeon.key];
      if (stages) {
        ReadUnits(stages, info.units_, next);
      } else if (dungeon.key.starts_with(kHiddenMapKeyPrefix)) {
        dungeon.hidden_field_id =
            ParseInt(std::string_view(dungeon.key)
                         .substr(kHiddenMapKeyPrefix.size()))
                .value_or(0);
      }
      if (next.unit_count == 0 && dungeon.hidden_field_id == 0) {
        util::LogWarn("[Wz] mirrorDungeonEnter {}: no stages and no field",
                      dungeon.key);
        continue;
      }
      pending.push_back(std::move(next));
    }
  }
  info.units_.shrink_to_fit();
  std::ranges::sort(pending, {}, [](const PendingDungeon& entry) {
    return std::tuple(entry.dungeon.town_field_id, entry.unit_count == 0,
                      std::string_view(entry.dungeon.key));
  });
  int32_t town = 0;
  int32_t town_index = 0;
  info.dungeons_.reserve(pending.size());
  for (PendingDungeon& entry : pending) {
    if (entry.dungeon.town_field_id != town) {
      town = entry.dungeon.town_field_id;
      town_index = 0;
    }
    entry.dungeon.units = std::span<const MirrorDungeonUnit>(info.units_)
                              .subspan(entry.unit_offset, entry.unit_count);
    if (entry.unit_count != 0) {
      entry.dungeon.town_index = town_index++;
    }
    for (const MirrorDungeonUnit& unit : entry.dungeon.units) {
      info.unit_fields_.push_back(
          {.field_id = unit.field_id, .dungeon = info.dungeons_.size()});
    }
    info.dungeons_.push_back(std::move(entry.dungeon));
  }
  std::ranges::sort(info.unit_fields_, {}, &UnitField::field_id);
  return info;
}

const MirrorDungeonInfo& MirrorDungeonInfo::Get() {
  return GameData::Get().mirror_dungeon_info();
}

const MirrorDungeon* MirrorDungeonInfo::Find(const std::string_view key) const {
  const auto found = std::ranges::find(dungeons_, key, &MirrorDungeon::key);
  return found != dungeons_.end() ? &*found : nullptr;
}

std::span<const MirrorDungeon> MirrorDungeonInfo::TownDungeons(
    const int32_t town_field_id) const {
  const auto [first, last] = std::ranges::equal_range(
      dungeons_, town_field_id, {}, &MirrorDungeon::town_field_id);
  return {first, last};
}

const MirrorDungeon* MirrorDungeonInfo::FindByUnitField(
    const int32_t field_id) const {
  const auto found = std::ranges::lower_bound(unit_fields_, field_id, {},
                                              &UnitField::field_id);
  return found != unit_fields_.end() && found->field_id == field_id
             ? &dungeons_[found->dungeon]
             : nullptr;
}

}  // namespace lonems::wz
