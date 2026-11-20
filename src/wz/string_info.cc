#include "wz/string_info.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

enum class NameLength : uint8_t { kAny, kShort, kLong };

// The client formats skill keys as %07d and job book keys as %03d, so in
// Skill.img names shorter than 7 digits are job books
void AddEntries(std::vector<StringEntry>& entries, WzProperty dir,
                const std::string_view text_key,
                const std::string_view detail_key,
                NameLength length = NameLength::kAny) {
  for (const WzProperty entry : dir) {
    if (entry.type() != WzNodeType::kDirectory) {
      continue;
    }
    const bool is_long = entry.name().size() >= 7;
    if ((length == NameLength::kShort && is_long) ||
        (length == NameLength::kLong && !is_long)) {
      continue;
    }
    if (const std::optional<int32_t> id = util::ParseInt32(entry.name())) {
      entries.push_back({.id = *id,
                         .text = entry[text_key].GetString(),
                         .detail = entry[detail_key].GetString()});
    }
  }
}

// The client inserts every entry into a ZMap in WZ order, and ZMap::Insert
// overwrites, so the last duplicate of an id wins
void Sort(std::vector<StringEntry>& entries) {
  std::ranges::stable_sort(entries, {}, &StringEntry::id);
  std::vector<StringEntry> unique;
  unique.reserve(entries.size());
  for (const StringEntry& entry : entries) {
    if (!unique.empty() && unique.back().id == entry.id) {
      unique.back() = entry;
    } else {
      unique.push_back(entry);
    }
  }
  entries = std::move(unique);
}

std::string_view TextOf(const StringTable& table, const int32_t id) {
  const StringEntry* entry = table.Find(id);
  return entry != nullptr ? entry->text : std::string_view();
}

}  // namespace

const StringEntry* StringTable::Find(const int32_t id) const {
  const auto found =
      std::ranges::lower_bound(entries_, id, {}, &StringEntry::id);
  return found != entries_.end() && found->id == id ? &*found : nullptr;
}

StringInfo StringInfo::Load(const WzPackage& string_wz) {
  StringInfo info;
  const WzProperty root = string_wz.root();
  for (const std::string_view image :
       {"Consume.img", "Ins.img", "Cash.img", "Pet.img"}) {
    AddEntries(info.items_.entries_, root[image], "name", "desc");
  }
  for (const WzProperty entry : root["Cash.img"]) {
    const std::optional<int32_t> id = util::ParseInt32(entry.name());
    const WzProperty message = entry["msg"];
    if (id && message.valid() && message.type() == WzNodeType::kString) {
      info.item_messages_.entries_.push_back(
          {.id = *id, .text = message.GetString(), .detail = {}});
    }
  }
  AddEntries(info.items_.entries_, root["Etc.img"]["Etc"], "name", "desc");
  for (const WzProperty category : root["Eqp.img"]["Eqp"]) {
    AddEntries(info.items_.entries_, category, "name", "desc");
  }
  AddEntries(info.mobs_.entries_, root["Mob.img"], "name", "");
  AddEntries(info.npcs_.entries_, root["Npc.img"], "name", "func");
  for (const WzProperty region : root["Map.img"]) {
    AddEntries(info.maps_.entries_, region, "mapName", "streetName");
  }
  AddEntries(info.skills_.entries_, root["Skill.img"], "name", "desc",
             NameLength::kLong);
  AddEntries(info.jobs_.entries_, root["Skill.img"], "bookName", "",
             NameLength::kShort);
  for (StringTable* table :
       {&info.items_, &info.item_messages_, &info.mobs_, &info.npcs_,
        &info.maps_, &info.skills_, &info.jobs_}) {
    Sort(table->entries_);
  }
  return info;
}

std::string_view StringInfo::GetItemName(const int32_t item_id) const {
  return TextOf(items_, item_id);
}

std::string_view StringInfo::GetItemMessage(const int32_t item_id) const {
  return TextOf(item_messages_, item_id);
}

std::string_view StringInfo::GetMobName(const int32_t template_id) const {
  return TextOf(mobs_, template_id);
}

std::string_view StringInfo::GetNpcName(const int32_t template_id) const {
  return TextOf(npcs_, template_id);
}

std::string_view StringInfo::GetMapName(const int32_t field_id) const {
  return TextOf(maps_, field_id);
}

std::string_view StringInfo::GetSkillName(const int32_t skill_id) const {
  return TextOf(skills_, skill_id);
}

const StringInfo& StringInfo::Get() { return GameData::Get().string_info(); }

}  // namespace lonems::wz
