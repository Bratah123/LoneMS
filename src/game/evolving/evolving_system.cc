
#include "game/evolving/evolving_system.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/level.h"
#include "game/constants/mob/evolving_constants.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/quest/quest_act.h"
#include "net/packets/wvs_context/evolving_packet.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_android.h"
#include "user/companion/user_companion.h"
#include "user/companion/user_familiars.h"
#include "user/companion/user_pets.h"
#include "user/companion/user_summoned.h"
#include "user/field/user_rune_stone.h"
#include "user/inventory/user_evolving.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/inventory/user_item_use.h"
#include "user/inventory/user_monster_book.h"
#include "user/inventory/user_shop.h"
#include "user/inventory/user_trunk.h"
#include "user/look/user_look.h"
#include "user/migration/user_migration.h"
#include "user/migration/user_save.h"
#include "user/profession/user_profession.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/social/user_friends.h"
#include "user/social/user_guild.h"
#include "user/social/user_mini_room.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_inner_ability.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/core_info.h"
#include "wz/wz_loader.h"

namespace lonems::game::evolving {
namespace {

using character::CharacterData;
using character::Core;
namespace wire = net::packets::evolving;

constexpr int32_t kOpenField6Quest = 1810;
constexpr int32_t kWarmUpQuest = 1820;
constexpr int32_t kDisguiseQuest = 1821;
constexpr int32_t kFightingFitQuest = 1829;
constexpr int32_t kEnergyDistributionQuest = 1836;
constexpr int32_t kOpenCircuitSlot1Quest = 1814;
constexpr int32_t kOpenCircuitSlot2Quest = 1815;
constexpr uint8_t kCircuitType = std::to_underlying(SlotType::kCircuit);
constexpr uint8_t kInventoryType = std::to_underlying(SlotType::kInventory);

bool SlotInRange(const CoreSlot slot) {
  return (slot.type == SlotType::kCircuit && slot.pos < kMaxCoreCircuitSlots) ||
         (slot.type == SlotType::kInventory &&
          slot.pos < kMaxCoreInventorySlots);
}

bool QuestComplete(const CharacterData& data, const uint16_t quest) {
  return std::ranges::binary_search(data.quest_complete(), quest, {},
                                    &character::QuestComplete::quest_id);
}

// EvolvingSystemHelper::IsCircuitSlotOpened 0x725480
bool FitsCircuitSlot(const CharacterData& data, const size_t pos,
                     const wz::CoreSpec& spec) {
  if (pos < 6) {
    return spec.shape == 1 &&
           (pos < 3 || QuestComplete(data, kOpenCircuitSlot1Quest));
  }
  if (pos == 6) {
    return spec.shape == 2 && QuestComplete(data, kOpenCircuitSlot2Quest);
  }
  return pos < kMaxCoreCircuitSlots && spec.shape == 3;
}

// EvolvingSystemHelper::IsFieldOpened 0x725D10
bool FieldOpened(const CharacterData& data, const int32_t link) {
  return link >= 1 && link <= 9 &&
         (link < 6 || QuestComplete(data, static_cast<uint16_t>(
                                              kOpenField6Quest + link - 6)));
}

bool CoreMissionAllowed(const CharacterData& data, const wz::CoreSpec& spec) {
  if (spec.quest_id != 0) {
    if (!FieldOpened(data, spec.mission_map)) {
      return false;
    }
    if (spec.quest_id >= kOpenField6Quest &&
        spec.quest_id <= kOpenCircuitSlot2Quest &&
        QuestComplete(data, static_cast<uint16_t>(spec.quest_id))) {
      return false;
    }
    return spec.quest_id != kOpenCircuitSlot2Quest ||
           QuestComplete(data, kOpenCircuitSlot1Quest);
  }
  if (spec.mob_id != 0 && !spec.regen_points.empty()) {
    const int32_t link = spec.regen_points.front().link;
    if (std::ranges::all_of(spec.regen_points,
                            [link](const wz::CoreRegenPoint& point) {
                              return point.link == link;
                            })) {
      return FieldOpened(data, link);
    }
  }
  return true;
}

// EvolvingSystemHelper::CheckCircuitCoreSet 0x726C10
bool ConflictingCores(const wz::CoreSpec& candidate,
                      const wz::CoreSpec& other) {
  if (candidate.core_id == other.core_id) {
    return true;
  }
  if (candidate.quest_id != 0 || other.quest_id != 0) {
    return candidate.mission_map != 0 &&
           candidate.mission_map == other.mission_map;
  }
  constexpr std::array kFunctions{
      &wz::CoreSpec::mob_lv,           &wz::CoreSpec::mob_hp_rate,
      &wz::CoreSpec::mob_rate,         &wz::CoreSpec::mob_attack_rate,
      &wz::CoreSpec::mob_defense_rate, &wz::CoreSpec::mob_rate_special,
      &wz::CoreSpec::party_exp,        &wz::CoreSpec::party_exp_special,
      &wz::CoreSpec::mob_id,           &wz::CoreSpec::drop_rate,
      &wz::CoreSpec::drop_rate_herb,   &wz::CoreSpec::drop_rate_mineral,
      &wz::CoreSpec::drop_rare_equip,  &wz::CoreSpec::drop_rate_special,
      &wz::CoreSpec::background};
  return (candidate.reward_type != 0 &&
          candidate.reward_type == other.reward_type) ||
         (!candidate.mob_skin.empty() && !other.mob_skin.empty()) ||
         (!candidate.bgm.empty() && !other.bgm.empty()) ||
         std::ranges::any_of(kFunctions, [&](const auto key) {
           return candidate.*key != 0 && other.*key != 0;
         });
}

bool NeedsReward(const wz::CoreSpec& spec, const int32_t type) {
  switch (type) {
    case 1:
      return spec.drop_rate_herb != 0;
    case 2:
      return spec.drop_rate_mineral != 0;
    case 3:
      return spec.drop_rare_equip != 0;
    default:
      return false;
  }
}

bool CanSetCircuitCore(const CharacterData& data, const Circuit& circuit,
                       const size_t pos, const wz::CoreSpec& candidate) {
  if (!FitsCircuitSlot(data, pos, candidate) ||
      !CoreMissionAllowed(data, candidate)) {
    return false;
  }
  std::array<bool, 4> rewards{};
  for (size_t index = 0; index < circuit.size(); ++index) {
    if (index == pos || circuit[index] == 0) {
      continue;
    }
    const auto* other = wz::CoreInfo::Get().Find(circuit[index]);
    if (other == nullptr) {
      continue;
    }
    if (ConflictingCores(candidate, *other)) {
      return false;
    }
    if (other->reward_type > 0 &&
        static_cast<size_t>(other->reward_type) < rewards.size()) {
      rewards[static_cast<size_t>(other->reward_type)] = true;
    }
  }
  for (size_t i = 1; i < rewards.size(); ++i) {
    if (NeedsReward(candidate, static_cast<int32_t>(i)) && !rewards[i]) {
      return false;
    }
  }
  return true;
}

bool CanRemoveCircuitCore(const Circuit& circuit, const wz::CoreSpec& src) {
  return src.reward_type == 0 ||
         std::ranges::none_of(circuit, [&](const int32_t id) {
           const auto* spec = wz::CoreInfo::Get().Find(id);
           return spec != nullptr && NeedsReward(*spec, src.reward_type);
         });
}

using Inventory = std::array<Core, kMaxCoreInventorySlots>;

Inventory ReadInventory(const std::span<const Core> records) {
  Inventory inventory{};
  for (const Core& core : records) {
    if (core.slot_type == kInventoryType && core.slot < inventory.size()) {
      inventory[core.slot] = core;
    }
  }
  return inventory;
}

struct CoreInventoryPlan {
  Inventory inventory;
  std::array<wire::CoreChange, kMaxCoreInventorySlots> changes{};
  size_t size = 0;

