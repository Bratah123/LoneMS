#include "user/stat/user_inner_ability.h"

#include <algorithm>
#include <cassert>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/inner_ability/inner_ability.h"
#include "game/constants/character/inner_ability_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/stat/stat_bonus.h"
#include "net/client_socket.h"
#include "net/packets/wvs_context/bohab_manager_packet.h"
#include "net/packets/wvs_context/character_potential_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/inner_ability_info.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::user {

namespace {

using game::character::CharacterStat;

}  // namespace

void UserInnerAbility::RefreshCoreAura(const bool send) {
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  if (rng == nullptr || !user_.has_character_data()) {
    return;
  }
  const std::optional<game::character::CoreAura> refreshed =
      game::character::PlanCoreAuraRefresh(
          user_.character_data().ex().core_aura,
          user_.character_data().character_stat().level,
          game::character::HasCoreAuraSkill(user_.character_data()),
          util::NowUnixMillis(), *rng);
  if (!refreshed) {
    return;
  }
  util::LogInfo("[Item] {} Core Aura refreshed to rank {}",
                user_.character_id(), refreshed->level);
  SetCoreAura(*refreshed, send);
}

void UserInnerAbility::SetCoreAura(const game::character::CoreAura& aura,
                                   const bool send) {
  user_.mutable_character_data().mutable_ex().core_aura = aura;
  user_.stat().RecalcStats(game::stat::StatLayer::kBasic);
  user_.MarkDirty();
  if (send) {
    user_.socket().SendPacket(
        net::packets::wvs_context::BohabManagerCharacterDataResult(
            user_.character_data()));
  }
}

void UserInnerAbility::OnJettCoreRequest(
    const game::character::JettCoreRequest kind, const uint32_t slot) {
  using game::character::JettCoreRequest;
  using game::inventory::InventoryType;
  const auto refuse = [&](const std::string_view why) {
    util::LogWarn("[Item] {} Core Aura request {} at slot {} refused: {}",
                  user_.character_id(), std::to_underlying(kind), slot, why);
    user_.socket().SendPacket(
        net::packets::wvs_context::BohabManagerCharacterDataFailed());
  };
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  if (rng == nullptr || user_.dead()) {
    refuse("not alive in a field");
    return;
  }
  const auto in_group = [kind](const int32_t id) {
    switch (kind) {
      case JettCoreRequest::kReconfigure:
        return game::item::IsJettCoreDustItem(id);
      case JettCoreRequest::kSolidify:
        return game::item::IsJettCoreSolidifierItem(id);
      case JettCoreRequest::kRotate:
        return game::item::IsJettCoreShifterItem(id);
    }
    return false;
  };
  // The u32 names no tab: a dust may be a Use item or a cash one
  std::optional<InventoryType> tab;
  int32_t item_id = 0;
  bool ambiguous = false;
  for (const InventoryType type :
       {InventoryType::kConsume, InventoryType::kCash}) {
    const game::inventory::Inventory& inventory =
        user_.character_data().inventory(type);
    if (slot < 1 || slot > inventory.slot_count()) {
      continue;
    }
    const game::inventory::InventoryItem* held =
        inventory.Find(static_cast<int16_t>(slot));
    if (held != nullptr && in_group(game::item::Base(held->item).item_id)) {
      ambiguous = tab.has_value();
      tab = type;
      item_id = game::item::Base(held->item).item_id;
    }
  }
  if (ambiguous) {
    refuse("an item of the request's group at the slot in both tabs");
    return;
  }
  const wz::ItemTemplate* item =
      tab ? wz::ItemInfo::Get().GetItem(item_id) : nullptr;
  if (!tab || item == nullptr) {
    refuse("no item of the request's group at the slot");
    return;
  }
  const CharacterStat& stat = user_.character_data().character_stat();
  if (!game::character::HasCoreAuraSkill(user_.character_data())) {
    refuse("no Core Aura skill");
    return;
  }
  // The three senders from 0x16BC44C check the job the same way
  if (!game::job::IsJobLine(stat.job, game::job::Job::kJett2) &&
      stat.job != game::job::JobId(game::job::Job::kJett)) {
    refuse("not a Jett");
    return;
  }
  const int64_t now = util::NowUnixMillis();
  const std::optional<game::character::CoreAura> refreshed =
      game::character::PlanCoreAuraRefresh(
          user_.character_data().ex().core_aura, stat.level, true, now, *rng);
  const game::character::CoreAura current =
      refreshed ? *refreshed : user_.character_data().ex().core_aura;
  std::expected<game::character::CoreAura, game::character::CoreAuraError>
      planned = std::unexpected(game::character::CoreAuraError::kNoAura);
  switch (kind) {
    case JettCoreRequest::kReconfigure:
      planned = game::character::PlanCoreAuraReconfigure(
          current, stat.level,
          game::character::IsJettFullCoreWorn(user_.character_data()),
          {.grade = item->shared_stat_cost_grade(),
           .level_variation = item->level_variation()},
          now, *rng);
      break;
    case JettCoreRequest::kSolidify:
      planned = game::character::PlanCoreAuraSolidify(
          current,
          {.add_seconds = item->add_time(),
           .max_days = item->max_days(),
           .extend_limit = item->extend_limit() != 0},
          now);
      break;
    case JettCoreRequest::kRotate:
      planned = game::character::PlanCoreAuraRotate(current);
      break;
  }
  if (!planned) {
    if (refreshed) {
      util::LogWarn("[Item] {} Core Aura item {} refused after a refresh: {}",
                    user_.character_id(), item_id,
                    game::character::CoreAuraErrorName(planned.error()));
      SetCoreAura(*refreshed, true);
      return;
    }
    refuse(game::character::CoreAuraErrorName(planned.error()));
    return;
  }
  const std::expected<game::inventory::InventoryChange,
                      game::inventory::InventoryError>
      used =
          game::inventory::PlanUse(user_.character_data(), *tab,
                                   static_cast<int16_t>(slot), item_id, 1, now);
  if (!used) {
    refuse("the item cannot be used");
    return;
  }
  user_.inventory().ApplyInventoryChange(*used, false);
  util::LogInfo(
      "[Item] {} Core Aura item {}: rank {}, PAD {} DEX {} LUK {} MAD {} INT "
      "{} STR {} of {}",
      user_.character_id(), item_id, planned->level, planned->pad, planned->dex,
      planned->luk, planned->mad, planned->int_, planned->str,
      planned->stat_max);
  SetCoreAura(*planned, true);
}

