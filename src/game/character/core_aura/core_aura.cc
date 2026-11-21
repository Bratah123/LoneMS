#include "game/character/core_aura/core_aura.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/character/core_aura_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"

namespace lonems::game::character {

namespace {

constexpr int64_t kCoreAuraPeriodMillis =
    std::chrono::duration_cast<std::chrono::milliseconds>(
        constants::kCoreAuraPeriod)
        .count();

[[nodiscard]] int32_t GetRollFloorPermille(const int32_t grade) {
  int32_t floor = 0;
  for (const constants::CoreAuraRollFloor& row :
       constants::kCoreAuraRollFloors) {
    if (row.grade <= grade) {
      floor = row.floor_permille;
    }
  }
  return floor;
}

// The known members only: the unknown ones are kept as stored
[[nodiscard]] CoreAura ClearCoreAura(const CoreAura& aura) {
  CoreAura cleared = aura;
  cleared.level = 0;
  cleared.pad = 0;
  cleared.dex = 0;
  cleared.luk = 0;
  cleared.mad = 0;
  cleared.int_ = 0;
  cleared.str = 0;
  cleared.stat_max = 0;
  cleared.date_expire = 0;
  cleared.expire_extended = constants::kCoreAuraNotExtended;
  return cleared;
}

[[nodiscard]] bool IsClearCoreAura(const CoreAura& aura) {
  return aura.level == 0 && aura.pad == 0 && aura.dex == 0 && aura.luk == 0 &&
         aura.mad == 0 && aura.int_ == 0 && aura.str == 0 && aura.stat_max == 0;
}

// The dust's texts: up or down for grades 1 and 2, up only from grade 4
[[nodiscard]] int32_t MoveCoreAuraRank(const int32_t rank,
                                       const int32_t level_rank,
                                       const CoreAuraDust& dust,
                                       util::Rng& rng) {
  if (dust.grade >= constants::kCoreAuraMaxStatGrade ||
      dust.level_variation <= 0 ||
      rng.NextInt(0, util::kPercent32 - 1) >=
          constants::kCoreAuraRankMoveChance) {
    return rank;
  }
  const int32_t steps = rng.NextInt(1, dust.level_variation);
  const bool up = dust.grade >= constants::kCoreAuraRaiseOnlyGrade ||
                  rng.NextInt(0, 1) == 1;
  return std::clamp(up ? rank + steps : rank - steps, level_rank,
                    constants::kCoreAuraMaxRank);
}

}  // namespace

int32_t GetCoreAuraLevelRank(const int32_t level) {
  if (level < constants::kCoreAuraFirstLevel) {
    return 0;
  }
  return std::min((level - constants::kCoreAuraRankLevelBase) /
                      constants::kCoreAuraRankLevelStep,
                  constants::kCoreAuraMaxLevelRank);
}

int32_t GetCoreAuraStatCap(const int32_t rank) {
  return rank <= 0 ? 0
                   : constants::kCoreAuraStatCapBase +
                         constants::kCoreAuraStatCapPerRank * rank;
}

bool HasCoreAuraSkill(const CharacterData& character) {
  const int32_t job = character.character_stat().job;
  return job::IsJobLine(job, job::Job::kJett2) ||
         job == job::JobId(job::Job::kJett) ||
         stat::GetLearnedSkill(
             character, skill::SkillIdValue(skill::SkillId::kCommonCoreAura))
             .learned();
}

bool IsJettFullCoreWorn(const CharacterData& character) {
  const inventory::InventoryItem* worn =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(
              -std::to_underlying(item::BodyPart::kShield)));
  return worn != nullptr &&
         item::Base(worn->item).item_id == constants::kJettFullCoreItemId;
}

std::string_view CoreAuraErrorName(const CoreAuraError error) {
  switch (error) {
    case CoreAuraError::kNoAura:
      return "no Core Aura";
    case CoreAuraError::kLocked:
      return "already locked by an extendLimit solidifier";
  }
  return "unknown";
}

