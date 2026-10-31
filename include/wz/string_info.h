#ifndef LONEMS_WZ_STRING_INFO_H_
#define LONEMS_WZ_STRING_INFO_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

// One String.wz entry (compact 8-byte {id, text_offset} into package strings)
struct StringEntry {
  int32_t id = 0;
  uint32_t text_offset = 0;
};

class StringTable {
 public:
  [[nodiscard]] const StringEntry* Find(const int32_t id) const noexcept {
    size_t len = ids_.size();
    if (len == 0) {
      return nullptr;
    }
    const int32_t* base = ids_.data();
    while (len > 1) {
      const size_t half = len >> 1;
      base += (base[half] <= id) ? half : 0;
      len -= half;
    }
    return *base == id ? &entries_[static_cast<size_t>(base - ids_.data())]
                       : nullptr;
  }
  [[nodiscard]] std::string_view FindText(const int32_t id) const noexcept {
    const StringEntry* entry = Find(id);
    return entry != nullptr ? Text(*entry) : std::string_view{};
  }
  [[nodiscard]] std::string_view Text(const StringEntry& entry) const noexcept {
    return entry.text_offset == 0 ? std::string_view{}
                                  : package_->string(entry.text_offset);
  }
  [[nodiscard]] std::string_view Detail(
      const StringEntry& entry) const noexcept {
    if (detail_offsets_.empty()) {
      return {};
    }
    const auto index = static_cast<size_t>(&entry - entries_.data());
    const uint32_t offset = index < detail_offsets_.size()
                                ? detail_offsets_[index]
                                : 0U;
    return offset == 0 ? std::string_view{} : package_->string(offset);
  }
  [[nodiscard]] std::span<const StringEntry> entries() const {
    return entries_;
  }

 private:
  friend class StringInfo;

  const WzPackage* package_ = nullptr;
  std::vector<int32_t> ids_;
  std::vector<StringEntry> entries_;
  std::vector<uint32_t> detail_offsets_;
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

  [[nodiscard]] std::string_view GetItemName(
      const int32_t item_id) const noexcept {
    return items_.FindText(item_id);
  }
  [[nodiscard]] std::string_view GetMobName(
      const int32_t template_id) const noexcept {
    return mobs_.FindText(template_id);
  }
  [[nodiscard]] std::string_view GetNpcName(
      const int32_t template_id) const noexcept {
    return npcs_.FindText(template_id);
  }
  [[nodiscard]] std::string_view GetMapName(
      const int32_t field_id) const noexcept {
    return maps_.FindText(field_id);
  }
  [[nodiscard]] std::string_view GetSkillName(
      const int32_t skill_id) const noexcept {
    return skills_.FindText(skill_id);
  }

 private:
  StringTable items_;
  StringTable mobs_;
  StringTable npcs_;
  StringTable maps_;
  StringTable skills_;
  StringTable jobs_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_STRING_INFO_H_
