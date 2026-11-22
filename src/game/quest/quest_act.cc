#include "game/quest/quest_act.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/constants/character/level_constants.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_use.h"
#include "game/job/job.h"
#include "server/server_settings.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/quest_info.h"
#include "wz/wz_package.h"

namespace lonems::game::quest {

namespace {

// get_job_bitflag 0xBE4330 jobs with their own bit
struct JobBit {
  int32_t job = 0;
  int64_t bit = 0;
};
constexpr auto kJobBits = std::to_array<JobBit>({
    {.job = 2001, .bit = 0x20000},
    {.job = 2002, .bit = 0x40000},
    {.job = 2003, .bit = 0x80000},
    {.job = 2004, .bit = 0x100000},
    {.job = 2005, .bit = 0x4000000},
    {.job = 5000, .bit = 0x100},
});
// get_job_bitflag 0xBE4330 jobs no reward item is filtered for
constexpr auto kJobsWithoutBit =
    std::to_array<int32_t>({3001, 3002, 6000, 6001, 4001, 4002});
// get_job_bitflag 0xBE4330: Angelic Buster (65xx) has bit 0x10000
constexpr int32_t kAngelicBusterBranch = 65;
constexpr int64_t kAngelicBusterBit = 0x10000;
// get_job_bitflag 0xBE4330 counts Luminous (27xx) as the magician branch 2
constexpr int32_t kLuminousBranch = 27;
constexpr int32_t kMagicianBranch = 2;
// CQuest::LoadReward 0xBE5A90: a GM job (x9xx, not 36xx) takes every item
constexpr int32_t kGmBranchInRace = 9;
constexpr int32_t kXenonBranch = 36;
constexpr int32_t kJobBitCount = 64;
// CQuest::LoadReward 0xBE5A90: "gender" defaults to 2, both
constexpr int32_t kBothGenders = 2;
// CQuest::LoadReward 0xBE5A90: prop -1 items are the player's choice
constexpr int32_t kSelectableProp = -1;
// A forfeit only removes items, so it takes no item serial numbers
constexpr size_t kResignItemSns = 0;
constexpr int32_t kLowDwordBits = 32;
constexpr int64_t kLowDwordMask = 0xFFFFFFFF;

constexpr auto kSupportedActKeys = std::to_array<std::string_view>({
    "exp",           "money",      "pop",         "item",
    "skill",         "sp",         "nextQuest",   "npc",
    "npcAct",        "order",      "quest",       "setEx",
    "info",          "infoNumber", "charismaEXP", "insightEXP",
    "willEXP",       "craftEXP",   "senseEXP",    "charmEXP",
    "transferField", "portalName", "buffItemID",
});

// Act.img dateExpire is YYYYMMDDHH (UTC), sometimes with minutes
std::optional<int64_t> ParseDateExpire(const std::string_view text) {
  constexpr size_t kHourDigits = 10;
  constexpr size_t kMinuteDigits = 12;
  constexpr int64_t kFieldScale = 100;
  const std::optional<int64_t> parsed = util::ParseInt64(text);
  if (!parsed || (text.size() != kHourDigits && text.size() != kMinuteDigits)) {
    return std::nullopt;
  }
  int64_t value = *parsed;
  int64_t minute = 0;
  if (text.size() == kMinuteDigits) {
    minute = value % kFieldScale;
    value /= kFieldScale;
  }
  const int64_t hour = value % kFieldScale;
  value /= kFieldScale;
  const int64_t day = value % kFieldScale;
  value /= kFieldScale;
  const int64_t month = value % kFieldScale;
  const int64_t year = value / kFieldScale;
  const std::chrono::year_month_day date{
      std::chrono::year(static_cast<int32_t>(year)),
      std::chrono::month(static_cast<uint32_t>(month)),
      std::chrono::day(static_cast<uint32_t>(day))};
  if (!date.ok()) {
    return std::nullopt;
  }
  const auto time = std::chrono::sys_days(date) + std::chrono::hours(hour) +
                    std::chrono::minutes(minute);
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             time.time_since_epoch())
      .count();
}

int64_t ItemExpiry(const wz::QuestActItem& item, const int64_t now) {
  if (item.period > 0) {
    return now + (static_cast<int64_t>(item.period) * util::kMillisPerMinute);
  }
  if (!item.date_expire.empty()) {
    return ParseDateExpire(item.date_expire).value_or(0);
  }
  return 0;
}

bool JobListed(const std::span<const int32_t> jobs, const int32_t job) {
  return jobs.empty() || std::ranges::contains(jobs, job);
}

QuestActError FromInventoryError(const inventory::InventoryError error) {
  switch (error) {
    case inventory::InventoryError::kInventoryFull:
      return QuestActError::kInventoryFull;
    case inventory::InventoryError::kOnlyItem:
      return QuestActError::kOnlyItem;
    default:
      return QuestActError::kUnknown;
  }
}

// Which positive prop > 0 item the roll lands on, or nullopt for none
std::optional<size_t> PickRandomItem(const PlanActInput& input,
                                     const int32_t job, const uint8_t gender) {
  int64_t total = 0;
  for (const wz::QuestActItem& item : input.act.items) {
    if (item.prop > 0 && item.count > 0 &&
        IsActItemForCharacter(item, job, gender)) {
      total += item.prop;
    }
  }
  if (total == 0) {
    return std::nullopt;
  }
  int64_t roll = input.random % total;
  for (size_t index = 0; index < input.act.items.size(); ++index) {
    const wz::QuestActItem& item = input.act.items[index];
    if (item.prop <= 0 || item.count <= 0 ||
        !IsActItemForCharacter(item, job, gender)) {
      continue;
    }
    if (roll < item.prop) {
      return index;
    }
    roll -= item.prop;
  }
  return std::nullopt;
}

// The selection counts the prop -1 items the character may pick, in order
std::optional<size_t> SelectedItem(const PlanActInput& input, const int32_t job,
                                   const uint8_t gender) {
  int32_t seen = 0;
  for (size_t index = 0; index < input.act.items.size(); ++index) {
    const wz::QuestActItem& item = input.act.items[index];
    if (item.prop != kSelectableProp || item.count <= 0 ||
        !IsActItemForCharacter(item, job, gender)) {
      continue;
    }
    if (seen++ == input.selection) {
      return index;
    }
  }
  return std::nullopt;
}

bool HasSelectableItem(const wz::QuestAct& act, const int32_t job,
                       const uint8_t gender) {
  return std::ranges::any_of(act.items, [&](const wz::QuestActItem& item) {
    return item.prop == kSelectableProp && item.count > 0 &&
           IsActItemForCharacter(item, job, gender);
  });
}

// buffItemID gives the item's timed spec buff whole, as a CP 160 use would
bool IsBuffItemApplicable(const int32_t item_id) {
  const wz::ItemTemplate* buff_item = wz::ItemInfo::Get().GetItem(item_id);
  if (buff_item == nullptr) {
    return false;
  }
  const item::StatChangeEffect effect = item::GetStatChangeEffect(*buff_item);
  return !effect.RefusedWhole() && effect.buff.duration_ms > 0 &&
         !effect.buff.empty();
}

}  // namespace

