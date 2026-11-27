#include "user/inventory/user_item_use.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "account/account.h"
#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/chat/chat.h"
#include "game/constants/field/map_transfer_constants.h"
#include "game/constants/field/weather_constants.h"
#include "game/constants/item/enchant_constants.h"
#include "game/constants/item/item_constants.h"
#include "game/constants/profession/item_pot_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/donor/clone_item.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "game/field/pool/mob_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/equipment_enchant.h"
#include "game/item/ex_grade_option.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_use.h"
#include "game/item/reset_item.h"
#include "game/item/zero_weapon.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_zone_effects.h"
#include "game/skill/skill.h"
#include "net/client_socket.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/user/item_upgrade_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/skill_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/combat/user_skills.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/quest/user_quests.h"
#include "user/social/user_mini_room.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

using game::character::CharacterStat;

using net::packets::wvs_context::ExclRequestAnswer;

}  // namespace

void UserItemUse::OnSkillLearnItemUseRequest(const int16_t position,
                                             const int32_t item_id) {
  net::packets::wvs_context::SkillLearnItemOutcome outcome{
      .character_id = user_.character_id(), .item_id = item_id};
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} skill learn item {} in slot {} refused: {}",
                  user_.character_id(), item_id, position, reason);
    user_.socket().SendPacket(
        net::packets::wvs_context::SkillLearnItemResult(outcome, true));
  };
  if (user_.field() == nullptr || user_.field()->rng() == nullptr ||
      user_.dead()) {
    refuse("not alive in a field");
    return;
  }
  if (!game::item::IsMasteryBookItem(item_id) ||
      game::item::IsProhibitSkillLearnItem(item_id)) {
    refuse("not a usable mastery book");
    return;
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    refuse("unknown item");
    return;
  }
  std::array<int32_t, game::constants::kMaxSkillLearnItemSkills> skill_ids{};
  size_t skill_count = 0;
  for (const wz::WzProperty skill : item->info()["skill"]) {
    if (skill_count == skill_ids.size()) {
      break;
    }
    skill_ids[skill_count++] = skill.GetInt();
  }
  const wz::WzProperty info = item->info();
  const std::optional<game::character::SkillRecord> raised =
      game::skill::PlanSkillLearnItem(
          user_.character_data(),
          game::skill::SkillLearnItem{
              .skill_ids = std::span(skill_ids).first(skill_count),
              .master_level = info.GetInt("masterLevel", 0),
              .req_skill_level = info.GetInt("reqSkillLevel", 0)});
  if (!raised) {
    refuse("no listed skill it can raise");
    return;
  }
  const std::optional<game::inventory::InventoryType> tab =
      game::item::GetInventoryType(item_id);
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change =
          tab ? game::inventory::PlanUse(user_.character_data(), *tab, position,
                                         item_id, 1, util::NowUnixMillis())
              : std::unexpected(game::inventory::InventoryError::kUnknownItem);
  if (!change) {
    refuse("the slot does not hold the book");
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  outcome.skill_id = raised->skill_id;
  outcome.master_level = raised->master_level;
  outcome.used = true;
  outcome.success = user_.field()->rng()->NextInt(0, util::kPercent32 - 1) <
                    info.GetInt("success", 0);
  if (outcome.success) {
    std::ignore = user_.skills().TeachSkill(raised->skill_id, raised->level,
                                            raised->master_level);
  }
  util::LogInfo(
      "[User] {} used mastery book {} on skill {}: success {}, master level {}",
      user_.character_id(), item_id, raised->skill_id, outcome.success,
      raised->master_level);
  user_.socket().SendPacket(
      net::packets::wvs_context::SkillLearnItemResult(outcome, true));
  user_.field()->user_pool().Broadcast(
      net::packets::wvs_context::SkillLearnItemResult(outcome, false), &user_);
}

bool UserItemUse::UseResetItem(const int16_t position, const int32_t item_id) {
  const std::optional<game::inventory::InventoryType> tab =
      game::item::GetInventoryType(item_id);
  if (!tab) {
    return false;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      change = game::inventory::PlanUse(user_.character_data(), *tab, position,
                                        item_id, 1, util::NowUnixMillis());
  if (!change) {
    return false;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  return true;
}

// SendSkillResetItemUseRequest 0x1685640 refuses while a BMageAura is on
void UserItemUse::OnSkillResetItemUseRequest(const int16_t position,
                                             const int32_t item_id) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} SP reset item {} in slot {} refused: {}",
                  user_.character_id(), item_id, position, reason);
    user_.socket().SendPacket(net::packets::wvs_context::SkillResetItemResult(
        user_.character_id(), false));
  };
  if (user_.field() == nullptr || user_.dead()) {
    refuse("not alive in a field");
    return;
  }
  if (!game::item::IsSkillResetItem(item_id)) {
    refuse("not an SP reset item");
    return;
  }
  if (user_.buffs().mutable_temporary_stats().IsSet(
          game::stat::CharacterTemporaryStat::kBMageAura)) {
    refuse("a Battle Mage aura is on");
    return;
  }
  const std::expected<game::item::SkillResetPlan, std::string_view> plan =
      game::item::PlanSkillReset(user_.character_data());
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  user_.mutable_character_data().mutable_character_stat() = plan->stat;
  for (const game::character::SkillRecord& record : plan->records) {
    user_.mutable_character_data().SetSkillRecord(record);
  }
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.stat().SendStatChanged(cs::kSp);
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), plan->records, false, false));
  util::LogInfo("[User] {} reset {} skills with item {}, {} SP back",
                user_.character_id(), plan->records.size(), item_id,
                plan->refunded);
  user_.socket().SendPacket(net::packets::wvs_context::SkillResetItemResult(
      user_.character_id(), true));
}

