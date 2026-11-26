#ifndef LONEMS_WZ_STRING_INFO_H_
#define LONEMS_WZ_STRING_INFO_H_

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "util/flat_int_index.h"
#include "wz/wz_package.h"

namespace lonems::wz {

// One String.wz entry. Its text and detail keys differ per table
struct StringEntry {
  int32_t id = 0;
  std::string_view text;
  std::string_view detail;
};

class StringTable {
 public:
  [[nodiscard]] const StringEntry* Find(int32_t id) const;
  [[nodiscard]] std::span<const StringEntry> entries() const {
    return entries_;
  }

 private:
  friend class StringInfo;

  std::vector<StringEntry> entries_;
  util::FlatIntIndex index_;
};

// Names from String.wz: Consume/Eqp/Etc/Ins/Cash/Pet.img for items, Mob.img,
// Npc.img, Map.img and Skill.img. Strings view the package's mapped cache
// Like CItemInfo, a duplicated id keeps its last entry in WZ order
class StringInfo {
 public:
  [[nodiscard]] static StringInfo Load(const WzPackage& string_wz);
  [[nodiscard]] static const StringInfo& Get();

  [[nodiscard]] const StringTable& items() const { return items_; }
  [[nodiscard]] const StringTable& mobs() const { return mobs_; }
  [[nodiscard]] const StringTable& npcs() const { return npcs_; }
  [[nodiscard]] const StringTable& maps() const { return maps_; }
  [[nodiscard]] const StringTable& skills() const { return skills_; }
  // Skill.img job "books" (bookName), keyed by job id
  [[nodiscard]] const StringTable& jobs() const { return jobs_; }

  [[nodiscard]] std::string_view GetItemName(int32_t item_id) const;
  // Cash.img msg, the template CField::BlowWeather 0x7AE9F0 reads as 12979
  [[nodiscard]] std::string_view GetItemMessage(int32_t item_id) const;
  [[nodiscard]] std::string_view GetMobName(int32_t template_id) const;
  [[nodiscard]] std::string_view GetNpcName(int32_t template_id) const;
  [[nodiscard]] std::string_view GetMapName(int32_t field_id) const;
  [[nodiscard]] std::string_view GetSkillName(int32_t skill_id) const;

 private:
  StringTable items_;
  StringTable item_messages_;
  StringTable mobs_;
  StringTable npcs_;
  StringTable maps_;
  StringTable skills_;
  StringTable jobs_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_STRING_INFO_H_
