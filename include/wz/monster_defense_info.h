#ifndef LONEMS_WZ_MONSTER_DEFENSE_INFO_H_
#define LONEMS_WZ_MONSTER_DEFENSE_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "wz/wz_loader.h"

namespace lonems::wz {

class FieldInfo;

// Map.wz <field>/monsterDefense/mobGenPos holds four lanes
inline constexpr size_t kMaxMonsterDefenseGenPos = 4;
inline constexpr size_t kMaxMonsterDefenseWaves = 32;

struct MonsterDefenseGenPos {
  int16_t x = 0;
  int16_t y = 0;
};

// monsterDefense/wave/<n>/<i>: {mobID, genPos, waveAfter}
struct MonsterDefenseSpawn {
  int32_t template_id = 0;
  uint8_t gen_pos = 0;
  // Milliseconds after the wave starts, rising within a wave
  int32_t after_ms = 0;
};

struct MonsterDefense {
  std::array<MonsterDefenseGenPos, kMaxMonsterDefenseGenPos> gen_pos{};
  size_t gen_pos_count = 0;
  // One range per wave, wave 1 first, into MonsterDefenseInfo::spawns()
  std::vector<Range> waves;
  // The most spawns one wave holds
  size_t largest_wave = 0;
};

// Map.wz monsterDefense, one entry per distinct fieldType 38 schedule
class MonsterDefenseInfo {
 public:
  [[nodiscard]] static MonsterDefenseInfo Load(const FieldInfo& fields);
  [[nodiscard]] static const MonsterDefenseInfo& Get();

  [[nodiscard]] const MonsterDefense* Find(int32_t field_id) const;
  [[nodiscard]] std::span<const MonsterDefenseSpawn> Wave(
      const MonsterDefense& defense, size_t wave_index) const;
  [[nodiscard]] size_t field_count() const { return fields_.size(); }
  [[nodiscard]] size_t schedule_count() const { return schedules_.size(); }
  [[nodiscard]] size_t spawn_count() const { return spawns_.size(); }

 private:
  struct FieldEntry {
    int32_t field_id = 0;
    size_t schedule = 0;
  };

  // Sorted by field id
  std::vector<FieldEntry> fields_;
  std::vector<MonsterDefense> schedules_;
  std::vector<MonsterDefenseSpawn> spawns_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_MONSTER_DEFENSE_INFO_H_