void UserItemUse::OnAbilityResetItemUseRequest(const int16_t position,
                                               const int32_t item_id) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} AP reset item {} in slot {} refused: {}",
                  user_.character_id(), item_id, position, reason);
    user_.socket().SendPacket(net::packets::wvs_context::AbilityResetItemResult(
        user_.character_id(), false));
  };
  if (user_.field() == nullptr || user_.dead() ||
      user_.stat().mutable_forced_stat().IsForced()) {
    refuse("not alive in a field, or the stats are forced");
    return;
  }
  if (!game::item::IsAbilityResetItem(item_id)) {
    refuse("not an AP reset item");
    return;
  }
  const std::expected<game::item::AbilityResetPlan, std::string_view> plan =
      game::item::PlanAbilityReset(user_.character_data().character_stat());
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  user_.mutable_character_data().mutable_character_stat() = plan->stat;
  user_.MarkDirty();
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  const uint64_t flags = plan->flags | user_.stat().ClampHpMpToMax();
  user_.stat().SendStatChanged(flags);
  user_.stat().RunStatChangedEvents(flags);
  util::LogInfo("[User] {} reset AP with item {}, {} AP back",
                user_.character_id(), item_id, plan->refunded);
  user_.socket().SendPacket(net::packets::wvs_context::AbilityResetItemResult(
      user_.character_id(), true));
}

void UserItemUse::OnAbilityChangeItemUseRequest(const int16_t position,
                                                const int32_t item_id,
                                                const uint64_t to,
                                                const uint64_t from) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} AP move item {} ({:#x} to {:#x}) refused: {}",
                  user_.character_id(), item_id, from, to, reason);
    user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user_.character_data(), 0, ExclRequestAnswer()));
  };
  if (user_.field() == nullptr || user_.dead() ||
      user_.stat().mutable_forced_stat().IsForced()) {
    refuse("not alive in a field, or the stats are forced");
    return;
  }
  if (!game::item::IsAbilityChangeItem(item_id)) {
    refuse("not an AP move item");
    return;
  }
  const std::expected<game::item::AbilityChangePlan, std::string_view> plan =
      game::item::PlanAbilityChange(user_.character_data().character_stat(), to,
                                    from);
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  user_.mutable_character_data().mutable_character_stat() = plan->stat;
  user_.MarkDirty();
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  const uint64_t flags = plan->flags | user_.stat().ClampHpMpToMax();
  user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user_.character_data(), flags, ExclRequestAnswer()));
  user_.stat().RunStatChangedEvents(flags);
}

void UserItemUse::OnSkillChangeItemUseRequest(const int16_t position,
                                              const int32_t item_id,
                                              const int32_t to_skill,
                                              const int32_t from_skill) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[User] {} SP move item {} ({} to {}) refused: {}",
                  user_.character_id(), item_id, from_skill, to_skill, reason);
    user_.socket().SendPacket(
        net::packets::wvs_context::ChangeSkillRecordResult(
            user_.character_data(), {}, true, false));
  };
  if (user_.field() == nullptr || user_.dead()) {
    refuse("not alive in a field");
    return;
  }
  if (!game::item::IsSkillChangeItem(item_id)) {
    refuse("not an SP move item");
    return;
  }
  const std::expected<game::item::SkillChangePlan, std::string_view> plan =
      game::item::PlanSkillChange(user_.character_data(), item_id, to_skill,
                                  from_skill);
  if (!plan) {
    refuse(plan.error());
    return;
  }
  if (!UseResetItem(position, item_id)) {
    refuse("the slot does not hold the item");
    return;
  }
  for (const game::character::SkillRecord& record : plan->records) {
    user_.mutable_character_data().SetSkillRecord(record);
  }
  user_.MarkDirty();
  user_.stat().RecalcStats();
  user_.socket().SendPacket(net::packets::wvs_context::ChangeSkillRecordResult(
      user_.character_data(), plan->records, true, false));
}

namespace {

using game::mob::IsInMobDarkTornado;

using game::inventory::InventoryType;

}  // namespace

std::optional<std::string_view> UserItemUse::CheckCharSlotIncItemUse(
    const int16_t position, const int32_t item_id) const {
  if (!game::item::IsCharSlotIncItem(item_id)) {
    return "not a character slot coupon";
  }
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(InventoryType::kConsume, position);
  if (slot == nullptr || game::item::Base(*slot).item_id != item_id) {
    return "item not at that position";
  }
  if (user_.account().character_slots() >=
      game::constants::kCharacterMaxSlotCount) {
    return "at the slot cap";
  }
  return std::nullopt;
}

bool UserItemUse::HasSpeakerItem(const int16_t position,
                                 const int32_t item_id) const {
  return game::item::GetSpeakerCashSlotItemType(item_id) !=
             game::item::SpeakerCashSlotItemType::kNone &&
         game::inventory::PlanRemoveAt(user_.character_data(),
                                       InventoryType::kCash, position, item_id,
                                       1, util::NowUnixMillis())
             .has_value();
}

bool UserItemUse::TakeSpeakerItem(const int16_t position,
                                  const int32_t item_id) {
  if (!HasSpeakerItem(position, item_id)) {
    user_.inventory().ApplyInventoryChange({}, true);
    return false;
  }
  const auto change = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kCash, position, item_id, 1,
      util::NowUnixMillis());
  user_.inventory().ApplyInventoryChange(
      change ? *change : game::inventory::InventoryChange{}, true);
  return change.has_value();
}

