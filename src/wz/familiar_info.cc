#include "wz/familiar_info.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <vector>

#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

std::optional<int32_t> ParseId(std::string_view text) {
  if (text.ends_with(".img")) {
    text.remove_suffix(4);
  }
  int32_t value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

std::string_view FormatImageName(const int32_t id,
                                 std::array<char, 20>& buffer) {
  const auto result =
      std::format_to_n(buffer.data(), buffer.size(), "{:07}.img", id);
  return {buffer.data(),
          std::min(static_cast<size_t>(result.size), buffer.size())};
}

template <typename T, typename Key>
const T* FindSorted(const std::vector<T>& values, const int32_t id, Key key) {
  const auto found = std::ranges::lower_bound(values, id, {}, key);
  return found != values.end() && std::invoke(key, *found) == id ? &*found
                                                                 : nullptr;
}

std::vector<FamiliarSkill> LoadSkills(const WzPackage& skill_wz) {
  std::vector<FamiliarSkill> skills;
  for (const WzProperty entry : skill_wz.root()["FamiliarSkill.img"]) {
    const std::optional<int32_t> id = ParseId(entry.name());
    if (!id) {
      continue;
    }
    FamiliarSkill skill;
    skill.skill_id = *id;
    uint32_t seen = 0;
    const auto mark = [&](const uint32_t bit) {
      const uint32_t mask = uint32_t{1} << bit;
      if ((seen & mask) != 0U) {
        return false;
      }
      seen |= mask;
      return true;
    };
    for (const WzProperty child : entry) {
      const std::string_view key = child.name();
      if (key == "interval") {
        if (mark(0)) skill.interval = child.GetInt(0);
      } else if (key == "time") {
        if (mark(1)) skill.time = child.GetInt(0);
      } else if (key == "speed") {
        if (mark(2)) skill.speed = child.GetInt(0);
      } else if (key == "prop") {
        if (mark(3)) skill.prop = child.GetInt(0);
      } else if (key == "targetCount") {
        if (mark(4)) skill.target_count = child.GetInt(0);
      } else if (key == "attackCount") {
        if (mark(5)) skill.attack_count = child.GetInt(0);
      } else if (key == "knockback") {
        if (mark(6)) skill.knockback = child.GetInt(0);
      } else if (key == "attract") {
        if (mark(7)) skill.attract = child.GetInt(0);
      } else if (key == "stun") {
        if (mark(8)) skill.stun = child.GetInt(0);
      } else if (key == "slow") {
        if (mark(9)) skill.slow = child.GetInt(0);
      } else if (key == "poison") {
        if (mark(10)) skill.poison = child.GetInt(0);
      } else if (key == "lt") {
        if (mark(11)) skill.lt = child.GetVector();
      } else if (key == "rb") {
        if (mark(12)) skill.rb = child.GetVector();
      }
    }
    skills.push_back(skill);
  }
  std::ranges::sort(skills, {}, &FamiliarSkill::skill_id);
  skills.shrink_to_fit();
  return skills;
}

}  // namespace

