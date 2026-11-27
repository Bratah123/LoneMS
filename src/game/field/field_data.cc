#include "game/field/field_data.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <toml++/toml.hpp>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/avatar_look.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/new_character.h"
#include "util/find.h"
#include "util/numeric.h"
#include "util/toml_reader.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"

namespace lonems::game::field {

namespace {

// Map.wz gives 6,647 of its 7,429 NPC lives rx0 = x - 50 and rx1 = x + 50
constexpr int32_t kDefaultNpcRange = 50;
// A position read off a sloped foothold can sit 1 below its integer line
constexpr int32_t kOnFootholdTolerance = 1;
// Map.wz puts many portals 2 to 40 px under the floor they stand on
constexpr int32_t kSpawnFloorSearchRise = 40;
// The most custom NPCs one field file may place
constexpr size_t kMaxFieldNpcs = 500;
// CNpc::Init 0xB64F60 reads x, cy, rx0 and rx1 as 16-bit values
constexpr int64_t kInt16Min = std::numeric_limits<int16_t>::min();
constexpr int64_t kInt16Max = std::numeric_limits<int16_t>::max();
constexpr int64_t kInt32Max = std::numeric_limits<int32_t>::max();

constexpr int64_t kUint8Max = std::numeric_limits<uint8_t>::max();

constexpr std::array<std::string_view, 4> kFileKeys = {"npc", "hide_npc",
                                                       "imitated_npc", "mob"};
constexpr std::array<std::string_view, 3> kMobPlacementKeys = {"id", "x", "y"};
constexpr std::array<std::string_view, 6> kNpcKeys = {"id",   "x",   "y",
                                                      "flip", "rx0", "rx1"};
constexpr std::array<std::string_view, 1> kHideNpcKeys = {"id"};
constexpr std::array<std::string_view, 8> kImitatedNpcKeys = {
    "id", "name", "gender", "skin", "face", "hair", "job", "equips"};

std::string Path(const std::filesystem::path& path) {
  return path.generic_string();
}

using FileLoader = util::TomlReader<FieldDataLoadError>;

const toml::array* RequireTableArray(FileLoader& loader,
                                     const toml::table& root,
                                     const std::string_view key) {
  const toml::node* node = root.get(key);
  if (node == nullptr) {
    return nullptr;
  }
  const toml::array* array = node->as_array();
  if (array == nullptr || !array->is_array_of_tables()) {
    loader.Error(*node, key,
                 std::format("must be written as [[{}]] sections", key));
    return nullptr;
  }
  return array;
}

bool RequireNpc(FileLoader& loader, const toml::node& node,
                const std::string_view key, const int32_t npc_id) {
  if (wz::NpcInfo::Get().GetNpcTemplate(npc_id) == nullptr) {
    loader.Error(node, key, std::format("npc {} is not in Npc.wz", npc_id));
    return false;
  }
  return true;
}

std::optional<FieldNpcPlacement> LoadNpc(
    FileLoader& loader, const wz::FieldTemplate& field_template,
    const toml::table& row) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(row, kNpcKeys, "an [[npc]]");
  FieldNpcPlacement npc;
  npc.line = static_cast<int32_t>(row.source().begin.line);
  npc.inline_table = row.is_inline();
  const std::optional<int32_t> id =
      loader.Int<int32_t>(row, "id", 1, kInt32Max);
  const std::optional<int32_t> x =
      loader.Int<int32_t>(row, "x", kInt16Min, kInt16Max);
  const std::optional<int32_t> y =
      loader.Int<int32_t>(row, "y", kInt16Min, kInt16Max);
  if (!id || !x || !y) {
    std::string_view missing = "y";
    if (!id) {
      missing = "id";
    } else if (!x) {
      missing = "x";
    }
    loader.Error(row.source(), missing, "every [[npc]] needs an id, x and y");
    return std::nullopt;
  }
  npc.template_id = *id;
  npc.x = *x;
  npc.y = *y;
  RequireNpc(loader, *row.get("id"), "id", npc.template_id);
  npc.flip = loader.Bool(row, "flip").value_or(false);
  npc.rx0 = loader.Int<int32_t>(row, "rx0", kInt16Min, kInt16Max)
                .value_or(std::max<int32_t>(npc.x - kDefaultNpcRange,
                                            static_cast<int32_t>(kInt16Min)));
  npc.rx1 = loader.Int<int32_t>(row, "rx1", kInt16Min, kInt16Max)
                .value_or(std::min<int32_t>(npc.x + kDefaultNpcRange,
                                            static_cast<int32_t>(kInt16Max)));
  if (npc.rx0 > npc.rx1) {
    loader.Error(row.source(), "rx1", "is below rx0");
  }
  if (const std::optional<FootholdPoint> ground =
          GetFootholdUnderneath(field_template, npc.x, npc.y)) {
    npc.foothold = ground->foothold;
    npc.cy = ground->y;
  } else {
    loader.Error(row.source(), "y",
                 std::format("no foothold at or below ({}, {}) in field {}",
                             npc.x, npc.y, field_template.field_id()));
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return npc;
}

void LoadHiddenNpcs(FileLoader& loader, const wz::FieldTemplate& field_template,
                    const toml::table& root, FieldData& data) {
  const toml::array* rows = RequireTableArray(loader, root, "hide_npc");
  if (rows == nullptr) {
    return;
  }
  for (const toml::node& entry : *rows) {
    const toml::table& row = *entry.as_table();
    loader.CheckKeys(row, kHideNpcKeys, "a [[hide_npc]]");
    const std::optional<int32_t> id =
        loader.Int<int32_t>(row, "id", 1, kInt32Max);
    if (!id) {
      loader.Error(row.source(), "id", "every [[hide_npc]] needs an id");
      continue;
    }
    if (!RequireNpc(loader, *row.get("id"), "id", *id)) {
      continue;
    }
    if (std::ranges::contains(data.hidden_npcs, *id)) {
      loader.Error(*row.get("id"), "id",
                   std::format("npc {} is hidden twice", *id));
      continue;
    }
    const bool placed = std::ranges::any_of(
        field_template.lives(), [&](const wz::FieldLife& life) {
          return life.type == wz::LifeType::kNpc && life.id == *id;
        });
    if (!placed) {
      loader.Warn(static_cast<int32_t>(row.source().begin.line),
                  std::format("Map.wz places no npc {} in field {}", *id,
                              field_template.field_id()));
    }
    data.hidden_npcs.push_back(*id);
  }
  std::ranges::sort(data.hidden_npcs);
}

bool LoadImitatedEquips(FileLoader& loader, const toml::table& row,
                        character::AvatarLook& look) {
  const toml::node* node = row.get("equips");
  if (node == nullptr) {
    return true;
  }
  const toml::array* equips = node->as_array();
  if (equips == nullptr) {
    loader.Error(*node, "equips", "must be a list of item ids");
    return false;
  }
  const auto gender = static_cast<character::Gender>(look.gender);
  bool loaded = true;
  for (const toml::node& entry : *equips) {
    const std::optional<int64_t> value = entry.value_exact<int64_t>();
    if (!value || *value < 1 || *value > kInt32Max) {
      loader.Error(entry, "equips", "every equip must be an item id");
      loaded = false;
      continue;
    }
    const auto item_id = static_cast<int32_t>(*value);
    const auto part = static_cast<size_t>(
        std::to_underlying(character::GetBodyPartFromItem(item_id, gender)));
    if (part == 0 || part >= character::kBodyPartCount ||
        wz::ItemInfo::Get().GetItem(item_id) == nullptr) {
      loader.Error(entry, "equips",
                   std::format("{} is no Character.wz equip this gender wears",
                               item_id));
      loaded = false;
      continue;
    }
    if (look.hair_equip[part] != 0) {
      loader.Error(entry, "equips",
                   std::format("{} and {} both go in body part {}",
                               look.hair_equip[part], item_id, part));
      loaded = false;
      continue;
    }
    look.hair_equip[part] = item_id;
  }
  look.weapon_id = look.hair_equip[character::kWeaponBodyPart];
  look.sub_weapon_id = look.hair_equip[character::kSubWeaponBodyPart];
  return loaded;
}

void RequireLook(FileLoader& loader, const toml::table& row,
                 const std::string_view key, const character::LookKind kind,
                 const int32_t id) {
  if (!character::IsValidLook(kind, id)) {
    loader.Error(*row.get(key), key,
                 std::format("{} {} is not in Character.wz", key, id));
  }
}

std::optional<FieldImitatedNpc> LoadImitatedNpc(FileLoader& loader,
                                                const toml::table& row) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(row, kImitatedNpcKeys, "an [[imitated_npc]]");
  const std::optional<int32_t> id =
      loader.Int<int32_t>(row, "id", 1, kInt32Max);
  const std::optional<int32_t> gender = loader.Int<int32_t>(
      row, "gender", std::to_underlying(character::Gender::kMale),
      std::to_underlying(character::Gender::kFemale));
  const std::optional<int32_t> skin =
      loader.Int<int32_t>(row, "skin", 0, kUint8Max);
  const std::optional<int32_t> face =
      loader.Int<int32_t>(row, "face", 1, kInt32Max);
  const std::optional<int32_t> hair =
      loader.Int<int32_t>(row, "hair", 1, kInt32Max);
  const toml::node* name_node = row.get("name");
  if (!id || !gender || !skin || !face || !hair || name_node == nullptr) {
    loader.Error(row.source(), "id",
                 "every [[imitated_npc]] needs an id, name, gender, skin, face "
                 "and hair");
    return std::nullopt;
  }
  FieldImitatedNpc npc;
  npc.template_id = *id;
  if (RequireNpc(loader, *row.get("id"), "id", npc.template_id) &&
      wz::NpcInfo::Get().GetNpcTemplate(npc.template_id)->imitate() == 0) {
    loader.Error(*row.get("id"), "id",
                 std::format("npc {} has no Npc.wz info/imitate, so the "
                             "client never draws a look on it",
                             npc.template_id));
  }
  const std::optional<std::string> name = name_node->value_exact<std::string>();
  if (!name || name->empty() ||
      name->size() > character::kMaxCharacterNameLength) {
    loader.Error(*name_node, "name",
                 std::format("must be a name of 1 to {} characters",
                             character::kMaxCharacterNameLength));
  } else {
    npc.name = *name;
  }
  character::AvatarLook& look = npc.look;
  look.gender = static_cast<uint8_t>(*gender);
  look.skin = static_cast<uint8_t>(*skin);
  look.face = *face;
  look.hair_equip[0] = *hair;
  look.job = loader.Int<int32_t>(row, "job", 0, kInt16Max).value_or(0);
  RequireLook(loader, row, "skin", character::LookKind::kSkin, *skin);
  RequireLook(loader, row, "face", character::LookKind::kFace, *face);
  RequireLook(loader, row, "hair", character::LookKind::kHair, *hair);
  LoadImitatedEquips(loader, row, look);
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return npc;
}

void LoadImitatedNpcs(FileLoader& loader,
                      const wz::FieldTemplate& field_template,
                      const toml::table& root, FieldData& data) {
  const toml::array* rows = RequireTableArray(loader, root, "imitated_npc");
  if (rows == nullptr) {
    return;
  }
  const std::vector<wz::FieldLife> placed = PlacedNpcs(field_template, &data);
  for (const toml::node& entry : *rows) {
    const toml::table& row = *entry.as_table();
    std::optional<FieldImitatedNpc> npc = LoadImitatedNpc(loader, row);
    if (!npc) {
      continue;
    }
    if (std::ranges::contains(data.imitated_npcs, npc->template_id,
                              &FieldImitatedNpc::template_id)) {
      loader.Error(*row.get("id"), "id",
                   std::format("npc {} has two looks", npc->template_id));
      continue;
    }
    if (!std::ranges::contains(placed, npc->template_id, &wz::FieldLife::id)) {
      loader.Error(*row.get("id"), "id",
                   std::format("field {} spawns no npc {}, place it with an "
                               "[[npc]]",
                               field_template.field_id(), npc->template_id));
      continue;
    }
    data.imitated_npcs.push_back(std::move(*npc));
  }
  if (data.imitated_npcs.size() > kMaxImitatedNpcs) {
    loader.Error(root.source(), "imitated_npc",
                 std::format("{} looks pass the limit of {} per field",
                             data.imitated_npcs.size(), kMaxImitatedNpcs));
  }
}

void LoadFieldMobs(FileLoader& loader, const wz::FieldTemplate& field_template,
                   const toml::table& root, FieldData& data) {
  const toml::array* rows = RequireTableArray(loader, root, "mob");
  if (rows == nullptr) {
    return;
  }
  for (const toml::node& entry : *rows) {
    const toml::table& row = *entry.as_table();
    loader.CheckKeys(row, kMobPlacementKeys, "a [[mob]]");
    const auto id = loader.Int<int32_t>(row, "id", 1, kInt32Max);
    const auto x = loader.Int<int32_t>(row, "x", kInt16Min, kInt16Max);
    const auto y = loader.Int<int32_t>(row, "y", kInt16Min, kInt16Max);
    if (!id || !x || !y) {
      loader.Error(row.source(), "mob", "every [[mob]] needs an id, x and y");
      continue;
    }
    if (wz::MobInfo::Get().GetMobTemplate(*id) == nullptr) {
      loader.Error(entry, "id", std::format("mob {} is not in Mob.wz", *id));
      continue;
    }
    const auto floor = GetFootholdUnderneath(field_template, *x, *y);
    if (!floor) {
      loader.Error(entry, "y",
                   std::format("no foothold at or below ({}, {})", *x, *y));
      continue;
    }
    wz::FieldLife& life = data.mobs.emplace_back();
    life.id = *id;
    life.x = *x;
    life.y = *y;
    life.cy = floor->y;
    life.fh = floor->foothold;
  }
}

std::optional<FieldData> LoadFieldFile(FileLoader& loader,
                                       const wz::FieldTemplate& field_template,
                                       const toml::table& root) {
  const size_t errors = loader.error_count();
  loader.CheckKeys(root, kFileKeys, "a field file");
  FieldData data;
  data.field_id = field_template.field_id();
  data.path = loader.path();
  if (const toml::array* rows = RequireTableArray(loader, root, "npc")) {
    for (const toml::node& entry : *rows) {
      if (std::optional<FieldNpcPlacement> npc =
              LoadNpc(loader, field_template, *entry.as_table())) {
        data.npcs.push_back(*npc);
      }
    }
  }
  if (data.npcs.size() > kMaxFieldNpcs) {
    loader.Error(root.source(), "npc",
                 std::format("{} npcs pass the limit of {} per field",
                             data.npcs.size(), kMaxFieldNpcs));
  }
  LoadHiddenNpcs(loader, field_template, root, data);
  LoadImitatedNpcs(loader, field_template, root, data);
  LoadFieldMobs(loader, field_template, root, data);
  if (loader.error_count() == errors && data.npcs.empty() &&
      data.hidden_npcs.empty() && data.imitated_npcs.empty() &&
      data.mobs.empty()) {
    loader.Warn(1, "the file places and hides nothing");
  }
  if (loader.error_count() != errors) {
    return std::nullopt;
  }
  return data;
}

std::optional<int32_t> FieldIdFromFileName(const std::filesystem::path& file) {
  const std::optional<int32_t> field_id =
      util::ParseInt32(file.stem().string());
  if (!field_id || *field_id < 0) {
    return std::nullopt;
  }
  return field_id;
}

std::optional<std::string> ReadText(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return std::nullopt;
  }
  return std::string(std::istreambuf_iterator<char>(file),
                     std::istreambuf_iterator<char>());
}

