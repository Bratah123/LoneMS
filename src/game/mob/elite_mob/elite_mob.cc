#include "game/mob/elite_mob/elite_mob.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "game/constants/elite_mob_constants.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "net/packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/elite_mob_info.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

struct EliteSkillChoice {
  wz::MobSkillInfo info;
  int32_t weight = 0;
  bool modifier = false;
};

struct EliteGradeTable {
  std::vector<EliteSkillChoice> choices;
  bool usable = false;
};

using EliteMobTables =
    std::array<EliteGradeTable, constants::kEliteMobGradeCount>;

EliteMobTables& Tables() {
  static EliteMobTables tables;
  return tables;
}

bool HasSkillId(const EliteRoll& roll, const int32_t skill) {
  return std::ranges::any_of(
      roll.skill_list(),
      [skill](const wz::MobSkillInfo& info) { return info.skill == skill; });
}

// A weighted pick among the choices that pass, nullopt when none does
template <typename Filter>
std::optional<wz::MobSkillInfo> PickWeighted(
    const std::span<const EliteSkillChoice> choices, const Filter& filter,
    util::Rng& rng) {
  int64_t total = 0;
  for (const EliteSkillChoice& choice : choices) {
    if (filter(choice)) {
      total += choice.weight;
    }
  }
  if (total <= 0) {
    return std::nullopt;
  }
  auto roll = static_cast<int64_t>(rng.Next() % static_cast<uint64_t>(total));
  for (const EliteSkillChoice& choice : choices) {
    if (!filter(choice)) {
      continue;
    }
    if (roll < choice.weight) {
      return choice.info;
    }
    roll -= choice.weight;
  }
  return std::nullopt;
}

int64_t ScaleByPercent(const int64_t value, const int64_t rate) {
  return value > std::numeric_limits<int64_t>::max() /
                     std::max<int64_t>(rate, 1)
             ? std::numeric_limits<int64_t>::max() / util::kPercent
             : value * rate / util::kPercent;
}

const constants::EliteMobStatBand& StatBandOf(const int32_t level) {
  for (const constants::EliteMobStatBand& band :
       constants::kEliteMobStatBands) {
    if (level >= band.min_level) {
      return band;
    }
  }
  return constants::kEliteMobStatBands.back();
}

}  // namespace

std::array<int32_t, constants::kEliteMobSkillCount> EliteRoll::skill_ids()
    const {
  std::array<int32_t, constants::kEliteMobSkillCount> ids{};
  for (size_t index = 0; index < skill_count; ++index) {
    ids[index] = skills[index].skill;
  }
  return ids;
}

void InitEliteMobTables() {
  const wz::EliteMobInfo& info = wz::EliteMobInfo::Get();
  for (size_t grade = 0; grade < Tables().size(); ++grade) {
    EliteGradeTable& table = Tables()[grade];
    table.choices.clear();
    size_t dropped = 0;
    std::vector<int32_t> ids;
    bool modifier = false;
    for (const wz::EliteMobSkillEntry& entry : info.grade_skills(grade)) {
      if (GetCommandableLevel(entry.info) == nullptr) {
        ++dropped;
        continue;
      }
      const bool named = info.HasModifier(entry.info.skill);
      modifier = modifier || named;
      table.choices.push_back(EliteSkillChoice{
          .info = entry.info, .weight = entry.weight, .modifier = named});
      if (!std::ranges::contains(ids, entry.info.skill)) {
        ids.push_back(entry.info.skill);
      }
    }
    table.choices.shrink_to_fit();
    table.usable = modifier && ids.size() >= constants::kEliteMobSkillCount;
    util::LogInfo(
        "[Elite] Grade {}: {} commandable skill pairs, {} skills, {} dropped{}",
        grade, table.choices.size(), ids.size(), dropped,
        table.usable ? "" : ", disabled");
  }
}

bool EliteMobsEnabled() {
  return std::ranges::any_of(
      Tables(), [](const EliteGradeTable& table) { return table.usable; });
}

std::optional<EliteRoll> RollElite(util::Rng& rng,
                                   const std::optional<int32_t> grade) {
  const int32_t picked =
      grade.value_or(rng.NextInt(0, constants::kEliteMobGradeCount - 1));
  if (picked < 0 || picked >= constants::kEliteMobGradeCount) {
    return std::nullopt;
  }
  const EliteGradeTable& table = Tables()[static_cast<size_t>(picked)];
  if (!table.usable) {
    return std::nullopt;
  }
  EliteRoll roll{.grade = picked};
  // CMob::EliteMobEffect sub_AC00F0 names and draws the mob from skills[0]
  const std::optional<wz::MobSkillInfo> first = PickWeighted(
      table.choices,
      [](const EliteSkillChoice& choice) { return choice.modifier; }, rng);
  if (!first) {
    return std::nullopt;
  }
  roll.skills[roll.skill_count++] = *first;
  while (roll.skill_count < constants::kEliteMobSkillCount) {
    const std::optional<wz::MobSkillInfo> next = PickWeighted(
        table.choices,
        [&roll](const EliteSkillChoice& choice) {
          return !HasSkillId(roll, choice.info.skill);
        },
        rng);
    if (!next) {
      break;
    }
    roll.skills[roll.skill_count++] = *next;
  }
  return roll;
}