int64_t GetJobBitflag(const int32_t job) {
  for (const JobBit& entry : kJobBits) {
    if (entry.job == job) {
      return entry.bit;
    }
  }
  if (job / job::kJobBranchDivisor == kAngelicBusterBranch) {
    return kAngelicBusterBit;
  }
  if (std::ranges::contains(kJobsWithoutBit, job) || job::IsZeroJob(job) ||
      job::IsBeastTamerJob(job)) {
    return 0;
  }
  int32_t branch = job / job::kJobBranchDivisor;
  if (branch == kLuminousBranch) {
    branch = kMagicianBranch;
  }
  return branch >= 0 && branch < kJobBitCount ? int64_t{1} << branch : 0;
}

bool IsActItemForCharacter(const wz::QuestActItem& item, const int32_t job,
                           const uint8_t gender) {
  if (item.has_gender && item.gender != kBothGenders &&
      std::cmp_not_equal(item.gender, gender)) {
    return false;
  }
  if (item.job == 0 && item.job_ex == 0) {
    return true;
  }
  if (job % job::kJobRaceDivisor / job::kJobBranchDivisor == kGmBranchInRace &&
      job / job::kJobBranchDivisor != kXenonBranch) {
    return true;
  }
  const int64_t bit = GetJobBitflag(job);
  return ((bit & kLowDwordMask & item.job) |
          ((bit >> kLowDwordBits) & kLowDwordMask & item.job_ex)) != 0;
}