void UserItemUse::OnMapTransferRequest(
    const bool add, const uint8_t client_type, const int32_t field_id,
    const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::MapTransferListResult;
  using net::packets::wvs_context::MapTransferResult;
  using net::packets::wvs_context::MapTransferResultType;
  namespace constants = game::constants;
  if (now - last_map_transfer_request_ <
      constants::kMapTransferRequestInterval) {
    return;
  }
  last_map_transfer_request_ = now;
  const std::optional<uint8_t> list = constants::MapTransferList(client_type);
  if (!list || user_.field() == nullptr) {
    return;
  }
  std::vector<game::character::MapTransfer>& maps =
      user_.mutable_character_data().mutable_records().map_transfers;
  const auto in_list = [&](const game::character::MapTransfer& map) {
    return map.list == *list;
  };
  if (add) {
    const auto current = static_cast<uint32_t>(user_.field()->field_id());
    if (user_.field()->instance() != nullptr ||
        (user_.field()->field_template().field_limit() &
         constants::kMapTransferLimitedFieldOptions) != 0) {
      user_.socket().SendPacket(
          MapTransferResult(MapTransferResultType::kNotAvailableForList));
      return;
    }
    const auto count = std::ranges::count_if(maps, in_list);
    if (std::cmp_greater_equal(count, constants::kMapTransferSizes[*list]) ||
        std::ranges::any_of(maps, [&](const auto& map) {
          return in_list(map) && map.field_id == current;
        })) {
      return;
    }
    maps.push_back({.list = *list,
                    .slot = static_cast<uint8_t>(count),
                    .field_id = current});
  } else {
    const auto found = std::ranges::find_if(maps, [&](const auto& map) {
      return in_list(map) && std::cmp_equal(map.field_id, field_id);
    });
    if (found == maps.end()) {
      return;
    }
    const uint8_t removed = found->slot;
    maps.erase(found);
    for (game::character::MapTransfer& map : maps) {
      if (in_list(map) && map.slot > removed) {
        --map.slot;
      }
    }
  }
  user_.MarkDirty();
  user_.socket().SendPacket(MapTransferListResult(
      add ? MapTransferResultType::kRegistered
          : MapTransferResultType::kDeleted,
      client_type, *list, user_.character_data().records()));
}

namespace {

// The shortest time between two chalkboard openings of one user
constexpr auto kADBoardOpenInterval = std::chrono::milliseconds(1000);

}  // namespace

void UserItemUse::OnADBoardItemUse(
    const int16_t position, const int32_t item_id,
    const std::string_view message,
    const std::chrono::steady_clock::time_point now) {
  const std::string_view refusal = [&] -> std::string_view {
    if (user_.field() == nullptr) {
      return "no field";
    }
    if (now - last_ad_board_open_ < kADBoardOpenInterval) {
      return "throttled";
    }
    const game::inventory::InventoryItem* slot =
        user_.character_data().inventory(InventoryType::kCash).Find(position);
    if (slot == nullptr || !game::item::IsADBoardItem(item_id) ||
        game::item::Base(slot->item).item_id != item_id) {
      return "not held at that position";
    }
    const int64_t now_unix_millis = util::NowUnixMillis();
    if (game::item::Base(slot->item).IsExpired(now_unix_millis)) {
      return "expired";
    }
    if (user_.field()->field_template().personal_shop() != 0) {
      return "personalShop field";
    }
    if (user_.mini_room().mini_room_sn() != 0) {
      return "in a mini room";
    }
    if (user_.account().IsChatBlocked(now_unix_millis)) {
      return "chat blocked";
    }
    if (!game::chat::IsValidSpeakerText(message,
                                        game::chat::kADBoardMaxLength)) {
      return "bad message";
    }
    return {};
  }();
  if (!refusal.empty()) {
    util::LogDebug("[Item] {} chalkboard {} at {} refused: {}",
                   user_.character_id(), item_id, position, refusal);
    return;
  }
  last_ad_board_open_ = now;
  user_.mutable_remote_state().ad_board = message;
  user_.field()->user_pool().Broadcast(
      net::packets::user_pool::UserADBoard(user_));
}

void UserItemUse::OnWeatherItemUse(
    const int16_t position, const int32_t item_id,
    const std::string_view message,
    const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  const int64_t now_unix_millis = util::NowUnixMillis();
  const auto change = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kCash, position, item_id, 1,
      now_unix_millis);
  const std::string_view refusal = [&] -> std::string_view {
    if (user_.field() == nullptr || user_.dead()) {
      return "dead or in no field";
    }
    if (!game::field::IsBlowWeatherItem(item_id) || !change) {
      return "not held at that position";
    }
    const wz::FieldTemplate& here = user_.field()->field_template();
    if ((here.field_limit() & constants::kFieldOptCashWeatherConsumeLimit) !=
            0 ||
        here.field_type() == constants::kNoCashWeatherFieldType) {
      return "field limit";
    }
    if (!user_.field()->CanStartCashWeather()) {
      return "another weather is blowing";
    }
    if (user_.account().IsChatBlocked(now_unix_millis)) {
      return "chat blocked";
    }
    if (!game::chat::IsValidSpeakerText(message,
                                        game::chat::kWeatherMessageMaxLength)) {
      return "bad message";
    }
    return {};
  }();
  if (!refusal.empty()) {
    util::LogDebug("[Item] {} weather {} at {} refused: {}",
                   user_.character_id(), item_id, position, refusal);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  user_.field()->StartCashWeather(
      item_id, user_.character_data().character_stat().character_name, message,
      now);
}

void UserItemUse::OnADBoardClose() {
  if (user_.field() == nullptr) {
    return;
  }
  if (user_.mutable_remote_state().ad_board.empty()) {
    // Only LP 442 removes the balloon CWvsContext may still hold
    user_.socket().SendPacket(net::packets::user_pool::UserADBoard(user_));
    return;
  }
  user_.mutable_remote_state().ad_board.clear();
  user_.field()->user_pool().Broadcast(
      net::packets::user_pool::UserADBoard(user_));
}