std::expected<void, std::string> WriteText(const std::filesystem::path& path,
                                           const std::string_view text) {
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  std::filesystem::path temporary = path;
  temporary += ".tmp";
  {
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file << text;
    if (!file) {
      return std::unexpected(std::format("cannot write {}", Path(temporary)));
    }
  }
  std::filesystem::rename(temporary, path, error);
  if (error) {
    return std::unexpected(
        std::format("cannot replace {}: {}", Path(path), error.message()));
  }
  return {};
}

std::string_view TrimStart(const std::string_view line) {
  const size_t first = line.find_first_not_of(" \t\r");
  return first == std::string_view::npos ? std::string_view{}
                                         : line.substr(first);
}

}  // namespace

wz::FieldLife FieldNpcPlacement::MakeLife() const {
  wz::FieldLife life;
  life.type = wz::LifeType::kNpc;
  life.id = template_id;
  life.x = x;
  life.y = y;
  life.cy = cy;
  life.fh = foothold;
  life.rx0 = rx0;
  life.rx1 = rx1;
  life.flip = flip;
  return life;
}

bool FieldData::IsNpcHidden(const int32_t template_id) const {
  return std::ranges::binary_search(hidden_npcs, template_id);
}

FieldDataInfo::FieldDataInfo(std::vector<FieldData> fields)
    : fields_(std::move(fields)) {
  std::ranges::sort(fields_, {}, &FieldData::field_id);
}

