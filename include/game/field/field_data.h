#ifndef LONEMS_GAME_FIELD_FIELD_DATA_H_
#define LONEMS_GAME_FIELD_FIELD_DATA_H_

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/character/avatar_look.h"
#include "util/load_error.h"
#include "wz/field_info.h"

namespace lonems::game::field {

// CNpcPool::OnNpcImitateData 0xB6CC00 reads the entry count as a u8
inline constexpr size_t kMaxImitatedNpcs = 255;

// One [[imitated_npc]]: the name and look LP 131 gives an imitate NPC
struct FieldImitatedNpc {
  int32_t template_id = 0;
  std::string name;
  character::AvatarLook look;
};

// One [[npc]] of a field file, with the foothold found under it
struct FieldNpcPlacement {
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t cy = 0;
  int32_t foothold = 0;
  int32_t rx0 = 0;
  int32_t rx1 = 0;
  bool flip = false;
  int32_t line = 0;
  bool inline_table = false;

  [[nodiscard]] wz::FieldLife MakeLife() const;
};

// Everything data/field/<field id>.toml adds to or removes from Map.wz
struct FieldData {
  int32_t field_id = 0;
  std::string path;
  std::vector<FieldNpcPlacement> npcs;
  std::vector<wz::FieldLife> mobs;
  std::vector<int32_t> hidden_npcs;
  std::vector<FieldImitatedNpc> imitated_npcs;

  [[nodiscard]] bool IsNpcHidden(int32_t template_id) const;
};

class FieldDataInfo {
 public:
  FieldDataInfo() = default;
  explicit FieldDataInfo(std::vector<FieldData> fields);

  [[nodiscard]] const FieldData* GetField(int32_t field_id) const;
  [[nodiscard]] std::span<const FieldData> fields() const { return fields_; }
  [[nodiscard]] size_t npc_count() const;

 private:
  std::vector<FieldData> fields_;
};

using FieldDataLoadError = util::LoadError;

struct FieldDataLoadResult {
  std::shared_ptr<const FieldDataInfo> info =
      std::make_shared<const FieldDataInfo>();
  std::vector<FieldDataLoadError> errors;
  std::vector<std::string> warnings;
};

struct FootholdPoint {
  int32_t foothold = 0;
  int32_t y = 0;
};

struct FootholdExtent {
  int32_t left = 0;
  int32_t right = 0;
  int32_t top = 0;
  int32_t bottom = 0;
};

// 1D X-bucket index over non-wall footholds, preserving FieldTemplate order
class FootholdIndex {
 public:
  FootholdIndex() = default;
  explicit FootholdIndex(const wz::FieldTemplate& field_template);

  [[nodiscard]] const std::optional<FootholdExtent>& extent() const {
    return extent_;
  }
  [[nodiscard]] std::span<const uint32_t> BucketAt(int32_t x) const;
  [[nodiscard]] std::optional<FootholdPoint> GetFootholdUnderneath(
      int32_t x, int32_t y) const;

 private:
  [[nodiscard]] size_t BucketIndex(int32_t x) const;

  const wz::FieldTemplate* field_template_ = nullptr;
  std::optional<FootholdExtent> extent_;
  int32_t bucket_min_x_ = 0;
  int32_t bucket_max_x_ = -1;
  int32_t bucket_width_ = 128;
  std::vector<uint32_t> bucket_offsets_;
  std::vector<uint32_t> bucket_entries_;
};

// KMST GetFootholdUnderneath: the nearest floor at or below (x, y)
[[nodiscard]] std::optional<FootholdPoint> GetFootholdUnderneath(
    const wz::FieldTemplate& field_template, int32_t x, int32_t y);

// The floor a pet or familiar lands on at a spawn point or the user
[[nodiscard]] std::optional<FootholdPoint> GetSpawnFloor(
    const wz::FieldTemplate& field_template, int32_t x, int32_t y);

// The NPCs a field spawns: Map.wz life minus hide_npc, then the file's npcs
[[nodiscard]] std::vector<wz::FieldLife> PlacedNpcs(
    const wz::FieldTemplate& field_template, const FieldData* data);

// LONEMS_FIELD_DIR, else data/field under LONEMS_DATA_DIR
[[nodiscard]] std::filesystem::path FieldDataRootFromEnvironment();

// Reads every <root>/<field id>.toml. Errors leave info empty
[[nodiscard]] FieldDataLoadResult LoadFieldDataInfo(
    const std::filesystem::path& root);

// What !npc add appends to a field file
struct FieldNpcEntry {
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  bool flip = false;
};

// The path of a field's file under root
[[nodiscard]] std::filesystem::path FieldDataPath(
    const std::filesystem::path& root, int32_t field_id);

// File edits for !npc. Each returns the file's text before the edit
[[nodiscard]] std::expected<std::optional<std::string>, std::string>
AppendFieldNpc(const std::filesystem::path& root, int32_t field_id,
               const FieldNpcEntry& entry);
[[nodiscard]] std::expected<std::optional<std::string>, std::string>
RemoveFieldNpc(const std::filesystem::path& root, int32_t field_id,
               const FieldNpcPlacement& placement);
// Puts a file back as it was before an edit. nullopt deletes it
void RestoreFieldData(const std::filesystem::path& root, int32_t field_id,
                      const std::optional<std::string>& text);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_DATA_H_
