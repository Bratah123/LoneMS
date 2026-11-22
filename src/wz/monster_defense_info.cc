#include "wz/monster_defense_info.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

struct IndexedSpawn {
  int32_t index = 0;
  MonsterDefenseSpawn spawn;
};

struct IndexedWave {
  int32_t number = 0;
  std::vector<MonsterDefenseSpawn> spawns;
};

std::optional<MonsterDefense> ParseDefense(const int32_t field_id,
                                           const WzProperty node,
                                           std::vector<IndexedWave>& waves) {
  MonsterDefense defense;
  for (const WzProperty position : node["mobGenPos"]) {
    const std::optional<int32_t> index = util::ParseInt32(position.name());
    const int32_t x = position.GetInt("x", 0);
    const int32_t y = position.GetInt("y", 0);
    if (!index || *index < 0 ||
        std::cmp_greater_equal(*index, kMaxMonsterDefenseGenPos) ||
        !std::in_range<int16_t>(x) || !std::in_range<int16_t>(y)) {
      util::LogWarn("[Wz] monsterDefense of field {}: gen pos {} skipped",
                    field_id, position.name());
      continue;
    }
    defense.gen_pos[static_cast<size_t>(*index)] = {
        .x = static_cast<int16_t>(x), .y = static_cast<int16_t>(y)};
    defense.gen_pos_count =
        std::max(defense.gen_pos_count, static_cast<size_t>(*index) + 1);
  }
  waves.clear();
  for (const WzProperty wave : node["wave"]) {
    const std::optional<int32_t> number = util::ParseInt32(wave.name());
    if (!number || *number <= 0) {
      continue;
    }
    std::vector<IndexedSpawn> spawns;
    for (const WzProperty entry : wave) {
      const std::optional<int32_t> index = util::ParseInt32(entry.name());
      const int32_t gen_pos = entry.GetInt("genPos", 0);
      if (!index || gen_pos < 0 ||
          std::cmp_greater_equal(gen_pos, defense.gen_pos_count)) {
        util::LogWarn(
            "[Wz] monsterDefense of field {}: wave {} entry {} "
            "skipped",
            field_id, *number, entry.name());
        continue;
      }
      spawns.push_back(
          {.index = *index,
           .spawn = {.template_id = entry.GetInt("mobID", 0),
                     .gen_pos = static_cast<uint8_t>(gen_pos),
                     .after_ms = std::max(entry.GetInt("waveAfter", 0), 0)}});
    }
    std::ranges::sort(spawns, {}, [](const IndexedSpawn& spawn) {
      return std::pair(spawn.spawn.after_ms, spawn.index);
    });
    IndexedWave parsed{.number = *number, .spawns = {}};
    for (const IndexedSpawn& spawn : spawns) {
      parsed.spawns.push_back(spawn.spawn);
    }
    waves.push_back(std::move(parsed));
  }
  std::ranges::sort(waves, {}, &IndexedWave::number);
  if (defense.gen_pos_count == 0 || waves.empty() ||
      waves.size() > kMaxMonsterDefenseWaves) {
    return std::nullopt;
  }
  for (size_t index = 0; index < waves.size(); ++index) {
    if (std::cmp_not_equal(waves[index].number, index + 1)) {
      util::LogWarn("[Wz] monsterDefense of field {}: wave {} is missing",
                    field_id, index + 1);
      return std::nullopt;
    }
  }
  return defense;
}

bool SameSchedule(const MonsterDefense& defense,
                  const std::span<const MonsterDefenseSpawn> spawns,
                  const std::vector<IndexedWave>& waves) {
  if (defense.waves.size() != waves.size()) {
    return false;
  }
  for (size_t index = 0; index < waves.size(); ++index) {
    const std::span<const MonsterDefenseSpawn> held =
        spawns.subspan(defense.waves[index].offset, defense.waves[index].count);
    if (!std::ranges::equal(
            held, waves[index].spawns,
            [](const MonsterDefenseSpawn& a, const MonsterDefenseSpawn& b) {
              return a.template_id == b.template_id && a.gen_pos == b.gen_pos &&
                     a.after_ms == b.after_ms;
            })) {
      return false;
    }
  }
  return true;
}

}  // namespace

MonsterDefenseInfo MonsterDefenseInfo::Load(const FieldInfo& fields) {
  MonsterDefenseInfo info;
  std::vector<IndexedWave> waves;
  for (const FieldTemplate& field : fields.fields()) {
    const WzProperty node = field.property()["monsterDefense"];
    if (!node) {
      continue;
    }
    std::optional<MonsterDefense> parsed =
        ParseDefense(field.field_id(), node, waves);
    if (!parsed) {
      util::LogWarn("[Wz] monsterDefense of field {} has no usable schedule",
                    field.field_id());
      continue;
    }
    const auto shared = std::ranges::find_if(
        info.schedules_, [&](const MonsterDefense& schedule) {
          return schedule.gen_pos_count == parsed->gen_pos_count &&
                 std::ranges::equal(
                     std::span(schedule.gen_pos).first(schedule.gen_pos_count),
                     std::span(parsed->gen_pos).first(parsed->gen_pos_count),
                     [](const MonsterDefenseGenPos& a,
                        const MonsterDefenseGenPos& b) {
                       return a.x == b.x && a.y == b.y;
                     }) &&
                 SameSchedule(schedule, info.spawns_, waves);
        });
    if (shared != info.schedules_.end()) {
      info.fields_.push_back(
          {.field_id = field.field_id(),
           .schedule = static_cast<size_t>(shared - info.schedules_.begin())});
      continue;
    }
    for (const IndexedWave& wave : waves) {
      parsed->waves.push_back(
          {.offset = info.spawns_.size(), .count = wave.spawns.size()});
      parsed->largest_wave = std::max(parsed->largest_wave, wave.spawns.size());
      info.spawns_.insert(info.spawns_.end(), wave.spawns.begin(),
                          wave.spawns.end());
    }
    info.fields_.push_back(
        {.field_id = field.field_id(), .schedule = info.schedules_.size()});
    info.schedules_.push_back(std::move(*parsed));
  }
  std::ranges::sort(info.fields_, {}, &FieldEntry::field_id);
  info.fields_.shrink_to_fit();
  info.schedules_.shrink_to_fit();
  info.spawns_.shrink_to_fit();
  return info;
}

const MonsterDefenseInfo& MonsterDefenseInfo::Get() {
  return GameData::Get().monster_defense_info();
}

const MonsterDefense* MonsterDefenseInfo::Find(const int32_t field_id) const {
  const FieldEntry* entry =
      util::FindSorted(fields_, field_id, &FieldEntry::field_id);
  return entry != nullptr ? &schedules_[entry->schedule] : nullptr;
}

std::span<const MonsterDefenseSpawn> MonsterDefenseInfo::Wave(
    const MonsterDefense& defense, const size_t wave_index) const {
  if (wave_index >= defense.waves.size()) {
    return {};
  }
  return Slice(spawns_, defense.waves[wave_index]);
}

}  // namespace lonems::wz