std::optional<int32_t> UserItemUse::OnHyperTeleportRockUse(
    const int16_t position, const std::optional<int32_t> target_field,
    const bool by_name, const std::chrono::steady_clock::time_point now) {
  using net::packets::wvs_context::MapTransferResult;
  using net::packets::wvs_context::MapTransferResultType;
  namespace constants = game::constants;
  if (now - last_map_transfer_request_ <
      constants::kMapTransferRequestInterval) {
    return std::nullopt;
  }
  last_map_transfer_request_ = now;
  const auto refuse = [this](const MapTransferResultType type) {
    user_.socket().SendPacket(MapTransferResult(type));
    return std::nullopt;
  };
  const game::character::CharacterStat& stat =
      user_.character_data().character_stat();
  if (!target_field) {
    return refuse(MapTransferResultType::kTargetNotFound);
  }
  const game::inventory::InventoryItem* slot =
      user_.character_data()
          .inventory(game::inventory::InventoryType::kCash)
          .Find(position);
  if (slot == nullptr || user_.field() == nullptr || stat.hp <= 0 ||
      user_.field()->instance() != nullptr ||
      (user_.field()->field_template().field_limit() &
       constants::kMapTransferLimitedFieldOptions) != 0) {
    return refuse(MapTransferResultType::kCannotGo);
  }
  const game::item::ItemSlotBase& rock = game::item::Base(slot->item);
  if (rock.item_id != constants::kHyperTeleportRockItemId ||
      (rock.date_expire != 0 && rock.date_expire <= util::NowUnixMillis())) {
    return refuse(MapTransferResultType::kCannotGo);
  }
  if (stat.level < constants::kMapTransferMinLevel) {
    return refuse(MapTransferResultType::kLevelTooLow);
  }
  if (*target_field == user_.field()->field_id()) {
    return refuse(MapTransferResultType::kCurrentField);
  }
  const wz::FieldTemplate* target =
      wz::FieldInfo::Get().GetField(*target_field);
  const auto saved = std::ranges::any_of(
      user_.character_data().records().map_transfers, [&](const auto& map) {
        return map.list == constants::kHyperTeleportRockList &&
               std::cmp_equal(map.field_id, *target_field);
      });
  if (target == nullptr ||
      (!by_name && !saved &&
       !wz::FieldInfo::Get().IsWorldMapField(*target_field)) ||
      (target->field_limit() & constants::kMapTransferLimitedFieldOptions) !=
          0) {
    return refuse(MapTransferResultType::kCannotGo);
  }
  if (stat.level < target->lv_limit()) {
    return refuse(MapTransferResultType::kRequirementsNotMet);
  }
  return target_field;
}

namespace {

// CWvsContext::SendStatChangeItemUseRequest 0x16ADC50: CanSendExclRequest(200)
constexpr auto kStatChangeItemUseInterval = std::chrono::milliseconds(200);

constexpr auto kFieldConsumeItemCoolTimeSlack = std::chrono::milliseconds(500);

// KMST FIELDOPT_STATCHANGEITEMCONSUMELIMIT, checked by 0x16ADC50 on CField+860
constexpr uint32_t kFieldOptStatChangeItemConsumeLimit = 0x400;

// CWvsContext::SendScriptRunItemRequest 0x16AEBD0: CanSendExclRequest(500)
constexpr auto kScriptItemUseInterval = std::chrono::milliseconds(500);

// SendScriptRunItemRequest 0x16AEBD0 tests the scroll limit bits for it only
constexpr int32_t kAgentSummonScriptItem = 2430011;

constexpr int32_t kMobPotionRange = 800;

}  // namespace

std::optional<std::string_view> UserItemUse::CheckScriptItemUse(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  if (now - last_script_item_use_ < kScriptItemUseInterval) {
    return "too fast";
  }
  last_script_item_use_ = now;
  if (user_.character_data().character_stat().hp <= 0) {
    return "dead";
  }
  if (!game::item::IsScriptRunItem(item_id) &&
      !game::item::IsScriptRunCashItem(item_id)) {
    return "not a script run item";
  }
  if (item_id == kAgentSummonScriptItem && user_.field() != nullptr &&
      (user_.field()->field_template().field_limit() &
       (game::constants::kFieldOptPortalScrollLimit |
        game::constants::kFieldOptSpecificPortalScrollLimit)) != 0) {
    return "the field limits portal scrolls";
  }
  const std::optional<game::inventory::InventoryType> type =
      game::item::GetInventoryType(item_id);
  const game::inventory::InventoryItem* slot =
      type ? user_.character_data().inventory(*type).Find(position) : nullptr;
  if (slot == nullptr || game::item::Base(slot->item).item_id != item_id) {
    return "item not at that position";
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || item->spec_script().empty()) {
    return "no Item.wz script";
  }
  return std::nullopt;
}

std::optional<std::string_view> UserItemUse::CheckStatChangeItem(
    const int32_t item_id,
    const std::chrono::steady_clock::time_point now) const {
  const CharacterStat& stat = user_.character_data().character_stat();
  if (stat.hp <= 0) {
    return "dead";
  }
  if (!game::item::IsStateChangeItem(item_id)) {
    return "not a stat change item";
  }
  if (game::mob::IsMobDiseaseActive(
          user_.buffs().mutable_temporary_stats(),
          game::stat::CharacterTemporaryStat::kStopPortion, now)) {
    return "potions stopped by a mob skill";
  }
  if (IsInMobDarkTornado(user_.buffs().mutable_temporary_stats(), now)) {
    return "held by a mob DarkTornado";
  }
  if (user_.stat().IsVampDeath(now)) {
    return "trapped by VampDeath";
  }
  if (AreConsumablesBlocked(now) &&
      game::mob::IsMobDiseaseActive(user_.buffs().mutable_temporary_stats(),
                                    game::stat::CharacterTemporaryStat::kStun,
                                    now)) {
    return "consumables blocked by an encounter stun";
  }
  if (user_.field() != nullptr) {
    const wz::FieldTemplate& field_template = user_.field()->field_template();
    if ((static_cast<uint32_t>(field_template.field_limit()) &
         kFieldOptStatChangeItemConsumeLimit) != 0) {
      return "field limit";
    }
    const game::field::FieldInstance* instance = user_.field()->instance();
    const game::field::PartyQuestRun* run =
        instance != nullptr ? instance->party_quest() : nullptr;
    const int32_t cool_time =
        std::max(field_template.consume_item_cool_time(),
                 run != nullptr ? run->definition().consume_item_cool_time : 0);
    if (cool_time > 0 &&
        now - last_consume_item_use_ <
            std::chrono::seconds(cool_time) - kFieldConsumeItemCoolTimeSlack) {
      return "field cool time";
    }
  }
  return std::nullopt;
}

