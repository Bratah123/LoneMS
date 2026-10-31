#include "wz/string_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>
#include <vector>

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

uint32_t StringOffset(const std::string_view text, const char* string_base) {
  return text.empty() ? 0U : static_cast<uint32_t>(text.data() - string_base);
}

struct DetailedStringEntry {
  int32_t id = 0;
  uint32_t text_offset = 0;
  uint32_t detail_offset = 0;
};

void AddEntries(std::vector<StringEntry>& entries, const WzProperty dir,
                const std::string_view text_key, const char* string_base) {
  for (const WzProperty entry : dir) {
    if (entry.type() != WzNodeType::kDirectory) {
      continue;
    }
    if (const std::optional<int32_t> id = ParseId(entry.name())) {
      entries.push_back(
          {.id = *id,
           .text_offset = StringOffset(entry[text_key].GetString(), string_base)});
    }
  }
}

void AddDetailedEntries(std::vector<DetailedStringEntry>& entries,
                        const WzProperty dir, const std::string_view text_key,
                        const std::string_view detail_key,
                        const char* string_base) {
  for (const WzProperty entry : dir) {
    if (entry.type() != WzNodeType::kDirectory) {
      continue;
    }
    if (const std::optional<int32_t> id = ParseId(entry.name())) {
      entries.push_back(
          {.id = *id,
           .text_offset =
               StringOffset(entry[text_key].GetString(), string_base),
           .detail_offset =
               StringOffset(entry[detail_key].GetString(), string_base)});
    }
  }
}

// The client formats skill keys as %07d and job book keys as %03d, so in
// Skill.img names shorter than 7 digits are job books
void AddSkillAndJobEntries(std::vector<StringEntry>& skills,
                           std::vector<StringEntry>& jobs, const WzProperty dir,
                           const char* string_base) {
  for (const WzProperty entry : dir) {
    if (entry.type() != WzNodeType::kDirectory) {
      continue;
    }
    const std::string_view name = entry.name();
    const std::optional<int32_t> id = ParseId(name);
    if (!id) {
      continue;
    }
    if (name.size() >= 7) {
      skills.push_back(
          {.id = *id,
           .text_offset = StringOffset(entry["name"].GetString(), string_base)});
    } else {
      jobs.push_back(
          {.id = *id,
           .text_offset =
               StringOffset(entry["bookName"].GetString(), string_base)});
    }
  }
}

// The client inserts every entry into a ZMap in WZ order, and ZMap::Insert
// overwrites, so the last duplicate of an id wins
void FinalizeTable(std::vector<StringEntry>& entries,
                   std::vector<int32_t>& ids) {
  std::ranges::stable_sort(entries, {}, &StringEntry::id);
  size_t out = 0;
  for (size_t i = 0; i < entries.size(); ++i) {
    if (i + 1 < entries.size() && entries[i + 1].id == entries[i].id) {
      continue;
    }
    entries[out++] = entries[i];
  }
  entries.resize(out);
  entries.shrink_to_fit();
  ids.resize(out);
  for (size_t i = 0; i < out; ++i) {
    ids[i] = entries[i].id;
  }
  ids.shrink_to_fit();
}

void FinalizeDetailedTable(std::vector<DetailedStringEntry>& raw,
                           std::vector<StringEntry>& entries,
                           std::vector<uint32_t>& detail_offsets,
                           std::vector<int32_t>& ids) {
  std::ranges::stable_sort(raw, {}, &DetailedStringEntry::id);
  size_t out = 0;
  for (size_t i = 0; i < raw.size(); ++i) {
    if (i + 1 < raw.size() && raw[i + 1].id == raw[i].id) {
      continue;
    }
    raw[out++] = raw[i];
  }
  entries.resize(out);
  detail_offsets.resize(out);
  ids.resize(out);
  for (size_t i = 0; i < out; ++i) {
    entries[i] = {.id = raw[i].id, .text_offset = raw[i].text_offset};
    detail_offsets[i] = raw[i].detail_offset;
    ids[i] = raw[i].id;
  }
}

}  // namespace

StringInfo StringInfo::Load(const WzPackage& string_wz) {
  StringInfo info;
  const char* const string_base =
      string_wz.node_count() != 0 ? string_wz.string(0).data() : nullptr;

  info.items_.entries_.reserve(36000);
  info.mobs_.entries_.reserve(5800);
  info.npcs_.entries_.reserve(5600);
  info.skills_.entries_.reserve(10000);
  info.jobs_.entries_.reserve(512);
  std::vector<DetailedStringEntry> map_entries;
  map_entries.reserve(15200);

  WzProperty consume_img;
  WzProperty ins_img;
  WzProperty cash_img;
  WzProperty pet_img;
  WzProperty etc_img;
  WzProperty eqp_img;
  for (const WzProperty image : string_wz.root()) {
    const std::string_view name = image.name();
    if (name == "Consume.img") {
      consume_img = image;
    } else if (name == "Ins.img") {
      ins_img = image;
    } else if (name == "Cash.img") {
      cash_img = image;
    } else if (name == "Pet.img") {
      pet_img = image;
    } else if (name == "Etc.img") {
      etc_img = image;
    } else if (name == "Eqp.img") {
      eqp_img = image;
    } else if (name == "Mob.img") {
      AddEntries(info.mobs_.entries_, image, "name", string_base);
    } else if (name == "Npc.img") {
      AddEntries(info.npcs_.entries_, image, "name", string_base);
    } else if (name == "Map.img") {
      for (const WzProperty region : image) {
        AddDetailedEntries(map_entries, region, "mapName", "streetName",
                           string_base);
      }
    } else if (name == "Skill.img") {
      AddSkillAndJobEntries(info.skills_.entries_, info.jobs_.entries_, image,
                            string_base);
    }
  }
  for (const WzProperty item_img :
       {consume_img, ins_img, cash_img, pet_img}) {
    AddEntries(info.items_.entries_, item_img, "name", string_base);
  }
  AddEntries(info.items_.entries_, etc_img["Etc"], "name", string_base);
  for (const WzProperty category : eqp_img["Eqp"]) {
    AddEntries(info.items_.entries_, category, "name", string_base);
  }

  for (StringTable* table : {&info.items_, &info.mobs_, &info.npcs_,
                             &info.skills_, &info.jobs_}) {
    table->package_ = &string_wz;
    FinalizeTable(table->entries_, table->ids_);
  }
  info.maps_.package_ = &string_wz;
  FinalizeDetailedTable(map_entries, info.maps_.entries_,
                        info.maps_.detail_offsets_, info.maps_.ids_);
  return info;
}

const StringInfo& StringInfo::Get() { return GameData::Get().string_info(); }

}  // namespace lonems::wz