const FieldData* FieldDataInfo::GetField(const int32_t field_id) const {
  return util::FindSorted(fields_, field_id, &FieldData::field_id);
}

size_t FieldDataInfo::npc_count() const {
  size_t count = 0;
  for (const FieldData& field : fields_) {
    count += field.npcs.size();
  }
  return count;
}

namespace {

constexpr int32_t kDefaultFootholdBucketWidth = 128;
constexpr int32_t kMaxFootholdBuckets = 4096;

}  // namespace

FootholdIndex::FootholdIndex(const wz::FieldTemplate& field_template)
    : field_template_(&field_template) {
  const std::span<const wz::StaticFoothold> footholds =
      field_template.footholds();
  if (footholds.empty()) {
    return;
  }
  FootholdExtent extent{.left = std::numeric_limits<int32_t>::max(),
                        .right = std::numeric_limits<int32_t>::min(),
                        .top = std::numeric_limits<int32_t>::max(),
                        .bottom = std::numeric_limits<int32_t>::min()};
  int32_t min_x = std::numeric_limits<int32_t>::max();
  int32_t max_x = std::numeric_limits<int32_t>::min();
  size_t non_wall_count = 0;
  for (const wz::StaticFoothold& foothold : footholds) {
    const int32_t x_lo = std::min(int32_t{foothold.x1}, int32_t{foothold.x2});
    const int32_t x_hi = std::max(int32_t{foothold.x1}, int32_t{foothold.x2});
    extent.left = std::min(extent.left, x_lo);
    extent.right = std::max(extent.right, x_hi);
    extent.top =
        std::min({extent.top, int32_t{foothold.y1}, int32_t{foothold.y2}});
    extent.bottom =
        std::max({extent.bottom, int32_t{foothold.y1}, int32_t{foothold.y2}});
    if (foothold.x1 != foothold.x2) {
      min_x = std::min(min_x, x_lo);
      max_x = std::max(max_x, x_hi);
      ++non_wall_count;
    }
  }
  extent_ = extent;
  if (non_wall_count == 0) {
    return;
  }
  bucket_min_x_ = min_x;
  bucket_max_x_ = max_x;
  const int64_t span_x = int64_t{max_x} - min_x;
  int32_t width = kDefaultFootholdBucketWidth;
  if (span_x / width + 1 > kMaxFootholdBuckets) {
    width = static_cast<int32_t>((span_x / kMaxFootholdBuckets) + 1);
  }
  bucket_width_ = width;
  const auto bucket_count = static_cast<size_t>((span_x / width) + 1);
  std::vector<uint32_t> counts(bucket_count, 0);
  for (const wz::StaticFoothold& foothold : footholds) {
    if (foothold.x1 == foothold.x2) {
      continue;
    }
    const size_t lo = BucketIndex(std::min(foothold.x1, foothold.x2));
    const size_t hi = BucketIndex(std::max(foothold.x1, foothold.x2));
    for (size_t bucket = lo; bucket <= hi; ++bucket) {
      ++counts[bucket];
    }
  }
  bucket_offsets_.resize(bucket_count + 1, 0);
  for (size_t bucket = 0; bucket < bucket_count; ++bucket) {
    bucket_offsets_[bucket + 1] = bucket_offsets_[bucket] + counts[bucket];
  }
  bucket_entries_.resize(bucket_offsets_.back());
  std::vector<uint32_t> write = bucket_offsets_;
  for (uint32_t index = 0; index < footholds.size(); ++index) {
    const wz::StaticFoothold& foothold = footholds[index];
    if (foothold.x1 == foothold.x2) {
      continue;
    }
    const size_t lo = BucketIndex(std::min(foothold.x1, foothold.x2));
    const size_t hi = BucketIndex(std::max(foothold.x1, foothold.x2));
    for (size_t bucket = lo; bucket <= hi; ++bucket) {
      bucket_entries_[write[bucket]++] = index;
    }
  }
}