bool UserInnerAbility::IncHonorExp(const int32_t delta) {
  namespace constants = game::constants;
  if (delta == 0) {
    return false;
  }
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  const int64_t highest = std::numeric_limits<int32_t>::max();
  ex.honor_exp = static_cast<int32_t>(
      std::clamp(int64_t{ex.honor_exp} + delta, int64_t{0}, highest));
  int32_t levels = 0;
  if (delta > 0) {
    ex.honor_exp_earned = static_cast<int32_t>(
        std::min(int64_t{ex.honor_exp_earned} + delta, highest));
    const int32_t honor_level =
        ex.honor_exp_earned / constants::kHonorExpPerHonorLevel;
    if (honor_level > ex.honor_level) {
      levels = honor_level - ex.honor_level;
      ex.honor_level = honor_level;
    }
  }
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::CharacterHonorExp(ex.honor_exp));
  if (levels > 0) {
    util::LogInfo("[InnerAbility] {} reached Honor Level {}",
                  user_.character_id(), ex.honor_level);
    GiveHonorLevelCirculators(levels);
  }
  return true;
}

void UserInnerAbility::GainMobHonorExp(const int32_t mob_level,
                                       const bool boss) {
  namespace constants = game::constants;
  const int32_t level = user_.character_data().character_stat().level;
  if (!boss && mob_level + constants::kHonorExpMobLevelGap < level) {
    return;
  }
  static_cast<void>(IncHonorExp(boss ? constants::kHonorExpPerBossKill
                                     : constants::kHonorExpPerMobKill));
}

void UserInnerAbility::GiveHonorLevelCirculators(const int32_t count) {
  namespace constants = game::constants;
  using net::packets::wvs_context::CharacterHonorGiftType;
  const wz::ItemTemplate* item =
      wz::ItemInfo::Get().GetItem(constants::kHonorLevelCirculatorItemId);
  const int32_t given =
      item != nullptr ? std::min(count, game::item::GetSlotMax(*item)) : 1;
  const ItemDelta gift{.item_id = constants::kHonorLevelCirculatorItemId,
                       .count = given};
  if (user_.inventory().ExchangeItems(std::span(&gift, 1), 0, false)) {
    user_.quests().SetQuestRecord(constants::kUnclaimedCirculatorQuestRecord,
                                  constants::kUnclaimedCirculatorValue);
    user_.socket().SendPacket(net::packets::wvs_context::CharacterHonorGift(
        CharacterHonorGiftType::kUseTabFull, given));
    return;
  }
  user_.socket().SendPacket(net::packets::wvs_context::CharacterHonorGift(
      CharacterHonorGiftType::kReceived, given));
}

namespace {

using game::inventory::InventoryType;

}  // namespace

