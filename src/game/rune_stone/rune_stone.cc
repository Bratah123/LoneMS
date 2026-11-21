#include "game/rune_stone/rune_stone.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

#include "game/constants/field/rune_stone_constants.h"
#include "game/field/field_state.h"
#include "game/field/pool/mob_pool.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/rune_stone_info.h"
#include "wz/skill_info.h"

namespace lonems::game::rune_stone {

namespace {

using skill::SkillId;
using skill::SkillIdValue;
using stat::CharacterTemporaryStat;
using wz::SkillField;

struct RuneStoneSkills {
  SkillId buff;
  // None for a type that casts nothing
  std::optional<SkillId> attack;
};

constexpr std::array<RuneStoneSkills, kRuneStoneTypeCount> kRuneStoneSkills = {
    {{.buff = SkillId::kCommonLiberateTheSwiftRune, .attack = std::nullopt},
     {.buff = SkillId::kCommonLiberateTheRecoveryRune, .attack = std::nullopt},
     {.buff = SkillId::kCommonLiberateTheCollapsingRune1430,
      .attack = SkillId::kCommonLiberateTheCollapsingRune1429},
     {.buff = SkillId::kCommonLiberateTheDestructiveRune1432,
      .attack = SkillId::kCommonLiberateTheDestructiveRune1431}}};

constexpr std::array<std::string_view, kRuneStoneTypeCount> kRuneStoneNames = {
    "Swiftness", "Recovery", "Decay", "Destruction"};

// The Skill.wz 8000 keys of the four rune buffs, each read as one stat
struct RuneStoneBuffField {
  SkillField field;
  CharacterTemporaryStat stat;
};
constexpr auto kRuneStoneBuffFields = std::to_array<RuneStoneBuffField>({
    {.field = SkillField::kIndieSpeed,
     .stat = CharacterTemporaryStat::kIndieSpeed},
    {.field = SkillField::kIndieJump,
     .stat = CharacterTemporaryStat::kIndieJump},
    {.field = SkillField::kIndieBooster,
     .stat = CharacterTemporaryStat::kIndieBooster},
    {.field = SkillField::kIndieDamR,
     .stat = CharacterTemporaryStat::kIndieDamR},
    {.field = SkillField::kDotHealHpPerSecondR,
     .stat = CharacterTemporaryStat::kDotHealHPPerSecond},
    {.field = SkillField::kIgnoreMobDamR,
     .stat = CharacterTemporaryStat::kIgnoreMobDamR},
    {.field = SkillField::kIndieAsrR,
     .stat = CharacterTemporaryStat::kIndieAsrR},
    {.field = SkillField::kIndieTerR,
     .stat = CharacterTemporaryStat::kIndieTerR},
    {.field = SkillField::kIndieExp, .stat = CharacterTemporaryStat::kIndieEXP},
});

// Every rune skill has maxLevel 1
constexpr int32_t kRuneStoneSkillLevel = 1;

const RuneStoneSkills& SkillsOf(const RuneStoneType type) {
  return kRuneStoneSkills[static_cast<size_t>(std::to_underlying(type))];
}

// A right-to-left foothold is the underside of a platform
bool IsRuneStoneFloor(const wz::StaticFoothold& foothold) {
  const int32_t run = foothold.x2 - foothold.x1;
  return run > 0 && std::abs(foothold.y2 - foothold.y1) * util::kPercent32 <=
                        run * constants::kRuneStoneMaxSlopePercent;
}

// The floor that continues past one end of a foothold, counted up to limit
int32_t FloorBeyond(const wz::FieldTemplate& field_template,
                    const wz::StaticFoothold& foothold, const bool left,
                    const int32_t limit) {
  int32_t room = 0;
  const wz::StaticFoothold* current = &foothold;
  for (int32_t step = 0; step < limit && room < limit; ++step) {
    const wz::StaticFoothold* neighbor =
        field_template.GetFoothold(left ? current->prev : current->next);
    if (neighbor == nullptr || neighbor == &foothold ||
        !IsRuneStoneFloor(*neighbor)) {
      break;
    }
    room += neighbor->x2 - neighbor->x1;
    current = neighbor;
  }
  return room;
}

struct RuneStoneSpan {
  int32_t left = 0;
  int32_t right = 0;
};

// The x a stone may take on a foothold, kept off the ends of its floor
RuneStoneSpan GetRuneStoneSpan(const wz::FieldTemplate& field_template,
                               const wz::StaticFoothold& foothold) {
  if (!IsRuneStoneFloor(foothold)) {
    return {};
  }
  const int32_t margin = constants::kRuneStoneEdgeMargin;
  const int32_t left =
      foothold.x1 +
      std::max(0, margin - FloorBeyond(field_template, foothold, true, margin));
  const int32_t right =
      foothold.x2 - std::max(0, margin - FloorBeyond(field_template, foothold,
                                                     false, margin));
  return left < right ? RuneStoneSpan{.left = left, .right = right}
                      : RuneStoneSpan{};
}

int64_t RuneStoneFloorLength(const wz::FieldTemplate& field_template) {
  int64_t total = 0;
  for (const wz::StaticFoothold& foothold : field_template.footholds()) {
    const RuneStoneSpan span = GetRuneStoneSpan(field_template, foothold);
    total += span.right - span.left;
  }
  return total;
}

}  // namespace

bool IsRuneStoneType(const int32_t value) {
  return value >= 0 && value < kRuneStoneTypeCount;
}

std::string_view RuneStoneTypeName(const RuneStoneType type) {
  return kRuneStoneNames[static_cast<size_t>(std::to_underlying(type))];
}

RuneStoneField CheckRuneStoneField(const wz::FieldTemplate& field_template,
                                   const field::MobPool& mobs,
                                   const bool instance) {
  const wz::RuneStoneInfo& info = wz::RuneStoneInfo::Get();
  if (!info.loaded() || info.max_rune_stone_at_field() <= 0 || instance ||
      field_template.town() != 0 ||
      info.IsExceptMap(field_template.field_id())) {
    return {};
  }
  int32_t lowest = std::numeric_limits<int32_t>::max();
  for (const field::MobGen& gen : mobs.gens()) {
    const wz::MobTemplate* mob =
        gen.life != nullptr ? wz::MobInfo::Get().GetMobTemplate(gen.life->id)
                            : nullptr;
    if (mob == nullptr) {
      continue;
    }
    if (mob->boss() != 0) {
      return {};
    }
    lowest = std::min(lowest, mob->level());
  }
  if (lowest == std::numeric_limits<int32_t>::max()) {
    return {};
  }
  return {.enabled = lowest >= info.min_level() && lowest <= info.max_level() &&
                     RuneStoneFloorLength(field_template) > 0,
          .mob_level = lowest};
}

std::optional<field::FieldPoint> PickRuneStonePoint(
    const wz::FieldTemplate& field_template, util::Rng& rng) {
  const int64_t total = RuneStoneFloorLength(field_template);
  if (total <= 0) {
    return std::nullopt;
  }
  auto offset = static_cast<int64_t>(rng.Next() % static_cast<uint64_t>(total));
  for (const wz::StaticFoothold& foothold : field_template.footholds()) {
    const RuneStoneSpan span = GetRuneStoneSpan(field_template, foothold);
    const int64_t width = span.right - span.left;
    if (offset >= width) {
      offset -= width;
      continue;
    }
    const int64_t x = span.left + offset;
    const int64_t run = foothold.x2 - foothold.x1;
    return field::FieldPoint{
        .x = static_cast<int32_t>(x),
        .y = static_cast<int32_t>(
            foothold.y1 +
            (int64_t{foothold.y2 - foothold.y1} * (x - foothold.x1) / run))};
  }
  return std::nullopt;
}

bool IsOnLadderOrRope(const wz::FieldTemplate& field_template, const int32_t x,
                      const int32_t y, const uint16_t foothold) {
  if (foothold != 0) {
    return false;
  }
  return std::ranges::any_of(
      field_template.ladder_ropes(), [x, y](const wz::LadderOrRope& line) {
        return std::abs(x - line.x) <= constants::kRuneStoneLadderSlackX &&
               y >= std::min(line.y1, line.y2) &&
               y <= std::max(line.y1, line.y2);
      });
}

int32_t GetRuneStoneBuffSkill(const RuneStoneType type) {
  return SkillIdValue(SkillsOf(type).buff);
}

int32_t GetRuneStoneAttackSkill(const RuneStoneType type) {
  const std::optional<SkillId> attack = SkillsOf(type).attack;
  return attack ? SkillIdValue(*attack) : 0;
}

bool IsRuneLiberateSkill(const int32_t skill_id) {
  return skill_id ==
             SkillIdValue(SkillId::kCommonLiberateTheCollapsingRune1429) ||
         skill_id ==
             SkillIdValue(SkillId::kCommonLiberateTheDestructiveRune1431);
}

RuneStoneBuff MakeRuneStoneBuff(
    const RuneStoneType type, const stat::TemporaryStatClock::time_point now) {
  RuneStoneBuff buff;
  const wz::SkillEntry* skill =
      wz::SkillInfo::Get().GetSkill(GetRuneStoneBuffSkill(type));
  if (skill == nullptr) {
    return buff;
  }
  const wz::SkillLevelData data = skill->GetLevelData(kRuneStoneSkillLevel);
  for (const RuneStoneBuffField& field : kRuneStoneBuffFields) {
    const int32_t value = data.Get(field.field);
    if (value == 0 || buff.count >= buff.stats.size()) {
      continue;
    }
    buff.stats[buff.count++] = skill::MakeSkillTemporaryStat(
        field.stat, value, *skill, kRuneStoneSkillLevel, now);
  }
  return buff;
}

}  // namespace lonems::game::rune_stone