size_t FootholdIndex::BucketIndex(const int32_t x) const {
  return static_cast<size_t>((int64_t{x} - bucket_min_x_) / bucket_width_);
}

std::span<const uint32_t> FootholdIndex::BucketAt(const int32_t x) const {
  if (bucket_offsets_.empty() || x < bucket_min_x_ || x > bucket_max_x_) {
    return {};
  }
  const size_t bucket = BucketIndex(x);
  const uint32_t start = bucket_offsets_[bucket];
  const uint32_t end = bucket_offsets_[bucket + 1];
  return std::span(bucket_entries_).subspan(start, end - start);
}

std::optional<FootholdPoint> FootholdIndex::GetFootholdUnderneath(
    const int32_t x, const int32_t y) const {
  if (field_template_ == nullptr) {
    return std::nullopt;
  }
  const std::span<const uint32_t> candidates = BucketAt(x);
  if (candidates.empty()) {
    return std::nullopt;
  }
  const std::span<const wz::StaticFoothold> footholds =
      field_template_->footholds();
  std::optional<FootholdPoint> best;
  for (const uint32_t index : candidates) {
    const wz::StaticFoothold& foothold = footholds[index];
    if (x < std::min(foothold.x1, foothold.x2) ||
        x > std::max(foothold.x1, foothold.x2)) {
      continue;
    }
    const int64_t rise = int64_t{foothold.y2} - foothold.y1;
    const int64_t run = int64_t{foothold.x2} - foothold.x1;
    const auto ground =
        static_cast<int32_t>(foothold.y1 + (rise * (x - foothold.x1)) / run);
    if (ground + kOnFootholdTolerance < y) {
      continue;
    }
    if (!best || ground < best->y) {
      best = FootholdPoint{.foothold = foothold.sn, .y = ground};
    }
  }
  return best;
}