std::optional<std::string_view>
UserInnerAbility::CheckCharacterPotentialRequest() const {
  if (user_.field() == nullptr || user_.field()->rng() == nullptr) {
    return "not in a field";
  }
  if (user_.dead()) {
    return "dead";
  }
  const std::span<const game::character::CharacterPotentialSkill> lines =
      user_.character_data().records().character_potential_skills;
  if (lines.empty() ||
      lines.size() > game::character::kMaxCharacterPotentialLines) {
    return "no line to reconfigure";
  }
  if (!game::character::GetCharacterPotentialGrade(lines)) {
    return "lines out of key order";
  }
  return std::nullopt;
}

void UserInnerAbility::OnCharacterPotentialItemUse(const int32_t item_id,
                                                   const int32_t position) {
  if (position <= 0 || position > std::numeric_limits<int16_t>::max()) {
    util::LogDebug("[InnerAbility] {} circulator {} refused: position {}",
                   user_.character_id(), item_id, position);
    user_.inventory().ApplyInventoryChange({}, true);
    return;
  }
  UseCirculatorItem(InventoryType::kConsume, static_cast<int16_t>(position),
                    item_id);
}

void UserInnerAbility::OnMiracleCirculatorUse(const int16_t position,
                                              const int32_t item_id) {
  UseCirculatorItem(InventoryType::kCash, position, item_id);
}

void UserInnerAbility::UseCirculatorItem(const InventoryType tab,
                                         const int16_t position,
                                         const int32_t item_id) {
  using game::character::CharacterPotentialGrade;
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug("[InnerAbility] {} circulator {} at {} refused: {}",
                   user_.character_id(), item_id, position, why);
    user_.inventory().ApplyInventoryChange({}, true);
  };
  if (const auto refused = CheckCharacterPotentialRequest()) {
    refuse(*refused);
    return;
  }
  const bool cash = tab == InventoryType::kCash;
  if (cash ? !game::character::IsMiracleCirculatorItem(item_id)
           : !game::character::IsAbilityCirculatorItem(item_id)) {
    refuse("not a circulator of this tab");
    return;
  }
  const std::span<const game::character::CharacterPotentialSkill> lines =
      user_.character_data().records().character_potential_skills;
  const uint8_t grade =
      game::character::GetCharacterPotentialGrade(lines).value_or(0);
  if (!cash && grade >= static_cast<uint8_t>(std::to_underlying(
                            CharacterPotentialGrade::kLegendary))) {
    refuse("legendary, StringPool 10051");
    return;
  }
  if (cash && grade < static_cast<uint8_t>(
                          std::to_underlying(CharacterPotentialGrade::kEpic))) {
    refuse("below epic, StringPool 10052");
    return;
  }
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(tab, position);
  if (slot == nullptr || game::item::Base(*slot).item_id != item_id) {
    refuse("circulator not at the position");
    return;
  }
  const auto change = game::inventory::PlanUse(
      user_.character_data(), tab, position, item_id, 1, util::NowUnixMillis());
  if (!change) {
    refuse("circulator cannot be used");
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, true);
  const game::character::CharacterPotentialLines rolled =
      game::character::RollCharacterPotentialReset(
          lines,
          cash ? game::character::CharacterPotentialReset::kMiracleCirculator
               : game::character::CharacterPotentialReset::kAbilityCirculator,
          false, {}, *user_.field()->rng());
  ApplyCharacterPotentialLines(rolled.view(), true);
  util::LogInfo("[InnerAbility] {} used circulator {}: grade {} -> {}",
                user_.character_id(), item_id, grade,
                game::character::GetCharacterPotentialGrade(
                    user_.character_data().records().character_potential_skills)
                    .value_or(0));
}