bool UserItemUse::BuyItemBuff(const int32_t item_id, const int32_t price,
                              const std::chrono::steady_clock::time_point now) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (user_.field() == nullptr || item == nullptr || price <= 0 ||
      CheckStatChangeItem(item_id, now) ||
      !user_.inventory().CanIncMoney(-int64_t{price}) ||
      user_.character_data().character_stat().level < item->req_level()) {
    return false;
  }
  const auto effect = game::item::GetStatChangeEffect(*item);
  if (effect.RefusedWhole() || effect.buff.empty() ||
      effect.buff.duration_ms <= 0 ||
      !effect.buff.AllowsField(user_.field()->field_id()) ||
      !user_.inventory().IncMoney(-int64_t{price}, true)) {
    return false;
  }
  last_consume_item_use_ = now;
  user_.buffs().ApplyItemBuff(effect.buff, item_id, now);
  util::LogDebug("[Script] {} bought item buff {} for {} mesos",
                 user_.character_id(), item_id, price);
  return true;
}

std::optional<std::string> UserItemUse::OnStatChangeItemUseRequest(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} CP 160 item {} at {} refused: {}",
                   user_.character_id(), item_id, position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (now - last_stat_change_item_use_ < kStatChangeItemUseInterval) {
    refuse("too fast");
    return std::nullopt;
  }
  last_stat_change_item_use_ = now;
  if (const auto reason = CheckStatChangeItem(item_id, now)) {
    refuse(*reason);
    return std::nullopt;
  }
  if (item_id == game::donor::kCloneSoda &&
      game::donor::IsCloneSodaAt(user_, position)) {
    game::donor::ToggleCloneSoda(user_, position);
    user_.inventory().ApplyInventoryChange({}, true);
    return std::nullopt;
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    refuse("unknown item");
    return std::nullopt;
  }
  if (game::constants::profession::IsItemPotRewardPouch(item_id)) {
    last_consume_item_use_ = now;
    return OpenItemPotRewardPouch(position, item_id);
  }
  if (item->mob_potion() != 0) {
    game::field::Field* field = user_.field();
    const int32_t target_template = item->spec_mob_id();
    const int32_t heal_amount = item->spec_mob_hp();
    if (field == nullptr || target_template <= 0 || heal_amount <= 0) {
      refuse("invalid mob potion");
      return std::nullopt;
    }
    game::field::ObjectId target_mob_id = 0;
    int64_t best_dist = -1;
    const FieldPosition& pos = user_.position();
    for (const game::mob::Mob& mob : field->mob_pool().mobs()) {
      if (mob.dead() || mob.template_id() != target_template ||
          mob.hp() >= mob.max_hp()) {
        continue;
      }
      const int64_t dx = int64_t{mob.x()} - pos.x;
      const int64_t dy = int64_t{mob.y()} - pos.y;
      if (dx < -kMobPotionRange || dx > kMobPotionRange ||
          dy < -kMobPotionRange || dy > kMobPotionRange) {
        continue;
      }
      const int64_t dist = (dx * dx) + (dy * dy);
      if (best_dist < 0 || dist < best_dist) {
        best_dist = dist;
        target_mob_id = mob.object_id();
      }
    }
    if (target_mob_id == 0) {
      refuse("no wounded target mob in range");
      return std::nullopt;
    }
    const auto change = game::inventory::PlanUse(
        user_.character_data(), InventoryType::kConsume, position, item_id, 1,
        util::NowUnixMillis());
    if (!change) {
      refuse("no such item at the position");
      return std::nullopt;
    }
    last_consume_item_use_ = now;
    user_.inventory().ApplyInventoryChange(*change, true);
    static_cast<void>(field->HealMob(target_mob_id, heal_amount, 0, 0, now));
    return std::nullopt;
  }
  const game::item::StatChangeEffect effect =
      game::item::GetStatChangeEffect(*item);
  if (!effect.Applicable()) {
    refuse("no effect the server applies");
    return std::nullopt;
  }
  if (effect.RefusedWhole()) {
    util::LogDebug("[Item] {} item {} buff key {} is not mapped",
                   user_.character_id(), item_id, effect.unsupported_key);
    refuse("unmapped buff key");
    return std::nullopt;
  }
  if (!effect.buff.AllowsField(
          user_.field() != nullptr ? user_.field()->field_id() : 0)) {
    refuse("outside the item's spec/con fields");
    return std::nullopt;
  }
  const auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    refuse("no such item at the position");
    return std::nullopt;
  }
  last_consume_item_use_ = now;
  user_.inventory().ApplyInventoryChange(*change, true);
  ApplyStatChangeItemEffect(item_id, now);
  return std::nullopt;
}

bool UserItemUse::ApplyStatChangeItemEffect(
    const int32_t item_id, const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} stat change effect of item {} refused: {}",
                   user_.character_id(), item_id, why);
    return false;
  };
  if (user_.character_data().character_stat().hp <= 0) {
    return refuse("dead");
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    return refuse("unknown item");
  }
  const game::item::StatChangeEffect effect =
      game::item::GetStatChangeEffect(*item);
  if (!effect.Applicable()) {
    return refuse("no effect the server applies");
  }
  if (effect.RefusedWhole()) {
    return refuse("unmapped buff key");
  }
  if (!effect.buff.AllowsField(
          user_.field() != nullptr ? user_.field()->field_id() : 0)) {
    return refuse("outside the item's spec/con fields");
  }
  if (game::item::IsInflationItem(item_id)) {
    user_.item_upgrade().ResetSoulMp();
  }
  const int32_t zone_rate =
      user_.field() != nullptr
          ? game::mob::MobZoneRecoveryRate(*user_.field(), user_,
                                           game::mob::MobZoneRecovery::kConsume)
          : game::mob::kMobZoneFullRecoveryRate;
  const game::item::StatChangeHeal heal = game::item::ResolveHeal(
      effect, user_.stat().mutable_basic_stat().mhp,
      user_.stat().mutable_basic_stat().mmp,
      static_cast<int32_t>(
          int64_t{game::skill::GetPotionHpRate(user_.character_data())} *
          zone_rate / game::mob::kMobZoneFullRecoveryRate));
  if (heal.hp > 0) {
    user_.stat().IncHp(heal.hp);
  }
  if (heal.mp > 0 && !game::character::IsNoManaJob(
                         user_.character_data().character_stat().job)) {
    user_.stat().IncMp(heal.mp);
  }
  for (const game::item::ItemCureStat& cure : game::item::kItemCureStats) {
    if (effect.Cures(cure.cure)) {
      user_.buffs().ResetTemporaryStatByStat(cure.stat);
    }
  }
  if (effect.GivesTraitExp()) {
    std::ignore = user_.stat().IncNonCombatStatExp(effect.trait_exp, true);
  }
  if (effect.buff.duration_ms > 0 && !effect.buff.empty()) {
    user_.buffs().ApplyItemBuff(effect.buff, item_id, now);
  }
  if (effect.Partial()) {
    util::LogDebug("[Item] {} item {} has effects the server does not apply",
                   user_.character_id(), item_id);
  }
  return true;
}