CoreAura RollCoreAura(const CoreAura& aura, const int32_t rank,
                      const int32_t grade, const int64_t now_millis,
                      util::Rng& rng) {
  CoreAura rolled = aura;
  rolled.level = rank;
  rolled.stat_max = GetCoreAuraStatCap(rank);
  const int32_t floor = grade >= constants::kCoreAuraMaxStatGrade
                            ? rolled.stat_max
                            : rolled.stat_max * GetRollFloorPermille(grade) /
                                  constants::kCoreAuraPermille;
  for (int32_t* stat : {&rolled.pad, &rolled.dex, &rolled.luk, &rolled.mad,
                        &rolled.int_, &rolled.str}) {
    *stat = rng.NextInt(floor, rolled.stat_max);
  }
  rolled.date_expire = now_millis + kCoreAuraPeriodMillis;
  rolled.expire_extended = constants::kCoreAuraNotExtended;
  rolled.show_remain_time = constants::kCoreAuraShowRemainTime;
  return rolled;
}

std::optional<CoreAura> PlanCoreAuraRefresh(const CoreAura& aura,
                                            const int32_t level,
                                            const bool holder,
                                            const int64_t now_millis,
                                            util::Rng& rng) {
  const int32_t level_rank = holder ? GetCoreAuraLevelRank(level) : 0;
  if (level_rank == 0) {
    if (IsClearCoreAura(aura)) {
      return std::nullopt;
    }
    return ClearCoreAura(aura);
  }
  if (aura.level < level_rank) {
    return RollCoreAura(aura, level_rank, constants::kCoreAuraRefreshGrade,
                        now_millis, rng);
  }
  if (aura.date_expire <= now_millis) {
    return RollCoreAura(aura, aura.level, constants::kCoreAuraRefreshGrade,
                        now_millis, rng);
  }
  return std::nullopt;
}

std::expected<CoreAura, CoreAuraError> PlanCoreAuraReconfigure(
    const CoreAura& aura, const int32_t level, const bool full_core,
    const CoreAuraDust& dust, const int64_t now_millis, util::Rng& rng) {
  const int32_t level_rank = GetCoreAuraLevelRank(level);
  if (aura.level <= 0 || level_rank <= 0) {
    return std::unexpected(CoreAuraError::kNoAura);
  }
  int32_t rank = std::max(aura.level, level_rank);
  if (level >= constants::kCoreAuraRankMoveLevel && full_core) {
    rank = MoveCoreAuraRank(rank, level_rank, dust, rng);
  }
  return RollCoreAura(aura, rank, std::max(dust.grade, 1), now_millis, rng);
}

std::expected<CoreAura, CoreAuraError> PlanCoreAuraSolidify(
    const CoreAura& aura, const CoreAuraSolidifier& solidifier,
    const int64_t now_millis) {
  if (aura.level <= 0) {
    return std::unexpected(CoreAuraError::kNoAura);
  }
  if (solidifier.extend_limit &&
      aura.expire_extended == constants::kCoreAuraExtended) {
    return std::unexpected(CoreAuraError::kLocked);
  }
  CoreAura locked = aura;
  int64_t expire = std::max(aura.date_expire, now_millis) +
                   solidifier.add_seconds * util::kMillisPerSecond;
  if (solidifier.max_days > 0) {
    expire = std::min(expire,
                      now_millis + solidifier.max_days * util::kMillisPerDay);
  }
  locked.date_expire = expire;
  if (solidifier.extend_limit) {
    locked.expire_extended = constants::kCoreAuraExtended;
  }
  return locked;
}

std::expected<CoreAura, CoreAuraError> PlanCoreAuraRotate(
    const CoreAura& aura) {
  if (aura.level <= 0) {
    return std::unexpected(CoreAuraError::kNoAura);
  }
  CoreAura rotated = aura;
  rotated.dex = aura.pad;
  rotated.luk = aura.dex;
  rotated.mad = aura.luk;
  rotated.int_ = aura.mad;
  rotated.str = aura.int_;
  rotated.pad = aura.str;
  return rotated;
}

}  // namespace lonems::game::character
