#include "wz/commerce_info.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "util/log.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

constexpr std::string_view kSkillAble = "able";
constexpr int32_t kFirstVesselSkill = 80011001;
constexpr int32_t kVoyageFieldType = 56;
constexpr int32_t kMerchantUnionFieldType = 57;
constexpr int32_t kNoKey = -1;

std::optional<uint8_t> ReadKey(const WzProperty node,
                               const std::string_view child) {
  const int32_t value = node.GetInt(child, kNoKey);
  if (value < 0 || !std::in_range<uint8_t>(value)) {
    return std::nullopt;
  }
  return static_cast<uint8_t>(value);
}

std::optional<CommerceGoodsType> ParseGoodsType(const std::string_view text) {
  if (text == "normal") {
    return CommerceGoodsType::kNormal;
  }
  if (text == "special") {
    return CommerceGoodsType::kSpecial;
  }
  if (text == "quest") {
    return CommerceGoodsType::kQuest;
  }
  if (text == "rare") {
    return CommerceGoodsType::kRare;
  }
  return std::nullopt;
}

struct PendingLocal {
  CommerceLocal local;
  size_t mob_offset = 0;
  size_t mob_count = 0;
  size_t time_offset = 0;
  size_t time_count = 0;
  size_t item_offset = 0;
  size_t item_count = 0;
};

void ReadLocal(const WzProperty node, const uint8_t key,
               std::vector<int32_t>& mobs,
               std::vector<CommerceTimeAdvance>& times,
               std::vector<CommerceItemAdvance>& items, PendingLocal& pending) {
  CommerceLocal& local = pending.local;
  local.key = key;
  local.title = std::string(node["title"].GetString());
  local.time_sec = node.GetInt("time sec", 0);
  local.energy = node.GetInt("energy", 0);
  pending.mob_offset = mobs.size();
  for (const WzProperty mob : node["mob"]) {
    mobs.push_back(mob.GetInt(0));
  }
  pending.mob_count = mobs.size() - pending.mob_offset;
  pending.time_offset = times.size();
  for (const WzProperty advance : node["time adv"]) {
    const auto percent = util::ParseInt32(advance.name());
    if (percent) {
      times.push_back({.percent = *percent, .bonus = advance.GetInt(0)});
    }
  }
  pending.time_count = times.size() - pending.time_offset;
  std::sort(times.begin() + static_cast<std::ptrdiff_t>(pending.time_offset),
            times.end(),
            [](const auto& a, const auto& b) { return a.percent < b.percent; });
  pending.item_offset = items.size();
  for (const WzProperty advance : node["item adv"]) {
    const auto item_id = util::ParseInt32(advance.name());
    if (item_id) {
      items.push_back({.item_id = *item_id, .percent = advance.GetInt(0)});
    }
  }
  pending.item_count = items.size() - pending.item_offset;
  const WzProperty active = node["active"];
  if (active && active.child_count() != 0) {
    local.has_active = true;
    local.license_coin = active.GetInt("coin", 0);
    for (const WzProperty sailing : active["sailing"]) {
      const auto destination = util::ParseInt32(sailing.name());
      if (destination && std::in_range<uint8_t>(*destination)) {
        local.required_destination = static_cast<uint8_t>(*destination);
        local.required_voyages = sailing.GetInt(0);
      }
    }
  }
}

void ReadVessel(const WzProperty node, const uint8_t rank,
                CommerceVessel& vessel) {
  vessel.rank = rank;
  vessel.name = std::string(node["name"].GetString());
  vessel.energy = node.GetInt("energy", 0);
  vessel.pad = node.GetInt("pad", 0);
  vessel.coin = node.GetInt("coin", 0);
  for (const WzProperty skill : node["skill"]) {
    const auto skill_id = util::ParseInt32(skill.name());
    if (!skill_id) {
      continue;
    }
    const int32_t index = *skill_id - kFirstVesselSkill;
    if (index >= 0 && std::cmp_less(index, vessel.skills.size())) {
      vessel.skills[static_cast<size_t>(index)] =
          skill.GetString() == kSkillAble;
    }
  }
  for (const WzProperty level : node["level"]) {
    const auto number = util::ParseInt32(level.name());
    if (!number || *number < 1 ||
        std::cmp_greater(*number, vessel.levels.size())) {
      continue;
    }
    vessel.levels[static_cast<size_t>(*number - 1)] = {
        .cargo = level.GetInt("cargo", 0),
        .sailing_exp = level.GetInt("sailing exp", 0)};
    vessel.level_count = std::max(vessel.level_count, *number);
  }
}