std::optional<FootholdPoint> GetFootholdUnderneath(
    const wz::FieldTemplate& field_template, const int32_t x, const int32_t y) {
  std::optional<FootholdPoint> best;
  for (const wz::StaticFoothold& foothold : field_template.footholds()) {
    if (foothold.x1 == foothold.x2 || x < std::min(foothold.x1, foothold.x2) ||
        x > std::max(foothold.x1, foothold.x2)) {
      continue;
    }
    const int64_t rise = int64_t{foothold.y2} - foothold.y1;
    const int64_t run = int64_t{foothold.x2} - foothold.x1;
    const auto ground =
        static_cast<int32_t>(foothold.y1 + (rise * (x - foothold.x1)) / run);
    if (ground + kOnFootholdTolerance < y) {
      continue;
    }
    if (!best || ground < best->y) {
      best = FootholdPoint{.foothold = foothold.sn, .y = ground};
    }
  }
  return best;
}

std::optional<FootholdPoint> GetSpawnFloor(
    const wz::FieldTemplate& field_template, const int32_t x, const int32_t y) {
  return GetFootholdUnderneath(field_template, x, y - kSpawnFloorSearchRise);
}

std::vector<wz::FieldLife> PlacedNpcs(const wz::FieldTemplate& field_template,
                                      const FieldData* data) {
  std::vector<wz::FieldLife> lives;
  for (const wz::FieldLife& life : field_template.lives()) {
    if (life.type == wz::LifeType::kNpc && !life.hide &&
        (life.limited_name.empty() ||
         life.limited_name == wz::kNoLifeLimitedName) &&
        (data == nullptr || !data->IsNpcHidden(life.id))) {
      lives.push_back(life);
    }
  }
  if (data != nullptr) {
    for (const FieldNpcPlacement& npc : data->npcs) {
      lives.push_back(npc.MakeLife());
    }
  }
  return lives;
}

