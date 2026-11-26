#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/constants/profession/profession_constants.h"
#include "game/field/field.h"
#include "game/field/pool/decomposer_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/profession/making.h"
#include "game/profession/profession.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/decomposer_packet.h"
#include "net/packets/user/making_skill_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/profession/user_profession.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/making_skill_recipe_info.h"

namespace lonems::user {

namespace {

namespace pc = game::constants::profession;
namespace profession = game::profession;
namespace inventory = game::inventory;
namespace item = game::item;
using net::packets::making_skill::MakingResult;
using net::packets::making_skill::MakingSkillResult;
using Cts = game::stat::CharacterTemporaryStat;

// GetPeriodForMaxGauge 0xA35500: no gauge is shorter than Herbalism's 3.6 s
constexpr std::chrono::milliseconds kMakingShortestGauge{3600};
constexpr auto kMakingRelayInterval = kMakingShortestGauge - pc::kGaugeSlack;
// OnStartMakingSkill 0x14BFF50: KMST BroadcastEffectOption::MakingOverHead
constexpr int32_t kMakingEffectOverHead = 1;
// OnStartMakingSkill 0x14BFF50: the Herbalism and Mining Extract effect
constexpr int32_t kMakingEffectExtract = 0;
// OnStartMakingSkill 0x14BFF50 sends no face flag: the effect is overhead
constexpr bool kMakingEffectOnFace = false;
// CMakingSkillRecipe::S_GetOverHeadEffectUOL 0xA36A40 suffixes
constexpr std::array<std::string_view, 5> kMakingOverHeadEffects = {
    "herbalism", "mining", "equip_product", "acc_product", "alchemy"};
// OnStartMakingSkill 0x14BFF50: 0x1BB8564 and 0x1BB8598 suffixes
constexpr std::array<std::string_view, 2> kMakingExtractEffects = {
    "herbalismExtract", "miningExtract"};
// CItemInfo::RegisterRecipeOpenItem 0x9482F0 defaults for a missing key
constexpr int32_t kRecipeOpenDefaultReqSkillLevel = 1;
constexpr int32_t kRecipeOpenDefaultUseCount = INT32_MAX;

[[nodiscard]] MakingSkillResult NewMakingSkillResult(const User& user,
                                                     const int32_t recipe_id,
                                                     const MakingResult code) {
  return {.character_id = user.character_id(),
          .recipe_id = recipe_id,
          .result = code,
          .item_id = 0,
          .count = 0,
          .inc_proficiency = 0};
}

[[nodiscard]] MakingSkillResult RefuseMaking(
    const User& user, const int32_t recipe_id, const std::string_view why,
    const MakingResult code = MakingResult::kFailUnknown) {
  util::LogInfo("[Making] {} recipe {} refused ({}): {}", user.character_id(),
                recipe_id, std::to_underlying(code), why);
  return NewMakingSkillResult(user, recipe_id, code);
}

[[nodiscard]] bool IsTransformedForMaking(const User& user) {
  const game::stat::TemporaryStats& stats = user.buffs().temporary_stats();
  return stats.GetValue(Cts::kMorph) != 0 ||
         stats.GetValue(Cts::kRideVehicle) != 0;
}

[[nodiscard]] bool IsNearRecipeTool(const User& user,
                                    const wz::MakingSkillRecipe& recipe) {
  const game::field::Field* field = user.field();
  return field != nullptr &&
         profession::IsNearTaggedObject(field->field_template(),
                                        recipe.req_map_object_tag,
                                        user.position().x, user.position().y);
}

// A main slot of tab that is empty, or freed by the change, for a new item
[[nodiscard]] std::optional<int16_t> FindFreedOrEmptySlot(
    const inventory::Inventory& bag, const inventory::InventoryChange& change,
    const inventory::InventoryType tab) {
  for (int16_t position = 1; std::cmp_less_equal(position, bag.slot_count());
       ++position) {
    bool removed = bag.Find(position) == nullptr;
    for (const inventory::InventoryOperation& operation : change.operations()) {
      if (operation.tab != tab || operation.position != position) {
        continue;
      }
      removed = operation.type == inventory::InventoryOperationType::kRemove;
    }
    if (removed) {
      return position;
    }
  }
  return std::nullopt;
}

[[nodiscard]] bool PushPlacedItem(inventory::InventoryChange& change,
                                  const inventory::Inventory& bag,
                                  const item::ItemSlot& placed) {
  const item::ItemSlotBase& base = item::Base(placed);
  const std::optional<inventory::InventoryType> tab =
      item::GetInventoryType(base.item_id);
  if (!tab) {
    return false;
  }
  const std::optional<int16_t> position =
      FindFreedOrEmptySlot(bag, change, *tab);
  return position &&
         change.Push({.type = inventory::InventoryOperationType::kAdd,
                      .tab = *tab,
                      .position = *position,
                      .value = 1,
                      .item_id = base.item_id,
                      .date_expire = base.date_expire});
}

[[nodiscard]] item::ItemVariance RollMakingVariance(const int32_t skill_level,
                                                    util::Rng& rng) {
  return rng.NextInt(0, util::kPercent32 - 1) <
                 profession::GetPremiumProb(skill_level)
             ? item::ItemVariance::kBetter
             : item::ItemVariance::kNormal;
}

[[nodiscard]] const inventory::InventoryItem* FindMakingSlot(
    const User& user, const inventory::InventoryType tab,
    const int16_t position) {
  const inventory::Inventory& bag = user.character_data().inventory(tab);
  if (position < 1 || std::cmp_greater(position, bag.slot_count()) ||
      bag.held(position) != 0) {
    return nullptr;
  }
  return bag.Find(position);
}

[[nodiscard]] const inventory::InventoryItem* FindEquipBySerial(
    const User& user, const int32_t item_id, const int64_t serial) {
  const inventory::Inventory& bag =
      user.character_data().inventory(inventory::InventoryType::kEquip);
  return bag.FindIf([&](const inventory::InventoryItem& slot) {
    return bag.held(slot.position) == 0 &&
           item::Base(slot.item).item_id == item_id &&
           profession::GetClientItemSerial(slot.item) == serial;
  });
}

[[nodiscard]] bool HoldsDecomposerItem(const User& user, const int32_t item_id,
                                       const int64_t now_unix_millis) {
  const inventory::Inventory& bag =
      user.character_data().inventory(inventory::InventoryType::kInstall);
  return bag.FindIf([&](const inventory::InventoryItem& slot) {
    const item::ItemSlotBase& base = item::Base(slot.item);
    return base.item_id == item_id && !base.IsExpired(now_unix_millis);
  }) != nullptr;
}

[[nodiscard]] bool HasItemSnsFor(const User& user,
                                 const inventory::InventoryChange& change) {
  return user.inventory().available_item_sns() >= change.new_item_count();
}

void SetRecipeCoolTime(User& user, const wz::MakingSkillRecipe& recipe,
                       const int64_t now_unix_millis) {
  if (recipe.cool_time_sec <= 0) {
    return;
  }
  const int64_t ends_at = now_unix_millis + (int64_t{recipe.cool_time_sec} *
                                             util::kMillisPerSecond);
  std::vector<game::character::CoolTimeOver>& overs =
      user.mutable_character_data().mutable_records().cool_time_overs;
  std::erase_if(overs, [&](const game::character::CoolTimeOver& over) {
    return over.key != recipe.recipe_id &&
           game::job::IsMakingSkillRecipe(over.key) &&
           over.ends_at <= now_unix_millis;
  });
  const auto found = std::ranges::find(overs, recipe.recipe_id,
                                       &game::character::CoolTimeOver::key);
  if (found != overs.end()) {
    found->ends_at = ends_at;
  } else {
    overs.push_back({.key = recipe.recipe_id, .ends_at = ends_at});
  }
  user.MarkDirty();
  user.socket().SendPacket(
      net::packets::making_skill::CoolTimeSet(recipe.recipe_id, ends_at));
}

void UseRecipeRecord(User& user, const wz::MakingSkillRecipe& recipe) {
  if (!recipe.need_open_item) {
    return;
  }
  const game::character::SkillRecord* record =
      user.character_data().GetSkillRecord(recipe.recipe_id);
  if (record == nullptr || record->level <= 0 ||
      record->level == kRecipeOpenDefaultUseCount) {
    return;
  }
  const int32_t uses = record->level - 1;
  const int64_t date_expire = record->date_expire;
  static_cast<void>(user.profession().SetRecipeRecord(recipe.recipe_id, uses,
                                                      date_expire, false));
}

void GainCraftTraitExp(User& user, const wz::MakingSkillRecipe& recipe) {
  game::character::NonCombatStatExp delta{};
  delta[game::character::NonCombatStatIndex(game::character::cs::kCraftExp)] =
      profession::GetCraftTraitExp(recipe);
  static_cast<void>(user.stat().IncNonCombatStatExp(delta, true));
}

// Class 0, MAKING_SKILL_RECIPE::IsAbleToBeUsedBy and the craft
MakingSkillResult MakeRecipe(User& user, const wz::MakingSkillRecipe& recipe,
                             util::Rng& rng, const int64_t now_unix_millis) {
  if (const std::optional<std::string_view> refusal =
          profession::FindMakeRefusal(user.character_data(), recipe,
                                      now_unix_millis)) {
    return RefuseMaking(user, recipe.recipe_id, *refusal);
  }
  if (IsTransformedForMaking(user)) {
    return RefuseMaking(user, recipe.recipe_id, "transformed");
  }
  if (!IsNearRecipeTool(user, recipe)) {
    return RefuseMaking(user, recipe.recipe_id, "away from tool");
  }
  const wz::MakingSkillTarget* target = profession::RollTarget(recipe, rng);
  const wz::ItemTemplate* source =
      target != nullptr ? wz::ItemInfo::Get().GetItem(target->item_id)
                        : nullptr;
  if (source == nullptr || target->count <= 0) {
    return RefuseMaking(user, recipe.recipe_id, "no target");
  }
  const int32_t level =
      user.profession().GetMakingSkill(recipe.req_skill_id).level;
  const bool success =
      rng.NextInt(0, util::kPercent32 - 1) <
      profession::GetSuccessProb(user.character_data(), recipe);
  const int64_t period_millis =
      int64_t{recipe.period_minutes} * util::kMillisPerMinute;
  inventory::PlanBuilder plan(user.character_data());
  for (const wz::MakingSkillIngredient& ingredient :
       wz::MakingSkillRecipeInfo::Get().ingredients(recipe)) {
    plan.Remove(ingredient.item_id, ingredient.count);
  }
  const bool equip_target =
      item::GetItemSlotType(target->item_id) == item::ItemSlotType::kEquip;
  std::optional<item::ItemSlot> crafted;
  item::ItemVariance variance = item::ItemVariance::kNormal;
  if (success && equip_target) {
    variance = RollMakingVariance(level, rng);
    auto created = item::CreateItem(*source,
                                    {.item_id = target->item_id,
                                     .count = 1,
                                     .source = item::ItemSource::kCreation,
                                     .period_millis = period_millis,
                                     .variance = variance,
                                     .potential = item::ItemPotential::kNone},
                                    now_unix_millis, rng);
    auto* equip =
        created ? std::get_if<item::ItemSlotEquip>(&*created) : nullptr;
    if (equip == nullptr) {
      return RefuseMaking(user, recipe.recipe_id, "create failed");
    }
    equip->item.attribute = static_cast<int16_t>(
        equip->item.attribute | pc::kEquipAttributeMadeByMakingSkill);
    if (level >= pc::kMeisterLevel) {
      equip->item.special_attribute = static_cast<int16_t>(
          equip->item.special_attribute | pc::kEquipSpecialAttributeMeister);
    } else if (level >= pc::kMasterCraftsmanLevel) {
      equip->item.special_attribute =
          static_cast<int16_t>(equip->item.special_attribute |
                               pc::kEquipSpecialAttributeMasterCraftsman);
    }
    crafted = std::move(*created);
  } else if (success) {
    plan.Add(target->item_id, target->count,
             period_millis > 0 ? now_unix_millis + period_millis : 0);
  }
  auto change = plan.Finish(user.inventory().available_item_sns());
  if (!change ||
      (crafted && !PushPlacedItem(*change,
                                  user.character_data().inventory(
                                      inventory::InventoryType::kEquip),
                                  *crafted)) ||
      !HasItemSnsFor(user, *change)) {
    return RefuseMaking(user, recipe.recipe_id, "inventory");
  }
  user.inventory().ApplyInventoryChange(*change, false,
                                        crafted ? &*crafted : nullptr);
  MakingSkillResult result =
      NewMakingSkillResult(user, recipe.recipe_id, MakingResult::kFailProb);
  result.inc_proficiency = user.profession().IncProfessionProficiency(
      recipe.req_skill_id,
      profession::GetIncProficiency(recipe, level, success));
  UseRecipeRecord(user, recipe);
  user.profession().IncFatigue(recipe.inc_fatigability);
  GainCraftTraitExp(user, recipe);
  SetRecipeCoolTime(user, recipe, now_unix_millis);
  if (!success) {
    return result;
  }
  if (level >= pc::kMasterCraftsmanLevel && equip_target) {
    result.result = MakingResult::kSuccessCool;
  } else if (variance == item::ItemVariance::kBetter) {
    result.result = MakingResult::kSuccessGood;
  } else {
    result.result = MakingResult::kSuccessSoSo;
  }
  result.item_id = target->item_id;
  result.count = target->count;
  util::LogInfo("[Making] {} crafted {} x{} with recipe {}",
                user.character_id(), target->item_id, target->count,
                recipe.recipe_id);
  return result;
}

// Class 1: with owner 0 the user's own Alchemy, else the owner's extractor
MakingSkillResult Decompose(User& user, const wz::MakingSkillRecipe& recipe,
                            const profession::MakingSkillRequest& request,
                            util::Rng& rng, const int64_t now_unix_millis) {
  game::field::Field* field = user.field();
  const uint32_t owner_id = request.decomposer_owner_id;
  int32_t decomposer_item = 0;
  int32_t fee = 0;
  User* owner = nullptr;
  if (owner_id != 0) {
    const game::field::Decomposer* decomposer =
        field->decomposer_pool().Find(owner_id);
    owner = field->user_pool().Find(owner_id);
    if (decomposer == nullptr || owner == nullptr) {
      return RefuseMaking(user, recipe.recipe_id, "no extractor",
                          MakingResult::kFailNoDecomposer);
    }
    if (owner_id == user.character_id()) {
      return RefuseMaking(user, recipe.recipe_id, "own extractor");
    }
    decomposer_item = decomposer->item_id;
    fee = decomposer->fee;
    if (!HoldsDecomposerItem(*owner, decomposer_item, now_unix_millis)) {
      owner->profession().CloseDecomposer(
          net::packets::decomposer::DecomposerLeaveReason::kRemoved);
      return RefuseMaking(user, recipe.recipe_id, "extractor item gone",
                          MakingResult::kFailNoDecomposer);
    }
  }
  const inventory::InventoryItem* slot =
      FindMakingSlot(user, request.tab, request.position);
  if (slot == nullptr || item::Base(slot->item).item_id != request.item_id ||
      profession::GetClientItemSerial(slot->item) != request.item_serial) {
    return RefuseMaking(user, recipe.recipe_id, "item not at the slot");
  }
  if (const std::optional<std::string_view> refusal =
          profession::CheckDecompose(user.character_data(), recipe, slot->item,
                                     decomposer_item, now_unix_millis)) {
    return RefuseMaking(user, recipe.recipe_id, *refusal);
  }
  if (owner_id == 0 && !IsNearRecipeTool(user, recipe)) {
    return RefuseMaking(user, recipe.recipe_id, "away from tool");
  }
  if (owner != nullptr) {
    if (!user.inventory().CanIncMoney(-int64_t{fee})) {
      return RefuseMaking(user, recipe.recipe_id, "mesos",
                          MakingResult::kFailNotEnoughMeso);
    }
    if (!owner->inventory().CanIncMoney(fee)) {
      return RefuseMaking(user, recipe.recipe_id, "owner mesos",
                          MakingResult::kFailMesoOverflow);
    }
  }
  const std::optional<profession::MakingYield> yield =
      profession::RollDecompose(recipe, request.item_id, rng);
  if (!yield) {
    return RefuseMaking(user, recipe.recipe_id, "no yield");
  }
  inventory::PlanBuilder plan(user.character_data());
  plan.RemoveAt(request.tab, request.position, request.item_id, 1);
  plan.Add(yield->item_id, yield->count, 0);
  const auto change = plan.Finish(user.inventory().available_item_sns());
  if (!change || !HasItemSnsFor(user, *change)) {
    return RefuseMaking(user, recipe.recipe_id, "inventory");
  }
  user.inventory().ApplyInventoryChange(*change, false);
  MakingSkillResult result =
      NewMakingSkillResult(user, recipe.recipe_id, MakingResult::kSuccessCool);
  if (owner != nullptr) {
    static_cast<void>(user.inventory().IncMoney(-int64_t{fee}, true));
    static_cast<void>(owner->inventory().IncMoney(fee, false));
    owner->socket().SendPacket(net::packets::message::IncMoneyByDecomposerFee(
        fee, user.character_data().character_stat().character_name));
    field->decomposer_pool().AddIncome(owner_id, fee);
  } else {
    const int32_t level =
        user.profession().GetMakingSkill(recipe.req_skill_id).level;
    result.inc_proficiency = user.profession().IncProfessionProficiency(
        recipe.req_skill_id,
        profession::GetIncProficiency(recipe, level, true));
    user.profession().IncFatigue(recipe.inc_fatigability);
  }
  result.item_id = yield->item_id;
  result.count = yield->count;
  util::LogInfo("[Making] {} extracted {} into {} x{} (extractor of {})",
                user.character_id(), request.item_id, yield->item_id,
                yield->count, owner_id);
  return result;
}

// Class 2: two equips of one id into a new one
MakingSkillResult Synthesize(User& user, const wz::MakingSkillRecipe& recipe,
                             const profession::MakingSkillRequest& request,
                             util::Rng& rng, const int64_t now_unix_millis) {
  if (request.item_serial == request.second_item_serial) {
    return RefuseMaking(user, recipe.recipe_id, "same equip twice");
  }
  const inventory::InventoryItem* first =
      FindEquipBySerial(user, request.item_id, request.item_serial);
  const inventory::InventoryItem* second =
      FindEquipBySerial(user, request.item_id, request.second_item_serial);
  if (first == nullptr || second == nullptr || first == second) {
    return RefuseMaking(user, recipe.recipe_id, "equips not held");
  }
  for (const inventory::InventoryItem* equip : {first, second}) {
    if (const std::optional<std::string_view> refusal =
            profession::CheckSynthesize(user.character_data(), recipe,
                                        equip->item, now_unix_millis)) {
      return RefuseMaking(user, recipe.recipe_id, *refusal);
    }
  }
  if (!IsNearRecipeTool(user, recipe)) {
    return RefuseMaking(user, recipe.recipe_id, "away from tool");
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(request.item_id);
  const int32_t level =
      user.profession().GetMakingSkill(recipe.req_skill_id).level;
  if (source == nullptr) {
    return RefuseMaking(user, recipe.recipe_id, "unknown item");
  }
  auto created = item::CreateItem(*source,
                                  {.item_id = request.item_id,
                                   .count = 1,
                                   .source = item::ItemSource::kCreation,
                                   .period_millis = 0,
                                   .variance = RollMakingVariance(level, rng),
                                   .potential = item::ItemPotential::kNone},
                                  now_unix_millis, rng);
  if (!created) {
    return RefuseMaking(user, recipe.recipe_id, "create failed");
  }
  inventory::PlanBuilder plan(user.character_data());
  plan.RemoveAt(inventory::InventoryType::kEquip, first->position,
                request.item_id, 1);
  plan.RemoveAt(inventory::InventoryType::kEquip, second->position,
                request.item_id, 1);
  auto change = plan.Finish(user.inventory().available_item_sns());
  if (!change ||
      !PushPlacedItem(
          *change,
          user.character_data().inventory(inventory::InventoryType::kEquip),
          *created) ||
      !HasItemSnsFor(user, *change)) {
    return RefuseMaking(user, recipe.recipe_id, "inventory");
  }
  user.inventory().ApplyInventoryChange(*change, false, &*created);
  MakingSkillResult result =
      NewMakingSkillResult(user, recipe.recipe_id, MakingResult::kSuccessCool);
  result.inc_proficiency = user.profession().IncProfessionProficiency(
      recipe.req_skill_id, profession::GetIncProficiency(recipe, level, true));
  user.profession().IncFatigue(recipe.inc_fatigability);
  result.item_id = request.item_id;
  result.count = 1;
  util::LogInfo("[Making] {} fused two {}", user.character_id(),
                request.item_id);
  return result;
}

}  // namespace

// CMakingProgressDlg::SendRequest 0x1071BE0 waits for LP 470 on every path
void UserProfession::OnMakingSkillRequest(
    const game::profession::MakingSkillRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const std::optional<profession::MakingGauge> gauge =
      profession_state_.making_gauge;
  profession_state_.making_gauge.reset();
  const int64_t now_unix = util::NowUnixMillis();
  MakingSkillResult result = NewMakingSkillResult(user_, request.recipe_id,
                                                  MakingResult::kFailUnknown);
  const wz::MakingSkillRecipe* recipe =
      wz::MakingSkillRecipeInfo::Get().Find(request.recipe_id);
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  const profession::MakingClass making_class =
      profession::GetMakingClass(request.recipe_id);
  const bool by_decomposer =
      making_class == profession::MakingClass::kDecomposition &&
      request.decomposer_owner_id != 0;
  const bool gauge_matches =
      recipe != nullptr && gauge &&
      (by_decomposer
           ? gauge->extraction
           : !gauge->extraction && gauge->skill_id == recipe->req_skill_id) &&
      now - gauge->started_at >=
          std::chrono::milliseconds(profession::GetPeriodForMaxGauge(*recipe)) -
              pc::kGaugeSlack;
  if (recipe == nullptr || rng == nullptr || user_.dead() || recipe->premium) {
    result = RefuseMaking(user_, request.recipe_id, "no recipe");
  } else if (!gauge_matches) {
    result = RefuseMaking(user_, request.recipe_id, "no full gauge");
  } else {
    ExpireRecipes(now_unix, true);
    switch (making_class) {
      case profession::MakingClass::kNormal:
        result = MakeRecipe(user_, *recipe, *rng, now_unix);
        break;
      case profession::MakingClass::kDecomposition:
        result = Decompose(user_, *recipe, request, *rng, now_unix);
        break;
      case profession::MakingClass::kSynthesis:
        result = Synthesize(user_, *recipe, request, *rng, now_unix);
        break;
    }
  }
  const net::OutPacket packet =
      net::packets::making_skill::UserMakingSkillResult(result);
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(packet);
  } else {
    user_.socket().SendPacket(packet);
  }
}

void UserProfession::OnBroadcastEffectToSplit(
    const std::string_view uol, const int32_t period, const int32_t option,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || uol.size() > pc::kMaxRelayUolLength ||
      !uol.starts_with(pc::kMakingRelayUolPrefix) || period <= 0 ||
      period > pc::kMaxMakingGaugeTime.count() ||
      (option != kMakingEffectOverHead && option != kMakingEffectExtract)) {
    return;
  }
  const std::string_view effect = uol.substr(pc::kMakingRelayUolPrefix.size());
  const std::span<const std::string_view> effects =
      option == kMakingEffectOverHead
          ? std::span<const std::string_view>(kMakingOverHeadEffects)
          : std::span<const std::string_view>(kMakingExtractEffects);
  if (!std::ranges::contains(effects, effect)) {
    return;
  }
  std::chrono::steady_clock::time_point& last =
      option == kMakingEffectOverHead
          ? profession_state_.last_making_effect_relay
          : profession_state_.last_making_extract_relay;
  if (now - last < kMakingRelayInterval) {
    return;
  }
  last = now;
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteEffectUol(
          user_.character_id(), {.uol = uol,
                                 .on_face = kMakingEffectOnFace,
                                 .duration = period,
                                 .option = option}),
      &user_);
}