std::span<const std::string_view> SupportedActKeys() {
  return kSupportedActKeys;
}

bool IsActSupported(const wz::QuestAct& act) {
  bool supported = true;
  for (const wz::WzProperty child : act.property) {
    supported =
        supported && std::ranges::contains(kSupportedActKeys, child.name());
  }
  return supported;
}

std::expected<QuestActPlan, QuestActError> PlanAct(const PlanActInput& input) {
  const wz::QuestAct& act = input.act;
  if (!input.skip_unsupported_keys && !IsActSupported(act)) {
    return std::unexpected(QuestActError::kUnsupported);
  }
  const auto& stat = input.character.character_stat();
  const int32_t job = stat.job;
  const uint8_t gender = stat.gender;
  QuestActPlan plan;
  plan.exp =
      static_cast<int64_t>(act.exp()) * server::GetServerSettings().exp_rate +
      input.supplement.exp;
  plan.money = act.money() > 0 ? static_cast<int64_t>(act.money()) *
                                     server::GetServerSettings().meso_rate
                               : act.money();
  plan.pop = act.pop();
  plan.buff_item_id = act.buff_item_id();
  if (plan.buff_item_id != 0 && !IsBuffItemApplicable(plan.buff_item_id)) {
    return std::unexpected(QuestActError::kUnsupported);
  }
  if (plan.money < 0 && stat.money < -plan.money) {
    return std::unexpected(QuestActError::kMeso);
  }
  if (plan.money > 0 && stat.money > constants::kMaxMoney - plan.money) {
    return std::unexpected(QuestActError::kOverflowMeso);
  }
  plan.trait_exp = {act.charisma_exp(), act.insight_exp(), act.will_exp(),
                    act.craft_exp(),    act.sense_exp(),   act.charm_exp()};
  for (const wz::QuestActSp& sp : act.sp) {
    if (JobListed(sp.jobs, job)) {
      plan.sp += sp.sp_value;
    }
  }
  for (const wz::QuestActSkill& skill : act.skills) {
    if (!JobListed(skill.jobs, job)) {
      continue;
    }
    if (plan.skill_count == plan.skills.size()) {
      return std::unexpected(QuestActError::kUnsupported);
    }
    const character::SkillRecord* current =
        input.character.GetSkillRecord(skill.id);
    character::SkillRecord record{.skill_id = skill.id};
    if (current != nullptr) {
      record = *current;
    }
    if (skill.only_master_level == 0) {
      record.level = std::max(skill.skill_level, 0);
    }
    record.master_level = std::max(record.master_level, skill.master_level);
    plan.skills[plan.skill_count++] = record;
  }

  const std::optional<size_t> random_item = PickRandomItem(input, job, gender);
  const std::optional<size_t> selected_item = SelectedItem(input, job, gender);
  if (!selected_item && HasSelectableItem(act, job, gender)) {
    return std::unexpected(QuestActError::kUnknown);
  }
  inventory::PlanBuilder builder(input.character);
  if (input.supplement.hand_in_demand_items) {
    for (const wz::QuestItemDemand& item :
         input.quest.complete_demand().items) {
      if (item.count <= 0 || plan.item_delta_count == plan.item_deltas.size()) {
        return std::unexpected(QuestActError::kUnsupported);
      }
      builder.Remove(item.id, item.count);
      plan.item_deltas[plan.item_delta_count++] = {.item_id = item.id,
                                                   .count = -item.count};
    }
  }
  for (size_t index = 0; index < act.items.size(); ++index) {
    const wz::QuestActItem& item = act.items[index];
    if (item.count == 0 || !IsActItemForCharacter(item, job, gender)) {
      continue;
    }
    if (item.count > 0) {
      if ((item.prop > 0 && random_item != index) ||
          (item.prop == kSelectableProp && selected_item != index)) {
        continue;
      }
      builder.Add(item.id, item.count, ItemExpiry(item, input.now));
    } else {
      builder.Remove(item.id, -item.count);
    }
    if (plan.item_delta_count < plan.item_deltas.size()) {
      plan.item_deltas[plan.item_delta_count++] = {.item_id = item.id,
                                                   .count = item.count};
    }
  }
  auto change = builder.Finish(input.sns_available);
  if (!change) {
    return std::unexpected(FromInventoryError(change.error()));
  }
  plan.inventory = *change;

  plan.set_ex = act.set_ex;
  plan.quests = act.quests;
  if (act.property["info"].valid()) {
    plan.has_info = true;
    plan.info = act.info();
    const int32_t target =
        act.info_number() != 0 ? act.info_number() : input.quest.quest_id();
    plan.info_quest = static_cast<uint16_t>(target);
  }
  const int32_t next = act.next_quest();
  plan.next_quest = next > 0 && std::cmp_less_equal(
                                    next, std::numeric_limits<uint16_t>::max())
                        ? static_cast<uint16_t>(next)
                        : 0;
  plan.transfer_field = act.transfer_field();
  plan.portal_name = act.portal_name();
  return plan;
}