  void Change(const size_t pos, const wire::InvenOperation op) {
    changes[size++] = {.op = op, .pos = static_cast<uint8_t>(pos)};
  }

  void Apply(std::vector<Core>& records) const {
    records.reserve(kMaxCoreInventorySlots + kMaxCoreCircuitSlots);
    std::erase_if(records, [](const Core& core) {
      return core.slot_type == kInventoryType &&
             core.slot < kMaxCoreInventorySlots;
    });
    for (const Core& core : inventory) {
      if (core.core_id != 0) {
        records.push_back(core);
      }
    }
  }
};

bool PlanCoreGain(CoreInventoryPlan& plan, const wz::CoreSpec* spec,
                  const int32_t count) {
  if (spec == nullptr || spec->slot_max <= 0 || count <= 0) {
    return false;
  }
  int32_t left = count;
  for (size_t pos = 0; pos < plan.inventory.size() && left > 0; ++pos) {
    Core& stack = plan.inventory[pos];
    if (stack.core_id == spec->core_id && stack.left_count > 0 &&
        stack.left_count < spec->slot_max) {
      const int32_t add = std::min(left, spec->slot_max - stack.left_count);
      stack.left_count += add;
      left -= add;
      plan.Change(pos, wire::InvenOperation::kChangeNumber);
    }
  }
  for (size_t pos = 0; pos < plan.inventory.size() && left > 0; ++pos) {
    if (plan.inventory[pos].core_id == 0) {
      const int32_t add = std::min(left, spec->slot_max);
      plan.inventory[pos] = {.slot_type = kInventoryType,
                             .slot = static_cast<uint16_t>(pos),
                             .core_id = spec->core_id,
                             .left_count = add};
      left -= add;
      plan.Change(pos, wire::InvenOperation::kNewCore);
    }
  }
  return left == 0;
}

bool PlanCoreRemoval(CoreInventoryPlan& plan, const int32_t id,
                     const int32_t count) {
  if (!IsCoreItem(id) || count <= 0) {
    return false;
  }
  int32_t left = count;
  for (size_t pos = 0; pos < plan.inventory.size() && left > 0; ++pos) {
    Core& stack = plan.inventory[pos];
    if (stack.core_id != id || stack.left_count <= 0) {
      continue;
    }
    const int32_t take = std::min(left, stack.left_count);
    stack.left_count -= take;
    left -= take;
    const bool empty = stack.left_count == 0;
    if (empty) {
      stack = {};
    }
    plan.Change(pos, empty ? wire::InvenOperation::kDelCore
                           : wire::InvenOperation::kChangeNumber);
  }
  return left == 0;
}

void RemoveUnownedCircuitCore(std::vector<Core>& records, const int32_t id) {
  if (CoreCount(records, id) == 0) {
    std::erase_if(records, [id](const Core& core) {
      return core.slot_type == kCircuitType && core.core_id == id;
    });
  }
}

auto FindSlot(std::vector<Core>& records, const CoreSlot slot) {
  return std::ranges::find_if(records, [slot](const Core& core) {
    return core.slot_type == std::to_underlying(slot.type) &&
           core.slot == slot.pos;
  });
}

bool Move(CharacterData& data, const CoreSlot src, const CoreSlot dst) {
  if (!SlotInRange(src) || !SlotInRange(dst) || src == dst) {
    return false;
  }
  auto& records = data.mutable_records().cores;
  const auto from = FindSlot(records, src);
  if (from == records.end() || !IsCoreItem(from->core_id) ||
      from->left_count <= 0) {
    return false;
  }
  const auto* spec = wz::CoreInfo::Get().Find(from->core_id);
  if (src.type == SlotType::kCircuit && dst.type == SlotType::kInventory) {
    if (dst.pos != 0 ||
        (spec != nullptr && !CanRemoveCircuitCore(GetCircuit(data), *spec))) {
      return false;
    }
    records.erase(from);
    return true;
  }
  const auto to = FindSlot(records, dst);
  if (to != records.end() && !IsCoreItem(to->core_id)) {
    return false;
  }
  if (dst.type == SlotType::kCircuit) {
    if (spec == nullptr || !FitsCircuitSlot(data, dst.pos, *spec)) {
      return false;
    }
    if (src.type == SlotType::kInventory) {
      if (!CanSetCircuitCore(data, GetCircuit(data), dst.pos, *spec)) {
        return false;
      }
      const Core equipped{.slot_type = kCircuitType,
                          .slot = dst.pos,
                          .core_id = from->core_id,
                          .left_count = from->left_count};
      if (to == records.end()) {
        records.push_back(equipped);
      } else {
        *to = equipped;
      }
      return true;
    }
    if (to != records.end()) {
      const auto* other = wz::CoreInfo::Get().Find(to->core_id);
      if (other == nullptr || !FitsCircuitSlot(data, src.pos, *other)) {
        return false;
      }
    }
  }
  if (to == records.end()) {
    from->slot = dst.pos;
  } else if (from->core_id != to->core_id) {
    std::swap(from->slot, to->slot);
  } else {
    if (spec == nullptr || spec->slot_max <= 0 || to->left_count <= 0 ||
        to->left_count > spec->slot_max) {
      return false;
    }
    const int32_t add =
        std::min(from->left_count, spec->slot_max - to->left_count);
    to->left_count += add;
    from->left_count -= add;
    if (from->left_count == 0) {
      records.erase(from);
    }
  }
  return true;
}

void Sort(std::vector<Core>& records) {
  Inventory inventory = ReadInventory(records);
  std::ranges::sort(inventory, {}, &Core::core_id);
  std::erase_if(records, [](const Core& core) {
    return core.slot_type == kInventoryType &&
           core.slot < kMaxCoreInventorySlots;
  });
  uint16_t pos = 0;
  for (Core stack : inventory) {
    if (stack.core_id == 0) {
      continue;
    }
    if (pos != 0 && records.back().core_id == stack.core_id) {
      Core& previous = records.back();
      const auto* spec = wz::CoreInfo::Get().Find(stack.core_id);
      if (spec != nullptr && previous.left_count > 0 &&
          previous.left_count < spec->slot_max && stack.left_count > 0) {
        const int32_t add =
            std::min(stack.left_count, spec->slot_max - previous.left_count);
        previous.left_count += add;
        stack.left_count -= add;
      }
    }
    if (stack.left_count > 0) {
      stack.slot = pos++;
      records.push_back(stack);
    }
  }
}

}  // namespace

quest::QuestActSupplement TrainingCourseReward(const int32_t quest_id,
                                               const int32_t level) {
  quest::QuestActSupplement reward;
  if (quest_id >= kWarmUpQuest && quest_id <= kFightingFitQuest) {
    const int32_t scaled_level =
        std::min(level, constants::kMaxEvolvingMobLevel);
    reward.exp = character::GetNextLevelExp(scaled_level) *
                 constants::kEvolvingCourseExpPercent / util::kPercent;
  }
  reward.hand_in_demand_items =
      quest_id == kDisguiseQuest || quest_id == kEnergyDistributionQuest;
  return reward;
}

// is_core_item 0x9203D0
bool IsCoreItem(const int32_t id) {
  return id / wz::kItemCategoryDivisor == 360;
}

int32_t CoreCount(const std::span<const character::Core> records,
                  const int32_t id) {
  int64_t count = 0;
  for (const auto& core : records) {
    if (core.slot_type == kInventoryType &&
        core.slot < kMaxCoreInventorySlots && core.core_id == id &&
        core.left_count > 0) {
      count += core.left_count;
    }
  }
  return util::ClampToInt32(count);
}

Circuit GetCircuit(const character::CharacterData& data) {
  Circuit circuit{};
  for (const auto& core : data.records().cores) {
    if (core.slot_type == kCircuitType && core.slot < circuit.size()) {
      circuit[core.slot] = core.core_id;
    }
  }
  return circuit;
}

// EvolvingSystemHelper::CheckCircuitCoreValid 0x725E30
bool CheckCircuitCoreValid(const character::CharacterData& data,
                           const Circuit& circuit) {
  for (size_t pos = 0; pos < circuit.size(); ++pos) {
    if (circuit[pos] != 0) {
      const auto* spec = wz::CoreInfo::Get().Find(circuit[pos]);
      if (CoreCount(data.records().cores, circuit[pos]) == 0 ||
          (spec != nullptr && !CanSetCircuitCore(data, circuit, pos, *spec))) {
        return false;
      }
    }
  }
  return true;
}

bool RestoreInventoryCores(character::CharacterData& data) {
  auto& bag = data.mutable_inventory(inventory::InventoryType::kInstall);
  auto& records = data.mutable_records().cores;
  std::vector<int16_t> restored;
  bag.ForEachItem([&](const inventory::InventoryItem& slot) {
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot.item);
    if (slot.position <= 0 || bundle == nullptr ||
        !IsCoreItem(bundle->base.item_id) || bag.held(slot.position) != 0 ||
        !item::CanMergeBundle(*bundle, bundle->base.item_id, 0)) {
      return;
    }
    CoreInventoryPlan plan{.inventory = ReadInventory(records)};
    if (PlanCoreGain(plan, wz::CoreInfo::Get().Find(bundle->base.item_id),
                     bundle->number)) {
      plan.Apply(records);
      restored.push_back(slot.position);
    }
  });
  for (const int16_t position : restored) {
    bag.Remove(position);
  }
  return !restored.empty();
}