std::optional<int32_t> UserItemUse::OnPortalScrollUse(
    const int16_t position, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  namespace constants = game::constants;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} CP 199 item {} at {} refused: {}",
                   user_.character_id(), item_id, position, why);
    user_.inventory().ApplyInventoryChange({}, true);
    return std::optional<int32_t>{};
  };
  if (now - last_portal_scroll_use_ < constants::kPortalScrollUseInterval) {
    return refuse("too fast");
  }
  last_portal_scroll_use_ = now;
  if (user_.character_data().character_stat().hp <= 0 ||
      user_.field() == nullptr) {
    return refuse("dead");
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (!game::item::IsPortalScrollItem(item_id) || item == nullptr) {
    return refuse("not a portal scroll");
  }
  const wz::FieldTemplate& here = user_.field()->field_template();
  if ((here.field_limit() & constants::kFieldOptPortalScrollLimit) != 0) {
    return refuse("field limit");
  }
  const int32_t move_to = item->spec_ints().Has(wz::ItemSpecInt::kMoveTo)
                              ? item->spec_move_to()
                              : constants::kPortalScrollReturnMap;
  int32_t target = move_to;
  if (move_to == constants::kPortalScrollReturnMap) {
    target = here.return_map();
  } else if ((here.field_limit() &
              constants::kFieldOptSpecificPortalScrollLimit) != 0) {
    return refuse("field limit on a fixed moveTo");
  } else if (item->spec_ignore_continent() == 0 &&
             user_.field()->field_id() / constants::kContinentFieldDivisor !=
                 move_to / constants::kContinentFieldDivisor) {
    return refuse("another continent");
  }
  if (target == constants::kPortalScrollReturnMap ||
      wz::FieldInfo::Get().GetField(target) == nullptr) {
    return refuse("no field to move to");
  }
  const auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    return refuse("no such item at the position");
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  if (const int32_t record = item->spec_return_map_qr();
      record > 0 && std::in_range<uint16_t>(record)) {
    user_.quests().SetQuestRecord(static_cast<uint16_t>(record),
                                  std::to_string(user_.field()->field_id()));
  }
  return target;
}

void UserItemUse::OnBridleItemUse(
    const int16_t position, const int32_t item_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} CP 178 item {} at {} on mob {} refused: {}",
                   user_.character_id(), item_id, position, mob_id, why);
    user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (!game::item::IsBridleItem(item_id) || item == nullptr ||
      !item->info_ints().Has(wz::ItemInfoInt::kMob) ||
      !item->info_ints().Has(wz::ItemInfoInt::kCreate)) {
    refuse("not a bridle item");
    return;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.RemoveAt(InventoryType::kConsume, position, item_id, 1);
  builder.Add(item->create(), 1, 0);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse(std::format("the item or room for {} is missing ({})",
                       item->create(), std::to_underlying(change.error())));
    return;
  }
  if (user_.character_data().character_stat().hp <= 0 ||
      user_.field() == nullptr) {
    refuse("dead or in no field");
    return;
  }
  const game::mob::Mob* mob = user_.field()->mob_pool().Find(mob_id);
  if (mob == nullptr || mob->dead() || mob->template_id() != item->mob()) {
    refuse("no live mob of the item's template");
    return;
  }
  const int32_t dx = mob->x() - user_.position().x;
  const int32_t dy = mob->y() - user_.position().y;
  const int32_t slack = game::constants::kBridleRectSlack;
  const bool in_x = dx >= item->left() - slack && dx <= item->right() + slack;
  const bool in_y =
      dy >= item->top() - slack &&
      dy <= item->bottom() + slack + game::constants::kBridleMobBodyHeight;
  if (!in_x || !in_y) {
    refuse(std::format("out of the rect by ({}, {})", dx, dy));
    return;
  }
  const bool too_strong =
      item->info_ints().Has(wz::ItemInfoInt::kMobHp) &&
      mob->hp() * util::kPercent > mob->max_hp() * item->mob_hp();
  const net::OutPacket effect =
      net::packets::mob_pool::MobCatchEffect(mob_id, !too_strong);
  if (too_strong) {
    user_.socket().SendPacket(effect);
    user_.socket().SendPacket(net::packets::wvs_context::BridleMobCatchFail(
        net::packets::wvs_context::BridleMobCatchResult::kTooStrong, item_id));
    refuse(std::format("HP {} of {} above {}%", mob->hp(), mob->max_hp(),
                       item->mob_hp()));
    return;
  }
  user_.field()->user_pool().Broadcast(effect);
  if (!user_.field()->RemoveMob(mob_id, game::mob::MobLeaveType::kRemove,
                                now)) {
    util::LogError("[Item] {} caught mob {} was already gone",
                   user_.character_id(), mob_id);
  }
  user_.inventory().ApplyInventoryChange(*change, true);
}