std::expected<inventory::InventoryChange, QuestActError> PlanResign(
    const wz::QuestTemplate& quest, const character::CharacterData& character) {
  const wz::QuestAct& act = quest.start_act();
  if (act.exp() > 0 || act.money() > 0 || act.pop() > 0 || !act.sp.empty() ||
      act.charisma_exp() > 0 || act.insight_exp() > 0 || act.will_exp() > 0 ||
      act.craft_exp() > 0 || act.sense_exp() > 0 || act.charm_exp() > 0) {
    return std::unexpected(QuestActError::kUnknown);
  }
  const auto& stat = character.character_stat();
  inventory::PlanBuilder builder(character);
  std::array<QuestActItemDelta, inventory::kMaxPlanRequests> taken{};
  size_t taken_count = 0;
  for (const wz::QuestActItem& item : act.items) {
    if (item.count <= 0 ||
        !IsActItemForCharacter(item, stat.job, stat.gender)) {
      continue;
    }
    int32_t held = inventory::GetSlotItemCount(character, item.id);
    for (const QuestActItemDelta& delta : std::span(taken).first(taken_count)) {
      if (delta.item_id == item.id) {
        held -= delta.count;
      }
    }
    const int32_t count = std::min(held, item.count);
    const bool always_given = item.prop <= 0 && item.prop != kSelectableProp;
    if (always_given && count < item.count) {
      return std::unexpected(QuestActError::kUnknown);
    }
    if (count <= 0) {
      continue;
    }
    if (taken_count == taken.size()) {
      return std::unexpected(QuestActError::kUnknown);
    }
    taken[taken_count++] = {.item_id = item.id, .count = count};
    builder.Remove(item.id, count);
  }
  auto change = builder.Finish(kResignItemSns);
  if (!change) {
    return std::unexpected(FromInventoryError(change.error()));
  }
  return *change;
}

uint32_t QuestRandom() {
  thread_local std::mt19937 generator{std::random_device{}()};
  return static_cast<uint32_t>(generator());
}

}  // namespace lonems::game::quest