void UserInnerAbility::OnCharacterPotentialUiUse(
    const int32_t rank_lock, const std::span<const int32_t> locked_positions) {
  const auto refuse = [&](const std::string_view why) {
    util::LogDebug(
        "[InnerAbility] {} honor reset (rank lock {}, {} locks) "
        "refused: {}",
        user_.character_id(), rank_lock, locked_positions.size(), why);
    user_.socket().SendPacket(
        net::packets::wvs_context::CharacterPotentialSetUnlock());
  };
  if (const auto refused = CheckCharacterPotentialRequest()) {
    refuse(*refused);
    return;
  }
  const std::span<const game::character::CharacterPotentialSkill> lines =
      user_.character_data().records().character_potential_skills;
  const uint8_t grade =
      game::character::GetCharacterPotentialGrade(lines).value_or(0);
  if (rank_lock != 0 && rank_lock != int32_t{grade}) {
    refuse("rank lock is not the current rank");
    return;
  }
  if (!locked_positions.empty() &&
      (rank_lock == 0 || locked_positions.size() >= lines.size())) {
    refuse("too many locks or no rank lock, StringPool 10054 / 10056");
    return;
  }
  for (size_t index = 0; index < locked_positions.size(); ++index) {
    const int32_t pos = locked_positions[index];
    if (!std::ranges::contains(
            lines, pos, [](const auto& line) { return int32_t{line.pos}; }) ||
        std::ranges::contains(locked_positions.first(index), pos)) {
      refuse("a lock is not a line");
      return;
    }
  }
  const int32_t cost = wz::InnerAbilityInfo::Get().GetResetHonorExp(
      rank_lock, static_cast<int32_t>(locked_positions.size()));
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  if (ex.honor_exp < cost) {
    refuse("not enough Honor EXP, StringPool 10055");
    return;
  }
  ex.honor_exp -= cost;
  user_.socket().SendPacket(
      net::packets::wvs_context::CharacterHonorExp(ex.honor_exp));
  const game::character::CharacterPotentialLines rolled =
      game::character::RollCharacterPotentialReset(
          lines, game::character::CharacterPotentialReset::kHonor,
          rank_lock != 0, locked_positions, *user_.field()->rng());
  ApplyCharacterPotentialLines(rolled.view(), true);
  util::LogInfo("[InnerAbility] {} honor reset for {}: grade {} -> {}",
                user_.character_id(), cost, grade,
                game::character::GetCharacterPotentialGrade(
                    user_.character_data().records().character_potential_skills)
                    .value_or(0));
}

bool UserInnerAbility::UnlockCharacterPotentialLine() {
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  const std::span<const game::character::CharacterPotentialSkill> lines =
      user_.character_data().records().character_potential_skills;
  if (rng == nullptr ||
      (!lines.empty() && !game::character::GetCharacterPotentialGrade(lines))) {
    return false;
  }
  const std::optional<game::character::CharacterPotentialSkill> line =
      game::character::RollNewCharacterPotentialLine(lines, *rng);
  if (!line) {
    return false;
  }
  ApplyCharacterPotentialLines(std::span(&*line, 1), false);
  util::LogInfo("[InnerAbility] {} unlocked line {}: {} level {} grade {}",
                user_.character_id(), line->pos, line->skill_id,
                line->skill_level, line->grade);
  return true;
}

bool UserInnerAbility::SetCharacterPotentialLine(
    const game::character::CharacterPotentialSkill& line) {
  const std::span<const game::character::CharacterPotentialSkill> lines =
      user_.character_data().records().character_potential_skills;
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(line.skill_id);
  const bool pooled = game::constants::GetInnerAbilityIndex(line.skill_id) >= 0;
  if (line.pos < game::character::kFirstCharacterPotentialPos ||
      line.pos > std::min(lines.size() + 1,
                          game::character::kMaxCharacterPotentialLines) ||
      skill == nullptr || !pooled || line.skill_level < 1 ||
      line.skill_level > skill->max_level() ||
      line.grade > static_cast<uint8_t>(std::to_underlying(
                       game::character::CharacterPotentialGrade::kLegendary))) {
    return false;
  }
  ApplyCharacterPotentialLines(std::span(&line, 1), false);
  return true;
}

void UserInnerAbility::ClearCharacterPotentialLines() {
  user_.mutable_character_data()
      .mutable_records()
      .character_potential_skills.clear();
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::CharacterPotentialResetAll());
  user_.stat().ValidateStat();
}

void UserInnerAbility::ApplyCharacterPotentialLines(
    const std::span<const game::character::CharacterPotentialSkill> lines,
    const bool excl_unlock) {
  std::vector<game::character::CharacterPotentialSkill>& records =
      user_.mutable_character_data()
          .mutable_records()
          .character_potential_skills;
  for (size_t index = 0; index < lines.size(); ++index) {
    const game::character::CharacterPotentialSkill& line = lines[index];
    const auto found = std::ranges::find(
        records, line.pos, &game::character::CharacterPotentialSkill::pos);
    if (found != records.end()) {
      *found = line;
    } else {
      records.insert(std::ranges::upper_bound(
                         records, line.pos, {},
                         &game::character::CharacterPotentialSkill::pos),
                     line);
    }
    user_.socket().SendPacket(net::packets::wvs_context::CharacterPotentialSet(
        line, excl_unlock, index + 1 == lines.size()));
  }
  user_.MarkDirty();
  user_.stat().ValidateStat();
}

UserInnerAbility::UserInnerAbility(User& user) : user_(user) {}

}  // namespace lonems::user