FamiliarInfo FamiliarInfo::Load(const WzPackage& character_wz,
                                const WzPackage& etc_wz,
                                const WzPackage& skill_wz, const MobInfo& mobs,
                                const ItemInfo& items) {
  FamiliarInfo info;
  info.skills_ = LoadSkills(skill_wz);
  const WzProperty images = character_wz.root()["Familiar"];
  std::array<char, 20> img_name{};
  for (const WzProperty entry : etc_wz.root()["FamiliarInfo.img"]) {
    const std::optional<int32_t> id = ParseId(entry.name());
    const int32_t mob_id = entry.GetInt("mob", 0);
    if (!id || mob_id == 0) {
      continue;
    }
    const WzProperty image = images[FormatImageName(*id, img_name)];
    const WzProperty image_info = image["info"];
    const WzProperty skill_node = image_info["skill"];
    const int32_t skill_id = skill_node.GetInt("id", 0);
    const bool walks = image["jump"] && image["move"];
    if (!image_info || !(walks || image["fly"]) ||
        info.GetSkill(skill_id) == nullptr) {
      continue;
    }
    const MobTemplate* mob = mobs.GetMobTemplate(mob_id);
    info.familiars_.push_back(
        {.familiar_id = *id,
         .mob_id = mob_id,
         .card_item_id = entry.GetInt("consume", 0),
         .passive_item_id = entry.GetInt("passive", 0),
         .skill_id = skill_id,
         .effect_after = skill_node.GetInt("effectAfter", 0),
         .level = image_info.GetInt("level", mob != nullptr ? mob->level() : 0),
         .pad = image_info.GetInt("pad", mob != nullptr ? mob->pa_damage() : 0),
         .grade = image_info.GetInt("grade", 0),
         .range = image_info.GetInt("range", 0)});
  }
  if (info.familiars_.empty()) {
    throw std::runtime_error("FamiliarInfo: no familiar could be built");
  }
  info.familiars_.shrink_to_fit();
  std::ranges::sort(info.familiars_, {}, &FamiliarTemplate::familiar_id);
  info.by_card_.reserve(info.familiars_.size());
  for (size_t index = 0; index < info.familiars_.size(); ++index) {
    info.by_card_.push_back(static_cast<uint32_t>(index));
    const int32_t passive_id = info.familiars_[index].passive_item_id;
    const ItemTemplate* item = items.GetItem(passive_id);
    if (item == nullptr || std::ranges::contains(info.passives_, passive_id,
                                                 &FamiliarPassive::item_id)) {
      continue;
    }
    const ItemSpecInts spec_ints = item->spec_ints();
    const ItemFamiliarPassiveSpec* extra =
        items.GetFamiliarPassiveSpec(passive_id);
    FamiliarPassive passive{
        .item_id = passive_id,
        .interval = spec_ints.Has(ItemSpecInt::kInterval)
                        ? item->spec_interval()
                        : kFamiliarDefaultPassiveInterval,
        .start_time = item->spec_start_time(),
        .party_target = item->spec_familiar_passive_skill_target() != 0,
        .reward_meso = extra != nullptr ? extra->reward_meso : 0,
        .inc_fatigue = item->spec_inc_fatigue(),
        .dec_fatigue = extra != nullptr ? extra->dec_fatigue : 0,
        .fatigue_targets = {}};
    if (extra != nullptr && !extra->fatigue_targets.empty()) {
      passive.fatigue_targets.assign(extra->fatigue_targets.begin(),
                                     extra->fatigue_targets.end());
      passive.fatigue_targets.shrink_to_fit();
    }
    info.passives_.push_back(std::move(passive));
  }
  std::ranges::sort(info.by_card_, {}, [&](const uint32_t index) {
    return info.familiars_[index].card_item_id;
  });
  std::ranges::sort(info.passives_, {}, &FamiliarPassive::item_id);
  info.passives_.shrink_to_fit();
  const WzProperty blocked =
      etc_wz.root()["FamiliarBlockInfo.img"]["blockFamiliarByFieldID"];
  info.blocked_fields_.reserve(blocked.child_count());
  for (const WzProperty field : blocked) {
    info.blocked_fields_.push_back(field.GetInt(0));
  }
  std::ranges::sort(info.blocked_fields_);
  info.blocked_fields_.shrink_to_fit();
  return info;
}

const FamiliarInfo& FamiliarInfo::Get() {
  return GameData::Get().familiar_info();
}

const FamiliarTemplate* FamiliarInfo::GetFamiliar(
    const int32_t familiar_id) const {
  return FindSorted(familiars_, familiar_id, &FamiliarTemplate::familiar_id);
}

const FamiliarTemplate* FamiliarInfo::GetFamiliarByCard(
    const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(
      by_card_, item_id, {},
      [&](const uint32_t index) { return familiars_[index].card_item_id; });
  if (found == by_card_.end() || familiars_[*found].card_item_id != item_id) {
    return nullptr;
  }
  return &familiars_[*found];
}

const FamiliarSkill* FamiliarInfo::GetSkill(const int32_t skill_id) const {
  return FindSorted(skills_, skill_id, &FamiliarSkill::skill_id);
}

const FamiliarPassive* FamiliarInfo::GetPassive(const int32_t item_id) const {
  return FindSorted(passives_, item_id, &FamiliarPassive::item_id);
}

bool FamiliarInfo::IsBlockedField(const int32_t field_id) const {
  return std::ranges::binary_search(blocked_fields_, field_id);
}

}  // namespace lonems::wz