void ReadGoods(const WzProperty image, std::vector<CommerceGoods>& goods,
               std::vector<CommerceShipGear>& gear) {
  for (const WzProperty item : image) {
    const auto item_id = util::ParseInt32(item.name());
    if (!item_id) {
      continue;
    }
    const WzProperty info = item["info"];
    const WzProperty commerce = info["commerce"];
    if (commerce) {
      const auto type = ParseGoodsType(commerce["type"].GetString());
      if (!type) {
        util::LogWarn("[Wz] commerce goods {}: unknown type '{}'", *item_id,
                      commerce["type"].GetString());
        continue;
      }
      goods.push_back({.item_id = *item_id,
                       .type = *type,
                       .coin_price = commerce.GetInt("coinprice", 0),
                       .day_quantity = commerce.GetInt("dayquantity", 0),
                       .spot = ReadKey(commerce, "spot"),
                       .open_location = ReadKey(commerce, "openlocation"),
                       .quest_id = commerce.GetInt("quest", 0)});
      continue;
    }
    const WzProperty spec = info["spec"];
    const CommerceShipGear entry{
        .item_id = *item_id,
        .power_up = spec.GetInt("powerup", 0),
        .cooltime_down = spec.GetInt("cooltimedown", 0),
        .attack_count_up = spec.GetInt("attackcountup", 0)};
    if (entry.power_up != 0 || entry.cooltime_down != 0 ||
        entry.attack_count_up != 0) {
      gear.push_back(entry);
    }
  }
}

void ReadTransfer(const WzProperty image, CommerceTransfer& transfer) {
  for (const WzProperty target : image["WhiteListTo"]) {
    transfer.targets.push_back(target.GetInt(0));
  }
  std::ranges::sort(transfer.targets);
  transfer.npc_cost = image["Npc"].GetInt("cost", 0);
  transfer.npc_prop = image["Npc"].GetInt("prop", 0);
  for (const WzProperty item : image["Item"]) {
    const auto item_id = util::ParseInt32(item.name());
    if (item_id) {
      transfer.items.push_back(
          {.item_id = *item_id, .prop = item.GetInt("prop", 0)});
    }
  }
  std::ranges::sort(transfer.items, {}, &CommerceTransferItem::item_id);
}

void ReadActionBars(const WzProperty bars,
                    std::vector<CommerceActionBar>& out) {
  for (const WzProperty bar : bars) {
    const auto bar_id = util::ParseInt32(bar.name());
    const int32_t field_type = bar["info"].GetInt("fieldType", 0);
    if (!bar_id || (field_type != kVoyageFieldType &&
                    field_type != kMerchantUnionFieldType)) {
      continue;
    }
    CommerceActionBar entry{.bar_id = *bar_id, .field_type = field_type};
    for (const WzProperty slot : bar) {
      if (slot.name() == "info" || entry.skill_count == entry.skills.size()) {
        continue;
      }
      const auto skill_id = util::ParseInt32(slot["id"].GetString());
      if (skill_id) {
        entry.skills[entry.skill_count++] = *skill_id;
      }
    }
    out.push_back(entry);
  }
  std::ranges::sort(out, {}, &CommerceActionBar::bar_id);
}

}  // namespace

const CommerceVesselLevel* CommerceVessel::Level(const int32_t level) const {
  if (level < 1 || level > level_count) {
    return nullptr;
  }
  return &levels[static_cast<size_t>(level - 1)];
}

bool CommerceTransfer::IsTarget(const int32_t item_id) const {
  return std::ranges::binary_search(targets, item_id);
}

const CommerceTransferItem* CommerceTransfer::FindItem(
    const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(items, item_id, {},
                                              &CommerceTransferItem::item_id);
  return found != items.end() && found->item_id == item_id ? &*found : nullptr;
}

bool CommerceActionBar::HasSkill(const int32_t skill_id) const {
  return std::ranges::contains(skill_ids(), skill_id);
}