std::filesystem::path FieldDataRootFromEnvironment() {
  return util::DataPathFromEnvironment("LONEMS_FIELD_DIR", "field");
}

FieldDataLoadResult LoadFieldDataInfo(const std::filesystem::path& root) {
  FieldDataLoadResult result;
  std::error_code error;
  if (!std::filesystem::is_directory(root, error)) {
    result.warnings.push_back(std::format(
        "{}: the field folder does not exist, so no field adds NPCs",
        Path(root)));
    return result;
  }
  std::vector<FieldData> fields;
  for (const std::filesystem::path& file : util::TomlFilesIn(root)) {
    FileLoader loader(Path(file), result.errors, result.warnings);
    const std::optional<int32_t> field_id = FieldIdFromFileName(file);
    if (!field_id) {
      loader.Error(toml::source_region{}, "",
                   "the file name must be the field id, like 100000000.toml");
      continue;
    }
    const wz::FieldTemplate* field_template =
        wz::FieldInfo::Get().GetField(*field_id);
    if (field_template == nullptr) {
      loader.Error(toml::source_region{}, "",
                   std::format("field {} is not in Map.wz", *field_id));
      continue;
    }
    toml::parse_result parsed = toml::parse_file(Path(file));
    if (!parsed) {
      const toml::parse_error& parse_error = parsed.error();
      loader.Error(parse_error.source(), "", parse_error.description());
      continue;
    }
    if (std::optional<FieldData> data =
            LoadFieldFile(loader, *field_template, parsed.table())) {
      fields.push_back(std::move(*data));
    }
  }
  if (result.errors.empty()) {
    result.info = std::make_shared<const FieldDataInfo>(std::move(fields));
  }
  return result;
}

