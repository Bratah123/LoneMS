/*
 * Information about Evolution System core system from WZ files
 * @author Brandon
 */
#include "wz/core_info.h"

#include <algorithm>
#include <stdexcept>

#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_loader.h"

namespace lonems::wz {
namespace {

constexpr int32_t kFirstLink = 1;
constexpr int32_t kLastLink = 9;

uint16_t LinkBit(const int32_t link) {
  return link >= kFirstLink && link <= kLastLink
             ? static_cast<uint16_t>(1U << (link - kFirstLink))
             : 0;
}

void ReadCoreLists(CoreSpec& core, const WzProperty spec) {
  for (const WzProperty link : spec["allowedMapID"]) {
    core.allowed_map_mask |= LinkBit(link.GetInt());
  }
  const WzProperty add = spec["Ctrl_addMob"];
  core.mob_id = add.GetInt("mobID", 0);
  for (const WzProperty field : add) {
    const auto link = util::ParseInt32(field.name());
    if (!link || LinkBit(*link) == 0) {
      continue;
    }
    for (const WzProperty point : field) {
      core.regen_points.push_back({.link = *link,
                                   .x = point.GetInt("regenPointX", 0),
                                   .y = point.GetInt("regenPointY", 0)});
    }
  }
  const WzProperty reward = spec["Ctrl_reward"];
  core.reward_type = reward.GetInt("type", 0);
  for (const WzProperty item : reward) {
    if (util::ParseInt32(item.name()) && item.GetInt() > 0) {
      core.rewards.push_back(item.GetInt());
    }
  }
}

}  // namespace

bool CoreSpec::AppliesToLink(const int32_t link) const {
  const uint16_t bit = LinkBit(link);
  return bit != 0 && (allowed_map_mask == 0 || (allowed_map_mask & bit) != 0);
}

CoreInfo CoreInfo::Load(const WzPackage& item_wz) {
  CoreInfo result;
  const WzProperty image = item_wz.root().Resolve("Install/0360.img");
  result.cores_.reserve(image.child_count());
  for (const WzProperty item : image) {
    const WzProperty spec = item["corespec"];
    const auto id = util::ParseInt32(item.name());
    if (!spec || !id) {
      continue;
    }
    CoreSpec& core = result.cores_.emplace_back();
    core.core_id = *id;
    core.shape = spec.GetInt("shape", 0);
    core.slot_max = item["info"].GetInt("slotMax", 1);
    core.not_consume = spec.GetInt("notConsume", 0) != 0;
    core.mob_lv = spec.GetInt("Ctrl_mobLv", 0);
    core.mob_hp_rate = spec.GetInt("Ctrl_mobHPRate", 0);
    core.mob_attack_rate = spec.GetInt("Ctrl_mobAttackRate", 0);
    core.mob_defense_rate = spec.GetInt("Ctrl_mobDefenseRate", 0);
    core.mob_rate = spec.GetInt("Ctrl_mobRate", 0);
    core.mob_rate_special = spec.GetInt("Ctrl_mobRateSpecial", 0);
    core.party_exp = spec.GetInt("Ctrl_partyExp", 0);
    core.party_exp_special = spec.GetInt("Ctrl_partyExpSpecial", 0);
    core.drop_rate = spec.GetInt("Ctrl_dropRate", 0);
    core.drop_rate_special = spec.GetInt("Ctrl_dropRateSpecial", 0);
    core.drop_rate_herb = spec.GetInt("Ctrl_dropRate_Herb", 0);
    core.drop_rate_mineral = spec.GetInt("Ctrl_dropRate_Mineral", 0);
    core.drop_rare_equip = spec.GetInt("Ctrl_dropRareEquip", 0);
    const WzProperty mission = spec["Ctrl_addMission"];
    core.quest_id = mission.GetInt("questID", 0);
    core.mission_map = mission.GetInt("mapID", 0);
    core.background = spec["Ctrl_change_BackGrnd"].GetInt("val", 0);
    core.mob_skin = spec["Ctrl_change_Mob"]["val"].GetString();
    core.bgm = spec["Ctrl_change_BGM"]["val"].GetString();
    ReadCoreLists(core, spec);
  }
  if (result.cores_.empty()) {
    throw std::runtime_error("CoreInfo: no core specs in Install/0360.img");
  }
  std::ranges::sort(result.cores_, {}, &CoreSpec::core_id);
  util::LogInfo("[Wz] CoreInfo: {} cores.", result.cores_.size());
  return result;
}

const CoreInfo& CoreInfo::Get() { return GameData::Get().core_info(); }

const CoreSpec* CoreInfo::Find(const int32_t core_id) const {
  return util::FindSorted(cores_, core_id, &CoreSpec::core_id);
}

}  // namespace lonems::wz