CommerceInfo CommerceInfo::Load(const WzPackage& etc_wz,
                                const WzPackage& item_wz) {
  CommerceInfo info;
  const WzProperty commerce = etc_wz.root()["commerce.img"];
  std::vector<PendingLocal> pending;
  for (const WzProperty node : commerce["local"]) {
    const auto key = util::ParseInt32(node.name());
    if (!key || !std::in_range<uint8_t>(*key)) {
      continue;
    }
    PendingLocal next;
    ReadLocal(node, static_cast<uint8_t>(*key), info.local_mobs_,
              info.time_advances_, info.item_advances_, next);
    pending.push_back(std::move(next));
  }
  info.local_mobs_.shrink_to_fit();
  info.time_advances_.shrink_to_fit();
  info.item_advances_.shrink_to_fit();
  std::ranges::sort(pending, {},
                    [](const PendingLocal& entry) { return entry.local.key; });
  info.locals_.reserve(pending.size());
  for (PendingLocal& entry : pending) {
    entry.local.mobs = std::span<const int32_t>(info.local_mobs_)
                           .subspan(entry.mob_offset, entry.mob_count);
    entry.local.time_advances =
        std::span<const CommerceTimeAdvance>(info.time_advances_)
            .subspan(entry.time_offset, entry.time_count);
    entry.local.item_advances =
        std::span<const CommerceItemAdvance>(info.item_advances_)
            .subspan(entry.item_offset, entry.item_count);
    info.locals_.push_back(std::move(entry.local));
  }
  for (const WzProperty node : commerce["vessel"]) {
    const auto rank = util::ParseInt32(node.name());
    if (!rank || *rank < 0 || !std::in_range<uint8_t>(*rank)) {
      continue;
    }
    if (std::cmp_greater_equal(*rank, info.vessels_.size())) {
      info.vessels_.resize(static_cast<size_t>(*rank) + 1);
    }
    ReadVessel(node, static_cast<uint8_t>(*rank),
               info.vessels_[static_cast<size_t>(*rank)]);
  }
  ReadGoods(item_wz.root().Resolve("Install/0310.img"), info.goods_,
            info.ship_gear_);
  std::ranges::sort(info.goods_, {}, &CommerceGoods::item_id);
  std::ranges::sort(info.ship_gear_, {}, &CommerceShipGear::item_id);
  ReadTransfer(etc_wz.root()["ItemOptionTransfer.img"], info.transfer_);
  ReadActionBars(etc_wz.root().Resolve("ActionBar.img/ActionBar"),
                 info.action_bars_);
  return info;
}

const CommerceInfo& CommerceInfo::Get() {
  return GameData::Get().commerce_info();
}

const CommerceLocal* CommerceInfo::FindLocal(const int32_t key) const {
  const auto found = std::ranges::lower_bound(
      locals_, key, {},
      [](const CommerceLocal& l) { return static_cast<int32_t>(l.key); });
  return found != locals_.end() && std::cmp_equal(found->key, key) ? &*found
                                                                   : nullptr;
}

const CommerceVessel* CommerceInfo::FindVessel(const int32_t rank) const {
  if (rank < 0 || std::cmp_greater_equal(rank, vessels_.size()) ||
      vessels_[static_cast<size_t>(rank)].level_count == 0) {
    return nullptr;
  }
  return &vessels_[static_cast<size_t>(rank)];
}

const CommerceGoods* CommerceInfo::FindGoods(const int32_t item_id) const {
  const auto found =
      std::ranges::lower_bound(goods_, item_id, {}, &CommerceGoods::item_id);
  return found != goods_.end() && found->item_id == item_id ? &*found : nullptr;
}

const CommerceShipGear* CommerceInfo::FindShipGear(
    const int32_t item_id) const {
  const auto found = std::ranges::lower_bound(ship_gear_, item_id, {},
                                              &CommerceShipGear::item_id);
  return found != ship_gear_.end() && found->item_id == item_id ? &*found
                                                                : nullptr;
}

const CommerceActionBar* CommerceInfo::FindActionBar(
    const int32_t bar_id) const {
  const auto found = std::ranges::lower_bound(action_bars_, bar_id, {},
                                              &CommerceActionBar::bar_id);
  return found != action_bars_.end() && found->bar_id == bar_id ? &*found
                                                                : nullptr;
}

}  // namespace lonems::wz