std::optional<size_t> FirstInvalidCoreChange(
    const std::span<const character::Core> records,
    const std::span<const inventory::ItemDelta> changes) {
  CoreInventoryPlan plan{.inventory = ReadInventory(records)};
  for (size_t i = 0; i < changes.size(); ++i) {
    const int32_t id = changes[i].item_id;
    const int32_t count = changes[i].count;
    plan.size = 0;
    if (count == std::numeric_limits<int32_t>::min() ||
        !(count > 0 ? PlanCoreGain(plan, wz::CoreInfo::Get().Find(id), count)
                    : PlanCoreRemoval(plan, id, -count))) {
      return i;
    }
  }
  return std::nullopt;
}

}  // namespace lonems::game::evolving

namespace lonems::user {
namespace {

namespace es = game::evolving;
namespace core_packet = net::packets::evolving;
using CoreMessage = core_packet::MessageCode;

void SendCoreChanges(User& user, const es::CoreInventoryPlan& plan) {
  user.MarkDirty();
  user.socket().SendPacket(core_packet::InvenOperationResult(
      std::span(plan.changes).first(plan.size),
      user.character_data().records().cores));
}

}  // namespace

int32_t UserEvolving::CoreCount(const int32_t id) const {
  return es::CoreCount(user_.character_data().records().cores, id);
}

bool UserEvolving::HasCircuitCore(const int32_t id) const {
  return es::IsCoreItem(id) &&
         std::ranges::contains(es::GetCircuit(user_.character_data()), id);
}

bool UserEvolving::CanGainCore(const int32_t id, const int32_t count) const {
  es::CoreInventoryPlan plan{
      .inventory = es::ReadInventory(user_.character_data().records().cores)};
  return es::PlanCoreGain(plan, wz::CoreInfo::Get().Find(id), count);
}

bool UserEvolving::GainCore(const int32_t id, const int32_t count) {
  const auto* spec = wz::CoreInfo::Get().Find(id);
  auto& records = user_.mutable_character_data().mutable_records().cores;
  es::CoreInventoryPlan plan{.inventory = es::ReadInventory(records)};
  if (!es::PlanCoreGain(plan, spec, count)) {
    user_.socket().SendPacket(core_packet::CoreInvenOperationMessage(
        spec != nullptr && count > 0 ? CoreMessage::kAddCoreFailInvenIsFull
                                     : CoreMessage::kAddCoreFailUnknown));
    return false;
  }
  plan.Apply(records);
  SendCoreChanges(user_, plan);
  user_.socket().SendPacket(core_packet::CoreInvenOperationMessage(
      CoreMessage::kAddCoreSuccess, id, count));
  return true;
}

bool UserEvolving::RemoveCore(const int32_t id, const int32_t count) {
  auto& records = user_.mutable_character_data().mutable_records().cores;
  es::CoreInventoryPlan plan{.inventory = es::ReadInventory(records)};
  if (!es::PlanCoreRemoval(plan, id, count)) {
    user_.socket().SendPacket(core_packet::CoreInvenOperationMessage(
        CoreMessage::kRemoveCoreFailNotEnoughItem));
    return false;
  }
  plan.Apply(records);
  es::RemoveUnownedCircuitCore(records, id);
  SendCoreChanges(user_, plan);
  user_.socket().SendPacket(core_packet::CoreInvenOperationMessage(
      CoreMessage::kRemoveCoreSuccess, id, count));
  return true;
}

bool UserEvolving::ConsumeCircuitCores(const es::Circuit& circuit) {
  auto& records = user_.mutable_character_data().mutable_records().cores;
  es::CoreInventoryPlan plan{.inventory = es::ReadInventory(records)};
  es::Circuit consumed{};
  size_t used = 0;
  if (circuit != es::GetCircuit(user_.character_data()) ||
      !es::CheckCircuitCoreValid(user_.character_data(), circuit)) {
    return false;
  }
  for (const int32_t id : circuit) {
    const auto* spec = wz::CoreInfo::Get().Find(id);
    if (spec != nullptr && !spec->not_consume) {
      if (!es::PlanCoreRemoval(plan, id, 1)) {
        return false;
      }
      consumed[used++] = id;
    }
  }
  if (used > 0) {
    plan.Apply(records);
    for (const int32_t id : std::span(consumed).first(used)) {
      es::RemoveUnownedCircuitCore(records, id);
    }
    SendCoreChanges(user_, plan);
    for (const int32_t id : std::span(consumed).first(used)) {
      user_.socket().SendPacket(core_packet::CoreInvenOperationMessage(
          CoreMessage::kRemoveCoreSuccess, id, 1));
    }
  }
  return true;
}

void UserEvolving::MoveCore(const es::CoreSlot src, const es::CoreSlot dst) {
  const bool moved = user_.in_field() && !user_.dead() &&
                     es::Move(user_.mutable_character_data(), src, dst);
  if (moved) {
    user_.MarkDirty();
  }
  user_.socket().SendPacket(
      core_packet::ChangeSlotPositionResult(moved, src, dst));
  util::LogInfo("[Evolving] {} core move {}:{} to {}:{} {}",
                user_.character_id(), std::to_underlying(src.type), src.pos,
                std::to_underlying(dst.type), dst.pos,
                moved ? "applied" : "refused");
}

void UserEvolving::SortCores() {
  auto& records = user_.mutable_character_data().mutable_records().cores;
  if (user_.in_field() && !user_.dead()) {
    es::Sort(records);
    user_.MarkDirty();
  }
  user_.socket().SendPacket(core_packet::InvenSortResult(records));
  util::LogInfo("[Evolving] {} core sort {}", user_.character_id(),
                user_.in_field() && !user_.dead() ? "applied" : "refused");
}

void UserEvolving::ThrowCore(const es::CoreSlot src, const uint32_t count) {
  auto& records = user_.mutable_character_data().mutable_records().cores;
  uint32_t thrown = 0;
  if (user_.in_field() && !user_.dead() &&
      src.type == es::SlotType::kInventory && es::SlotInRange(src) &&
      count > 0) {
    const auto from = es::FindSlot(records, src);
    if (from != records.end() && es::IsCoreItem(from->core_id) &&
        from->left_count > 0 && std::cmp_less_equal(count, from->left_count)) {
      thrown = count;
      from->left_count -= static_cast<int32_t>(count);
      if (from->left_count == 0) {
        const int32_t id = from->core_id;
        records.erase(from);
        es::RemoveUnownedCircuitCore(records, id);
      }
      user_.MarkDirty();
    }
  }
  user_.socket().SendPacket(core_packet::ThrowCoreResult(src, thrown));
  util::LogInfo("[Evolving] {} core throw slot {} count {} {}",
                user_.character_id(), src.pos, count,
                thrown != 0 ? "applied" : "refused");
}

UserEvolving::UserEvolving(User& user) : user_(user) {}

}  // namespace lonems::user
