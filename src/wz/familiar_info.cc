#include "wz/familiar_info.h"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

// spec/reward/type 1 gives meso, type 0 has no traced effect
constexpr int32_t kFamiliarRewardMeso = 1;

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
    skills.push_back({.skill_id = *id,
                      .interval = entry.GetInt("interval", 0),
                      .time = entry.GetInt("time", 0),
                      .speed = entry.GetInt("speed", 0),
                      .prop = entry.GetInt("prop", 0),
                      .target_count = entry.GetInt("targetCount", 0),
                      .attack_count = entry.GetInt("attackCount", 0),
                      .knockback = entry.GetInt("knockback", 0),
                      .attract = entry.GetInt("attract", 0),
                      .stun = entry.GetInt("stun", 0),
                      .slow = entry.GetInt("slow", 0),
                      .poison = entry.GetInt("poison", 0),
                      .lt = entry["lt"].GetVector(),
                      .rb = entry["rb"].GetVector()});
  }
  std::ranges::sort(skills, {}, &FamiliarSkill::skill_id);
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
  for (const WzProperty entry : etc_wz.root()["FamiliarInfo.img"]) {
    const std::optional<int32_t> id = ParseId(entry.name());
    const int32_t mob_id = entry.GetInt("mob", 0);
    if (!id || mob_id == 0) {
      continue;
    }
    const WzProperty image = images[std::format("{:07}.img", *id)];
    const WzProperty image_info = image["info"];
    const int32_t skill_id = image_info["skill"].GetInt("id", 0);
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
         .effect_after = image_info["skill"].GetInt("effectAfter", 0),
         .level = image_info.GetInt("level", mob != nullptr ? mob->level() : 0),
         .pad = image_info.GetInt("pad", mob != nullptr ? mob->pa_damage() : 0),
         .grade = image_info.GetInt("grade", 0),
         .range = image_info.GetInt("range", 0)});
  }
  if (info.familiars_.empty()) {
    throw std::runtime_error("FamiliarInfo: no familiar could be built");
  }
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
    const WzProperty spec = item->spec();
    const WzProperty reward = spec["reward"];
    info.passives_.push_back(
        {.item_id = passive_id,
         .interval = spec.GetInt("interval", kFamiliarDefaultPassiveInterval),
         .start_time = spec.GetInt("startTime", 0),
         .party_target = spec.GetInt("familiarPassiveSkillTarget", 0) != 0,
         .reward_meso = reward.GetInt("type", 0) == kFamiliarRewardMeso
                            ? reward.GetInt("meso", 0)
                            : 0,
         .inc_fatigue = spec.GetInt("incFatigue", 0),
         .dec_fatigue = spec["familiar"].GetInt("decFatigue", 0),
         .fatigue_targets = {}});
    for (const WzProperty target : spec["familiar"]["targetList"]) {
      info.passives_.back().fatigue_targets.push_back(
          static_cast<uint32_t>(target.GetInt(0)));
    }
  }
  std::ranges::sort(info.by_card_, {}, [&](const uint32_t index) {
    return info.familiars_[index].card_item_id;
  });
  std::ranges::sort(info.passives_, {}, &FamiliarPassive::item_id);
  for (const WzProperty field :
       etc_wz.root()["FamiliarBlockInfo.img"]["blockFamiliarByFieldID"]) {
    info.blocked_fields_.push_back(field.GetInt(0));
  }
  std::ranges::sort(info.blocked_fields_);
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
