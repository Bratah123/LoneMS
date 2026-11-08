#ifndef LONEMS_WZ_MIRROR_DUNGEON_INFO_H_
#define LONEMS_WZ_MIRROR_DUNGEON_INFO_H_

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::wz {

class WzPackage;

// The quest suffix of mirrorDungeonEnter.img quest ("40901s")
enum class MirrorDungeonQuestDemand : uint8_t {
  kNone,
  kStarted,
  kCompleted,
};

// Etc/mirrorDungeonMap.img/<key>/<n>: one stage of a run
struct MirrorDungeonUnit {
  int32_t x = 0;
  int32_t y = 0;
  int32_t field_id = 0;
  bool boss = false;
};

// Etc/mirrorDungeonEnter.img/<town>/<key>, with String/mirrorDungeon.img
struct MirrorDungeon {
  std::string key;
  int32_t town_field_id = 0;
  // Its place among the town's run dungeons, in Etc order
  int32_t town_index = 0;
  int32_t record_id = 0;
  // Entries a day, 0 for no limit
  int32_t day = 0;
  uint16_t quest_id = 0;
  MirrorDungeonQuestDemand quest_demand = MirrorDungeonQuestDemand::kNone;
  int32_t item_id = 0;
  bool hidden = false;
  // A hidden map shows while QuestEx info_number holds ex_variable=value
  uint16_t quest_ex_id = 0;
  std::string quest_ex_variable;
  std::string quest_ex_value;
  // The field a hidden map key ("map<field id>") warps to
  int32_t hidden_field_id = 0;
  std::string name;
  std::string desc;
  // The top of String level ("100 - 103"), 0 when it has none
  int32_t level_max = 0;
  std::span<const MirrorDungeonUnit> units;

  // A key with stages, entered as an instance. Else a hidden map
  [[nodiscard]] bool is_run() const { return !units.empty(); }
};

// CMirrorDungeonInside::LoadData 0xAA4800 and the dungeon list data
class MirrorDungeonInfo {
 public:
  [[nodiscard]] static MirrorDungeonInfo Load(const WzPackage& etc_wz,
                                              const WzPackage& string_wz);
  [[nodiscard]] static const MirrorDungeonInfo& Get();

  [[nodiscard]] const MirrorDungeon* Find(std::string_view key) const;
  // The keys a town lists, in Etc order. Empty for any other field
  [[nodiscard]] std::span<const MirrorDungeon> TownDungeons(
      int32_t town_field_id) const;
  // CMirrorDungeonInside::GetMirrorDungeonSet 0xAA40B0 by a stage field
  [[nodiscard]] const MirrorDungeon* FindByUnitField(int32_t field_id) const;
  [[nodiscard]] std::span<const MirrorDungeon> dungeons() const {
    return dungeons_;
  }
  [[nodiscard]] size_t unit_count() const { return units_.size(); }

 private:
  struct UnitField {
    int32_t field_id = 0;
    size_t dungeon = 0;
  };

  // Sorted by town, then Etc order
  std::vector<MirrorDungeon> dungeons_;
  std::vector<MirrorDungeonUnit> units_;
  // Sorted by field id
  std::vector<UnitField> unit_fields_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_MIRROR_DUNGEON_INFO_H_