std::filesystem::path FieldDataPath(const std::filesystem::path& root,
                                    const int32_t field_id) {
  return root / std::format("{}.toml", field_id);
}

std::expected<std::optional<std::string>, std::string> AppendFieldNpc(
    const std::filesystem::path& root, const int32_t field_id,
    const FieldNpcEntry& entry) {
  const std::filesystem::path path = FieldDataPath(root, field_id);
  std::optional<std::string> before = ReadText(path);
  std::string text = before.value_or("");
  if (!text.empty() && !text.ends_with('\n')) {
    text += '\n';
  }
  if (!text.empty()) {
    text += '\n';
  }
  text += std::format("[[npc]]\nid = {}\nx = {}\ny = {}\nflip = {}\n",
                      entry.template_id, entry.x, entry.y,
                      entry.flip ? "true" : "false");
  if (auto written = WriteText(path, text); !written) {
    return std::unexpected(written.error());
  }
  return before;
}

std::expected<std::optional<std::string>, std::string> RemoveFieldNpc(
    const std::filesystem::path& root, const int32_t field_id,
    const FieldNpcPlacement& placement) {
  const std::filesystem::path path = FieldDataPath(root, field_id);
  std::optional<std::string> before = ReadText(path);
  if (!before) {
    return std::unexpected(std::format("{} does not exist", Path(path)));
  }
  if (placement.inline_table) {
    return std::unexpected(
        "the npc is an inline table: write it as [[npc]] to remove it here");
  }
  toml::parse_result parsed = toml::parse(*before, Path(path));
  if (!parsed) {
    return std::unexpected(std::format("{} no longer parses", Path(path)));
  }
  const toml::array* rows = parsed.table()["npc"].as_array();
  bool matches = false;
  if (rows != nullptr) {
    for (const toml::node& entry : *rows) {
      const toml::table* row = entry.as_table();
      if (row == nullptr ||
          std::cmp_not_equal(row->source().begin.line, placement.line)) {
        continue;
      }
      matches = (*row)["id"].value<int64_t>() == placement.template_id &&
                (*row)["x"].value<int64_t>() == placement.x &&
                (*row)["y"].value<int64_t>() == placement.y;
    }
  }
  if (!matches) {
    return std::unexpected(std::format(
        "{} changed since it was loaded: !reload fields first", Path(path)));
  }
  std::vector<std::string> lines;
  std::istringstream stream(*before);
  for (std::string line; std::getline(stream, line);) {
    lines.push_back(std::move(line));
  }
  const auto first = static_cast<size_t>(placement.line - 1);
  if (first >= lines.size()) {
    return std::unexpected(
        std::format("{} is shorter than expected", Path(path)));
  }
  size_t last = first + 1;
  while (last < lines.size()) {
    const std::string_view trimmed = TrimStart(lines[last]);
    if (trimmed.starts_with('[') || trimmed.starts_with('#')) {
      break;
    }
    ++last;
  }
  lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(first),
              lines.begin() + static_cast<std::ptrdiff_t>(last));
  if (first == lines.size()) {
    while (!lines.empty() && TrimStart(lines.back()).empty()) {
      lines.pop_back();
    }
  }
  std::string text;
  for (const std::string& line : lines) {
    text += line;
    text += '\n';
  }
  if (auto written = WriteText(path, text); !written) {
    return std::unexpected(written.error());
  }
  return before;
}

void RestoreFieldData(const std::filesystem::path& root, const int32_t field_id,
                      const std::optional<std::string>& text) {
  const std::filesystem::path path = FieldDataPath(root, field_id);
  if (text) {
    std::ignore = WriteText(path, *text);
    return;
  }
  std::error_code error;
  std::filesystem::remove(path, error);
}

}  // namespace lonems::game::field