void UserProfession::OnBroadcastOneTimeActionToSplit(
    const int32_t action, const int32_t period,
    const std::chrono::steady_clock::time_point now) {
  const std::optional<int32_t> skill_id =
      profession::MakingSkillOfProgressAction(action);
  if (!skill_id || period <= 0 || period > pc::kMaxMakingGaugeTime.count()) {
    return;
  }
  profession_state_.making_gauge = profession::MakingGauge{
      .skill_id = *skill_id, .extraction = *skill_id == 0, .started_at = now};
  if (user_.field() == nullptr ||
      now - profession_state_.last_making_action_relay < kMakingRelayInterval) {
    return;
  }
  profession_state_.last_making_action_relay = now;
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::user::UserSetOneTimeAction(user_.character_id(), action,
                                               period),
      &user_);
}

// CWvsContext::SendRecipeOpenItemRequest 0x16AE900 sets the exclusive flag
void UserProfession::OnRecipeOpenItemUseRequest(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point) {
  const auto refuse = [this, item_id](const std::string_view why) {
    util::LogInfo("[Making] {} recipe item {} refused: {}",
                  user_.character_id(), item_id, why);
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), {}, true, false));
  };
  const int64_t now_unix = util::NowUnixMillis();
  ExpireRecipes(now_unix, true);
  const inventory::InventoryItem* slot =
      FindMakingSlot(user_, inventory::InventoryType::kConsume, position);
  if (!profession::IsRecipeOpenItem(item_id) || slot == nullptr ||
      item::Base(slot->item).item_id != item_id) {
    refuse("not at the slot");
    return;
  }
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  const int32_t recipe_id = source != nullptr ? source->spec_recipe() : 0;
  const wz::MakingSkillRecipe* recipe =
      wz::MakingSkillRecipeInfo::Get().Find(recipe_id);
  if (recipe == nullptr || !recipe->need_open_item ||
      !game::job::IsMakingSkillRecipe(recipe_id)) {
    refuse("no recipe to open");
    return;
  }
  const int32_t req_skill_level = source->spec_req_skill_level() > 0
                                      ? source->spec_req_skill_level()
                                      : kRecipeOpenDefaultReqSkillLevel;
  if (GetMakingSkill(recipe->req_skill_id).level < req_skill_level) {
    refuse("skill level");
    return;
  }
  if (const game::character::SkillRecord* record =
          user_.character_data().GetSkillRecord(recipe_id);
      record != nullptr && record->level > 0) {
    refuse("already learned");
    return;
  }
  const auto change = inventory::PlanUse(user_.character_data(),
                                         inventory::InventoryType::kConsume,
                                         position, item_id, 1, now_unix);
  if (!change) {
    refuse("item use");
    return;
  }
  const int32_t uses = source->spec_recipe_use_count() > 0
                           ? source->spec_recipe_use_count()
                           : kRecipeOpenDefaultUseCount;
  const int32_t valid_days = source->spec_recipe_valid_day();
  const int64_t date_expire =
      valid_days > 0 ? now_unix + (int64_t{valid_days} * util::kMillisPerDay)
                     : 0;
  user_.inventory().ApplyInventoryChange(*change, false);
  if (!SetRecipeRecord(recipe_id, uses, date_expire, true)) {
    refuse("record");
    return;
  }
  util::LogInfo("[Making] {} learned recipe {} from {}", user_.character_id(),
                recipe_id, item_id);
}