std::optional<std::string> UserItemUse::OpenItemPotRewardPouch(
    const int16_t position, const int32_t item_id) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} pouch {} at {} refused: {}", user_.character_id(),
                   item_id, position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  const game::item::ItemSlot* pouch =
      user_.character_data().GetItem(InventoryType::kConsume, position);
  if (pouch == nullptr || game::item::Base(*pouch).item_id != item_id ||
      user_.field() == nullptr || user_.field()->rng() == nullptr) {
    refuse("no pouch at the position, or no field");
    return std::nullopt;
  }
  const std::span<const wz::ItemReward> items =
      wz::ItemInfo::Get().GetItemRewards(item_id);
  const std::span<const wz::ItemMesoReward> mesos =
      wz::ItemInfo::Get().GetItemMesoRewards(item_id);
  int64_t total = 0;
  for (const wz::ItemReward& reward : items) {
    total += reward.prob;
  }
  for (const wz::ItemMesoReward& reward : mesos) {
    total += reward.prob;
  }
  if (total <= 0 || total > std::numeric_limits<int32_t>::max()) {
    refuse("no reward lines");
    return std::nullopt;
  }
  const int64_t now = util::NowUnixMillis();
  for (const wz::ItemReward& line : items) {
    game::inventory::PlanBuilder fits(user_.character_data());
    fits.RemoveAt(InventoryType::kConsume, position, item_id, 1);
    fits.Add(line.item_id, line.count, 0);
    if (!fits.Finish(user_.inventory().available_item_sns())) {
      user_.socket().SendPacket(net::packets::message::DropPickUpRefused(
          net::packets::message::DropPickUpMessageType::kInventoryFull));
      refuse(std::format("line {} does not fit, so no line is rolled",
                         line.item_id));
      return std::nullopt;
    }
  }
  for (const wz::ItemMesoReward& line : mesos) {
    if (!user_.inventory().CanIncMoney(line.meso)) {
      refuse(
          std::format("{} mesos do not fit, so no line is rolled", line.meso));
      return std::nullopt;
    }
  }
  util::Rng& rng = *user_.field()->rng();
  int32_t roll = rng.NextInt(0, static_cast<int32_t>(total) - 1);
  for (const wz::ItemMesoReward& reward : mesos) {
    if (roll >= reward.prob) {
      roll -= reward.prob;
      continue;
    }
    const auto change = game::inventory::PlanUse(user_.character_data(),
                                                 InventoryType::kConsume,
                                                 position, item_id, 1, now);
    if (!change || !user_.inventory().CanIncMoney(reward.meso)) {
      refuse(std::format("{} mesos do not fit", reward.meso));
      return std::nullopt;
    }
    user_.inventory().ApplyInventoryChange(*change, true);
    static_cast<void>(user_.inventory().IncMoney(reward.meso, true));
    util::LogInfo("[Item] {} opened pouch {}: {} mesos", user_.character_id(),
                  item_id, reward.meso);
    if (reward.world_msg.empty()) {
      return std::nullopt;
    }
    std::string notice(reward.world_msg);
    for (const auto& [key, value] :
         {std::pair<std::string_view, std::string>{
              "/name", user_.character_data().character_stat().character_name},
          {"/meso", std::to_string(reward.meso)}}) {
      for (size_t at = notice.find(key); at != std::string::npos;
           at = notice.find(key, at + value.size())) {
        notice.replace(at, key.size(), value);
      }
    }
    return notice;
  }
  const wz::ItemReward* reward = nullptr;
  for (const wz::ItemReward& line : items) {
    if (roll < line.prob) {
      reward = &line;
      break;
    }
    roll -= line.prob;
  }
  if (reward == nullptr) {
    refuse("no reward line rolled");
    return std::nullopt;
  }
  const int64_t period_millis =
      int64_t{reward->period} * util::kMillisPerMinute;
  std::expected<game::inventory::InventoryChange,
                game::inventory::InventoryError>
      change = std::unexpected(game::inventory::InventoryError::kInvalidCount);
  std::optional<game::item::ItemSlot> placed;
  if (game::item::GetInventoryType(reward->item_id) == InventoryType::kEquip) {
    auto created = game::item::CreateItem(
        {.item_id = reward->item_id,
         .count = 1,
         .source = game::item::ItemSource::kScript,
         .period_millis = period_millis,
         .variance = game::item::VarianceOfVariationOption(reward->variable)},
        now, rng);
    if (!created) {
      refuse(std::format("reward {} could not be made", reward->item_id));
      return std::nullopt;
    }
    placed = std::move(*created);
    if (user_.inventory().available_item_sns() == 0) {
      refuse("no item serial free");
      return std::nullopt;
    }
    change = game::inventory::PlanRemoveAndPlace(user_.character_data(),
                                                 item_id, 1, *placed, now);
  } else {
    game::inventory::PlanBuilder builder(user_.character_data());
    builder.RemoveAt(InventoryType::kConsume, position, item_id, 1);
    builder.Add(reward->item_id, reward->count,
                period_millis > 0 ? now + period_millis : 0);
    change = builder.Finish(user_.inventory().available_item_sns());
  }
  if (!change) {
    if (change.error() == game::inventory::InventoryError::kInventoryFull) {
      user_.socket().SendPacket(net::packets::message::DropPickUpRefused(
          net::packets::message::DropPickUpMessageType::kInventoryFull));
    }
    refuse(std::format("reward {} does not fit ({})", reward->item_id,
                       std::to_underlying(change.error())));
    return std::nullopt;
  }
  user_.inventory().ApplyInventoryChange(*change, true,
                                         placed ? &*placed : nullptr);
  util::LogInfo("[Item] {} opened pouch {}: {} x{}", user_.character_id(),
                item_id, reward->item_id, reward->count);
  return std::nullopt;
}