int64_t TemplateMaxHp(const wz::MobTemplate& mob_template) {
  return mob_template.final_max_hp() > 0 ? mob_template.final_max_hp()
                                         : mob_template.max_hp();
}

std::shared_ptr<const wz::MobTemplate> MakeEliteMobTemplate(
    const wz::MobTemplate& base, const EliteRoll& roll) {
  const constants::EliteMobStatBand& band = StatBandOf(base.level());
  const auto grade = static_cast<size_t>(
      std::clamp(roll.grade, 0, constants::kEliteMobGradeCount - 1));
  const wz::MobTemplate stat = base.WithCombatStats(
      base.level(), ScaleByPercent(TemplateMaxHp(base), band.hp_r[grade]),
      util::ClampToInt32(ScaleByPercent(base.exp(), band.exp_r[grade])),
      base.pd_rate(), base.md_rate());
  return MakeOwnedMobTemplate(stat, roll.skill_list());
}

std::shared_ptr<const wz::MobTemplate> MakeEliteBossTemplate(
    const wz::MobTemplate& boss, const wz::MobTemplate& base) {
  const wz::MobTemplate stat = boss.WithCombatStats(
      base.level(),
      ScaleByPercent(TemplateMaxHp(base), constants::kEliteBossHpRate),
      util::ClampToInt32(
          ScaleByPercent(base.exp(), constants::kEliteBossExpRate)),
      boss.pd_rate(), boss.md_rate());
  return MakeOwnedMobTemplate(stat, {});
}

EliteStage FieldEliteState::stage() const {
  if (std::holds_alternative<EliteBossFight>(phase_)) {
    return EliteStage::kSpecialEliteSummon;
  }
  if (std::holds_alternative<EliteBonusStage>(phase_)) {
    return EliteStage::kBonus;
  }
  return elite_summoned_ ? EliteStage::kEliteSummon : EliteStage::kNone;
}

void FieldEliteState::set_kills(const int32_t kills) {
  kills_ = std::clamp(kills, 0, constants::kEliteBossKillCount - 1);
}

bool FieldEliteState::CanQueueElite(const EliteClock::time_point now,
                                    const size_t live_elites) const {
  return enabled_ && std::holds_alternative<EliteCalm>(phase_) &&
         now >= next_elite_ && pending_count_ < pending_.size() &&
         live_elites + pending_count_ < constants::kMaxEliteMobsPerField;
}

bool FieldEliteState::QueueElite(const PendingEliteSpawn& spawn,
                                 const EliteClock::time_point now) {
  if (pending_count_ >= pending_.size()) {
    return false;
  }
  pending_[pending_count_++] = spawn;
  next_elite_ = now + constants::kEliteMobSpawnCooldown;
  elite_summoned_ = true;
  return true;
}

EliteKillResult FieldEliteState::OnEliteKilled(const PendingEliteBoss& boss) {
  auto* calm = std::get_if<EliteCalm>(&phase_);
  if (calm == nullptr) {
    return EliteKillResult::kUncounted;
  }
  ++kills_;
  if (kills_ >= constants::kEliteBossKillCount) {
    kills_ = 0;
    if (!calm->pending_boss) {
      calm->pending_boss = boss;
    }
    return EliteKillResult::kSummonBoss;
  }
  return kills_ >= constants::kEliteDarkEnergyNearCount
             ? EliteKillResult::kNearNotice
             : EliteKillResult::kNotice;
}

void FieldEliteState::Reset() {
  phase_ = EliteCalm{};
  elite_summoned_ = false;
}

bool EliteBossBoard::Add(const int32_t field_id, const int32_t template_id,
                         const EliteClock::time_point deadline,
                         const EliteClock::time_point now) {
  Prune(now);
  Remove(field_id, false);
  if (count_ >= notices_.size()) {
    return false;
  }
  notices_[count_++] = EliteBossNotice{
      .field_id = field_id, .template_id = template_id, .deadline = deadline};
  if (broadcast_) {
    broadcast_(net::packets::wvs_context::EliteMobWmi(
        EliteMobNoticeMode::kSummon, field_id, template_id,
        std::chrono::ceil<std::chrono::milliseconds>(deadline - now)));
  }
  return true;
}

void EliteBossBoard::Remove(const int32_t field_id, const bool announce) {
  for (size_t index = 0; index < count_; ++index) {
    if (notices_[index].field_id != field_id) {
      continue;
    }
    notices_[index] = notices_[--count_];
    if (announce && broadcast_) {
      broadcast_(net::packets::wvs_context::EliteMobWmi(
          EliteMobNoticeMode::kRemove, field_id, 0,
          std::chrono::milliseconds::zero()));
    }
    return;
  }
}

void EliteBossBoard::ForEachLive(
    const EliteClock::time_point now,
    const std::function<void(const net::OutPacket&)>& send) {
  Prune(now);
  for (const EliteBossNotice& notice : notices()) {
    send(net::packets::wvs_context::EliteMobWmi(
        EliteMobNoticeMode::kSummon, notice.field_id, notice.template_id,
        std::chrono::ceil<std::chrono::milliseconds>(notice.deadline - now)));
  }
}

void EliteBossBoard::Prune(const EliteClock::time_point now) {
  for (size_t index = count_; index > 0; --index) {
    if (notices_[index - 1].deadline <= now) {
      notices_[index - 1] = notices_[--count_];
    }
  }
}

}  // namespace lonems::game::mob