void UserProfession::CheckDecomposerItem(const int64_t now_unix_millis) {
  if (user_.field() == nullptr) {
    return;
  }
  const game::field::Decomposer* decomposer =
      user_.field()->decomposer_pool().Find(user_.character_id());
  if (decomposer == nullptr) {
    return;
  }
  if (!HoldsDecomposerItem(user_, decomposer->item_id, now_unix_millis)) {
    CloseDecomposer(net::packets::decomposer::DecomposerLeaveReason::kRemoved);
  }
}

// CWvsContext::SendDecomposerRequest 0x167A310 is not exclusive
void UserProfession::OnDecomposerRequest(
    const int32_t item_id, const int32_t fee,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr ||
      now - profession_state_.last_decomposer_request <
          pc::kDecomposerRequestInterval) {
    return;
  }
  profession_state_.last_decomposer_request = now;
  if (item_id == pc::kDecomposerTakeDown) {
    CloseDecomposer(
        net::packets::decomposer::DecomposerLeaveReason::kTakenDown);
    return;
  }
  const auto refuse = [this, item_id](const std::string_view why) {
    util::LogDebug("[Decomposer] {} could not place {}: {}",
                   user_.character_id(), item_id, why);
  };
  const wz::FieldTemplate& field_template = user_.field()->field_template();
  const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
  if (!profession::IsDecomposerInstallItem(item_id) || source == nullptr ||
      fee < pc::kMinDecomposerFee || fee > pc::kMaxDecomposerFee) {
    refuse("item or fee");
    return;
  }
  if (field_template.town() == 0 || user_.dead() ||
      user_.position().foothold == 0) {
    refuse("not standing in a town");
    return;
  }
  if (user_.character_data().character_stat().level < source->req_level()) {
    refuse("level");
    return;
  }
  if (user_.field()->decomposer_pool().Find(user_.character_id()) != nullptr) {
    refuse("already placed");
    return;
  }
  if (!HoldsDecomposerItem(user_, item_id, util::NowUnixMillis())) {
    refuse("item not held");
    return;
  }
  if (user_.field()->decomposer_pool().HasDecomposerNear(
          user_.mutable_position().x, user_.mutable_position().y) ||
      game::field::DecomposerPool::HasNpcNear(field_template,
                                              user_.mutable_position().x,
                                              user_.mutable_position().y)) {
    refuse("too close");
    return;
  }
  user_.field()->decomposer_pool().Place(
      {.owner_id = user_.character_id(),
       .owner_name = user_.character_data().character_stat().character_name,
       .x = user_.position().x,
       .y = user_.position().y,
       .foothold = static_cast<int16_t>(user_.mutable_position().foothold),
       .item_id = item_id,
       .fee = fee,
       .accumulated_income = 0},
      user_.field()->user_pool());
}

}  // namespace lonems::user