void UserItemUse::OnRewardBoxCashItemUse(const int16_t position,
                                         const int32_t item_id) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} reward box {} at {} refused: {}",
                   user_.character_id(), item_id, position, reason);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  const game::item::ItemSlot* box =
      user_.character_data().GetItem(InventoryType::kCash, position);
  if (box == nullptr || game::item::Base(*box).item_id != item_id) {
    refuse("no box at the position");
    return;
  }
  if (user_.field() == nullptr) {
    refuse("not in a field");
    return;
  }
  const wz::ItemReward* reward = game::item::RollItemReward(
      wz::ItemInfo::Get().GetItemRewards(item_id), *user_.field()->rng());
  if (reward == nullptr) {
    refuse("no reward lines");
    return;
  }
  const int64_t now = util::NowUnixMillis();
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.RemoveAt(InventoryType::kCash, position, item_id, 1);
  builder.Add(reward->item_id, reward->count,
              reward->period > 0
                  ? now + (std::chrono::milliseconds(
                               std::chrono::minutes(reward->period)))
                              .count()
                  : 0);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    if (change.error() == game::inventory::InventoryError::kInventoryFull) {
      user_.socket().SendPacket(net::packets::message::DropPickUpRefused(
          net::packets::message::DropPickUpMessageType::kInventoryFull));
    }
    refuse(std::format("reward {} does not fit ({})", reward->item_id,
                       std::to_underlying(change.error())));
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  util::LogInfo("[Item] {} opened reward box {}: {} x{}", user_.character_id(),
                item_id, reward->item_id, reward->count);
  user_.socket().SendPacket(
      net::packets::user::UserEffectLocalLotteryUse(item_id, reward->effect));
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::user::UserEffectRemoteLotteryUse(user_.character_id(),
                                                     item_id, reward->effect),
      &user_);
}

void UserItemUse::OnKarmaScissorsUse(const int16_t position,
                                     const int32_t item_id,
                                     const uint32_t target_tab,
                                     const uint32_t target_position) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Item] {} scissors {} on tab {} slot {} refused: {}",
                   user_.character_id(), item_id, target_tab, target_position,
                   reason);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  const wz::ItemTemplate* scissors = wz::ItemInfo::Get().GetItem(item_id);
  if (scissors == nullptr || scissors->karma() <= 0) {
    refuse("not scissors");
    return;
  }
  if (target_tab <
          static_cast<uint32_t>(std::to_underlying(InventoryType::kEquip)) ||
      target_tab >=
          static_cast<uint32_t>(std::to_underlying(InventoryType::kCash)) ||
      target_position == 0 ||
      !std::in_range<int16_t>(static_cast<int32_t>(target_position))) {
    refuse("bad target");
    return;
  }
  const auto tab = static_cast<InventoryType>(target_tab);
  const auto slot_position =
      static_cast<int16_t>(static_cast<int32_t>(target_position));
  game::inventory::Inventory& inventory =
      user_.mutable_character_data().mutable_inventory(tab);
  const game::inventory::InventoryItem* target = inventory.Find(slot_position);
  const wz::ItemTemplate* source =
      target != nullptr
          ? wz::ItemInfo::Get().GetItem(game::item::Base(target->item).item_id)
          : nullptr;
  if (source == nullptr) {
    refuse("no item there");
    return;
  }
  if (const auto refused = game::item::CheckKarmaScissors(target->item, *source,
                                                          scissors->karma())) {
    refuse(*refused);
    return;
  }
  auto change = game::inventory::PlanRemoveAt(
      user_.character_data(), InventoryType::kCash, position, item_id, 1,
      util::NowUnixMillis());
  if (!change) {
    refuse("scissors not at that position");
    return;
  }
  game::inventory::InventoryItem cut = *target;
  game::item::ApplyKarmaScissors(cut.item);
  const int32_t target_id = game::item::Base(cut.item).item_id;
  const auto* bundle = std::get_if<game::item::ItemSlotBundle>(&cut.item);
  const game::inventory::InventoryOperation shown{
      .type = game::inventory::InventoryOperationType::kAdd,
      .tab = tab,
      .position = slot_position,
      .value = bundle != nullptr ? bundle->number : 1,
      .item_id = target_id,
      .date_expire = game::item::Base(cut.item).date_expire,
      .client_only = true};
  if (!change->Push(shown)) {
    refuse("change did not fit");
    return;
  }
  inventory.Put(std::move(cut));
  user_.MarkDirty();
  user_.inventory().ApplyInventoryChange(*change, true);
  util::LogInfo("[Item] {} used scissors {} on item {}", user_.character_id(),
                item_id, target_id);
}

namespace {

namespace ec = game::constants;

// Item.wz info/success is a percent
constexpr int32_t kLuckyItemMaxSuccess = 100;

}  // namespace

void UserItemUse::OnLuckyItemUseRequest(
    const int16_t position, const int16_t equip_position,
    const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[Item] {} lucky item at {} on {} refused: {}",
                   user_.character_id(), position, equip_position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (const auto refused = user_.item_upgrade().CheckUpgradeRequest(now)) {
    refuse(*refused);
    return;
  }
  if (equip_position != game::item::kZeroLapisPosition) {
    refuse("CUIEgoEquip sends -10");
    return;
  }
  if (const auto refused =
          game::item::CheckZeroWeaponWindow(user_.character_data())) {
    refuse(*refused);
    return;
  }
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(InventoryType::kConsume, position);
  const int32_t item_id = slot != nullptr ? game::item::Base(*slot).item_id : 0;
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || !game::item::IsZeroLuckyItem(item_id)) {
    refuse("no lucky item at the position");
    return;
  }
  const int32_t set_item_id = item->set_item_category();
  if (set_item_id <= 0) {
    refuse("the lucky item names no set");
    return;
  }
  const auto used =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (!used) {
    refuse("lucky item cannot be used");
    return;
  }
  const bool success = user_.field()->rng()->Roll(
      std::clamp(item->success(), 0, kLuckyItemMaxSuccess),
      ec::kMaxSuccessPercent);
  util::LogDebug("[Item] {} lucky item {} for set {}: {}", user_.character_id(),
                 item_id, set_item_id, success ? "set" : "failed");
  user_.inventory().ApplyInventoryChange(*used, true);
  if (success) {
    user_.quests().SetQuestRecord(game::item::kZeroJokerSetQuestId,
                                  std::to_string(set_item_id));
    user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  }
  const net::OutPacket effect = net::packets::user::UserShowItemLuckyItemEffect(
      user_.character_id(), success, set_item_id);
  if (!success || user_.field() == nullptr) {
    user_.socket().SendPacket(effect);
    return;
  }
  user_.field()->user_pool().Broadcast(effect);
}

UserItemUse::UserItemUse(User& user) : user_(user) {}

}  // namespace lonems::user
