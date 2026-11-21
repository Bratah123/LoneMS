#include "game/item/reset_item.h"

#include <bit>
#include <cstdint>
#include <expected>
#include <limits>
#include <string_view>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/constants/character/level_constants.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "wz/skill_info.h"

namespace lonems::game::item {

namespace {

namespace cs = character::cs;
using character::CharacterData;
using character::CharacterStat;
using character::SkillRecord;

// get_cashslot_item_type 0x55A1D0 case 505: id % 5050000 picks the type
constexpr int32_t kResetCashItemBase = 5'050'000;
constexpr int32_t kResetCashItemRange = 10'000;
// get_cashslot_item_type 0x55A1D0 505 type 79, not a reset
constexpr int32_t kResetCashItemType79 = 5'050'015;
// get_cashslot_item_type 0x55A1D0 505: id % 5050000 == 100 is type 110
constexpr int32_t kAbilityResetCashOffset = 100;
// get_cashslot_item_type 0x55A1D0 505: id % 5050000 of 1000 or 1001, type 78
constexpr int32_t kSkillResetCashFirstOffset = 1000;
constexpr int32_t kSkillResetCashLastOffset = 1001;
// get_cashslot_item_type 0x55A1D0 505: (id % 10 != 0) + 23, types 23 and 24
constexpr int32_t kSkillChangeDigitModulo = 10;
// SendSkillResetItemUseRequest 0x1685640: id / 1000 == 2500
constexpr int32_t kSkillResetConsumePrefix = 2500;
// SendAbilityResetItemUseRequest 0x16859B0: id / 1000 == 2501
constexpr int32_t kAbilityResetConsumePrefix = 2501;
constexpr int32_t kResetConsumePrefixDivisor = 1000;
// SendAbilityChangeItemUseRequest 0x16A4850 Consume id
constexpr int32_t kAbilityChangeConsumeItem = 2'502'000;
// SendSkillResetItemUseRequest 0x1685640 skips the 8000, 8001, 9500 roots
constexpr int32_t kSkillResetSkippedRoot8000 = 8000;
constexpr int32_t kSkillResetSkippedRoot8001 = 8001;
constexpr int32_t kSkillResetSkippedRoot9500 = 9500;
// 0x16B4700 case 24: Evan's items start at tier 4, two stages each
constexpr int32_t kEvanSkillChangeFirstTier = 4;
constexpr int32_t kEvanStagesPerSkillChangeTier = 2;

constexpr uint64_t kAbilityChangeFlags =
    cs::kStr | cs::kDex | cs::kInt | cs::kLuk | cs::kMhp | cs::kMmp;

// The offset of a 505 cash reset id, or -1 outside 5050000 to 5059999
int32_t ResetCashOffset(const int32_t item_id) {
  const int32_t offset = item_id - kResetCashItemBase;
  return offset >= 0 && offset < kResetCashItemRange ? offset : -1;
}

int16_t* ResetItemBasicStat(CharacterStat& stat, const uint64_t flag) {
  switch (flag) {
    case cs::kStr:
      return &stat.str;
    case cs::kDex:
      return &stat.dex;
    case cs::kInt:
      return &stat.int_;
    case cs::kLuk:
      return &stat.luk;
    default:
      return nullptr;
  }
}

// SendSkillResetItemUseRequest 0x1685640: the skills its count adds up
bool IsSkillResetCounted(const CharacterStat& stat, const SkillRecord& record,
                         const wz::SkillEntry& skill) {
  const int32_t root = skill::GetSkillRoot(record.skill_id);
  return record.level > 0 && !job::IsBeginnerJob(root) &&
         root != kSkillResetSkippedRoot8000 &&
         root != kSkillResetSkippedRoot8001 &&
         (record.skill_id <= 0 || root != kSkillResetSkippedRoot9500) &&
         skill::IsSkillRecordMeanSkillLevel(record.skill_id) &&
         skill.hyper() <= 0 && !skill.invisible() &&
         skill::IsSkillVisible(stat.job, stat.sub_job, record.skill_id) &&
         skill::CheckSkillRoot(stat.job, record.skill_id);
}

// 0x16B4700 case 24 tier: Evan's covers two stages, Zero has its own dialog
bool IsSkillChangeTier(const CharacterStat& stat, const int32_t item_id,
                       const int32_t root) {
  const int32_t tier = item_id % kSkillChangeDigitModulo - 1;
  const int32_t job_level = job::GetJobLevel(stat.job);
  const int32_t root_level = job::GetJobLevel(root);
  if (job::IsEvanJob(stat.job)) {
    const int32_t evan_tier = tier - kEvanSkillChangeFirstTier;
    const int32_t first = kEvanStagesPerSkillChangeTier * evan_tier + 1;
    return evan_tier >= 0 && job_level >= first && root_level >= first &&
           root_level < first + kEvanStagesPerSkillChangeTier;
  }
  return tier >= 0 && job_level >= tier + 1 && root_level == tier + 1;
}

// A lower from_skill must still meet every learned skill's req and reqAmount
bool KeepsSkillRequirements(const CharacterData& character,
                            const SkillRecord& lowered) {
  for (const SkillRecord& record : character.skill_records()) {
    if (record.level <= 0 || record.skill_id == lowered.skill_id) {
      continue;
    }
    const wz::SkillEntry* skill =
        wz::SkillInfo::Get().GetSkill(record.skill_id);
    if (skill == nullptr) {
      continue;
    }
    for (const wz::SkillRequirement& requirement : skill->requirements()) {
      if (requirement.skill_id == lowered.skill_id &&
          lowered.level < requirement.level) {
        return false;
      }
    }
    if (const int32_t req_amount = skill->req_user_level().req_amount;
        req_amount > 0 && skill::ReqAmountSum(character, *skill) < req_amount) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool IsSkillResetItem(const int32_t item_id) {
  const int32_t offset = ResetCashOffset(item_id);
  return item_id / kResetConsumePrefixDivisor == kSkillResetConsumePrefix ||
         (offset >= kSkillResetCashFirstOffset &&
          offset <= kSkillResetCashLastOffset);
}

bool IsAbilityResetItem(const int32_t item_id) {
  return item_id / kResetConsumePrefixDivisor == kAbilityResetConsumePrefix ||
         ResetCashOffset(item_id) == kAbilityResetCashOffset;
}

bool IsAbilityChangeItem(const int32_t item_id) {
  const int32_t offset = ResetCashOffset(item_id);
  return item_id == kAbilityChangeConsumeItem ||
         (offset >= 0 && item_id != kResetCashItemType79 &&
          offset != kAbilityResetCashOffset && !IsSkillResetItem(item_id) &&
          item_id % kSkillChangeDigitModulo == 0);
}

bool IsSkillChangeItem(const int32_t item_id) {
  const int32_t offset = ResetCashOffset(item_id);
  return offset >= 0 && item_id != kResetCashItemType79 &&
         offset != kAbilityResetCashOffset && !IsSkillResetItem(item_id) &&
         item_id % kSkillChangeDigitModulo != 0;
}

std::expected<SkillResetPlan, std::string_view> PlanSkillReset(
    const CharacterData& character) {
  SkillResetPlan plan{.stat = character.character_stat(), .records = {}};
  for (const SkillRecord& record : character.skill_records()) {
    const wz::SkillEntry* skill =
        wz::SkillInfo::Get().GetSkill(record.skill_id);
    if (skill == nullptr || !IsSkillResetCounted(plan.stat, record, *skill)) {
      continue;
    }
    if (!character::IncSp(plan.stat,
                          skill::GetSkillSpBook(plan.stat.job, *skill),
                          record.level)) {
      return std::unexpected("the refund does not fit the SP book");
    }
    plan.refunded += record.level;
    SkillRecord reset = record;
    reset.level = 0;
    plan.records.push_back(reset);
  }
  if (plan.records.empty()) {
    return std::unexpected("no skill to reset");
  }
  return plan;
}

std::expected<AbilityResetPlan, std::string_view> PlanAbilityReset(
    const CharacterStat& stat) {
  if (stat.level <= constants::kAbilityResetRefusedBeginnerLevel &&
      job::IsBeginnerJob(stat.job)) {
    return std::unexpected("a beginner at level 10 or below");
  }
  AbilityResetPlan plan{.stat = stat};
  for (const uint64_t flag : {cs::kStr, cs::kDex, cs::kInt, cs::kLuk}) {
    int16_t* value = ResetItemBasicStat(plan.stat, flag);
    if (*value > constants::kMinBasicStat) {
      plan.refunded += *value - constants::kMinBasicStat;
      *value = static_cast<int16_t>(constants::kMinBasicStat);
      plan.flags |= flag;
    }
  }
  if (job::IsDAvengerJob(stat.job)) {
    const int32_t min_hp = character::GetMinHp(stat.job, stat.level);
    const int32_t per_ap = character::GetLevelUpMinHp(stat.job);
    if (per_ap > 0 && stat.max_hp > min_hp) {
      const int32_t moved = (stat.max_hp - min_hp) / per_ap;
      plan.refunded += moved;
      plan.stat.max_hp -= moved * per_ap;
      plan.flags |= moved > 0 ? cs::kMhp : 0;
    }
  }
  if (plan.refunded < 1 || plan.refunded > constants::kMaxAbilityResetRefund ||
      int32_t{stat.ap} + plan.refunded > std::numeric_limits<int16_t>::max()) {
    return std::unexpected("no AP to refund or too much");
  }
  plan.stat.ap = static_cast<int16_t>(stat.ap + plan.refunded);
  plan.flags |= cs::kAp;
  return plan;
}

std::expected<AbilityChangePlan, std::string_view> PlanAbilityChange(
    const CharacterStat& stat, const uint64_t to, const uint64_t from) {
  if (std::popcount(to) != 1 || std::popcount(from) != 1 || to == from ||
      (to & kAbilityChangeFlags) == 0 || (from & kAbilityChangeFlags) == 0) {
    return std::unexpected("not two different stats");
  }
  AbilityChangePlan plan{.stat = stat, .flags = to | from};
  CharacterStat& next = plan.stat;
  const bool no_mana = character::IsNoManaJob(stat.job);
  if (int16_t* value = ResetItemBasicStat(next, from); value != nullptr) {
    if (*value <= constants::kMinBasicStat) {
      return std::unexpected("the stat to lower is at its minimum");
    }
    *value = static_cast<int16_t>(*value - 1);
  } else if (from == cs::kMhp) {
    const int32_t min_hp = character::GetMinHp(stat.job, stat.level);
    next.max_hp -= character::GetApMaxHpGain(stat.job);
    if (min_hp <= 0 || next.max_hp < min_hp) {
      return std::unexpected("Max HP has no floor or would fall under it");
    }
  } else {
    const int32_t min_mp = character::GetMinMp(stat.job, stat.level);
    next.max_mp -= constants::kApMaxHpMpGain;
    if (no_mana || min_mp <= 0 || next.max_mp < min_mp) {
      return std::unexpected("Max MP has no floor or would fall under it");
    }
  }
  if (int16_t* value = ResetItemBasicStat(next, to); value != nullptr) {
    if (*value >= constants::kMaxBasicStat) {
      return std::unexpected("the stat to raise is at its maximum");
    }
    *value = static_cast<int16_t>(*value + 1);
    return plan;
  }
  if (!character::CanIncMhpOrMmp(stat.job, stat.level)) {
    return std::unexpected("Max HP and MP take AP only from level 20");
  }
  if (to == cs::kMhp) {
    next.max_hp += character::GetApMaxHpGain(stat.job);
    if (next.max_hp > constants::kMaxHpMp) {
      return std::unexpected("Max HP at its maximum");
    }
    return plan;
  }
  next.max_mp += constants::kApMaxHpMpGain;
  if (no_mana || next.max_mp > constants::kMaxHpMp) {
    return std::unexpected("Max MP cannot be raised");
  }
  return plan;
}

std::expected<SkillChangePlan, std::string_view> PlanSkillChange(
    const CharacterData& character, const int32_t item_id,
    const int32_t to_skill, const int32_t from_skill) {
  const CharacterStat& stat = character.character_stat();
  if (job::IsZeroJob(stat.job)) {
    return std::unexpected("Zero's two SP books are not handled");
  }
  const SkillRecord* from_record = character.GetSkillRecord(from_skill);
  const wz::SkillEntry* from_entry = wz::SkillInfo::Get().GetSkill(from_skill);
  if (to_skill == from_skill || from_record == nullptr ||
      from_entry == nullptr ||
      !IsSkillResetCounted(stat, *from_record, *from_entry) ||
      !IsSkillChangeTier(stat, item_id, skill::GetSkillRoot(from_skill)) ||
      !IsSkillChangeTier(stat, item_id, skill::GetSkillRoot(to_skill))) {
    return std::unexpected("the skill to lower is not in the item's tier");
  }
  const wz::SkillEntry* to_entry = wz::SkillInfo::Get().GetSkill(to_skill);
  if (to_entry == nullptr) {
    return std::unexpected("unknown skill to raise");
  }
  CharacterData after = character;
  SkillRecord lowered = *from_record;
  lowered.level -= 1;
  after.SetSkillRecord(lowered);
  const uint8_t book = skill::GetSkillSpBook(stat.job, *from_entry);
  CharacterStat& after_stat = after.mutable_character_stat();
  if (!character::IncSp(after_stat, book, 1)) {
    return std::unexpected("the SP book has no room");
  }
  const std::expected<skill::SkillUpPlan, skill::SkillUpError> raised =
      skill::PlanSkillUp(after, *to_entry, 1);
  if (!raised || raised->novice || raised->sp_book != book ||
      raised->sp_cost != 1) {
    return std::unexpected("the skill to raise cannot take the point");
  }
  after.SetSkillRecord(raised->record);
  if (!KeepsSkillRequirements(after, lowered)) {
    return std::unexpected("another skill needs the lowered levels");
  }
  return SkillChangePlan{.records = {lowered, raised->record}};
}

}  // namespace lonems::game::item
