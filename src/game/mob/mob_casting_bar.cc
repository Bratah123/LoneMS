#include "game/mob/mob_casting_bar.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <system_error>

#include "game/constants/mob/mob_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {

namespace {

constexpr std::string_view kCastingSucceedKey = "succeed";
constexpr std::string_view kCastingFailedKey = "failed";
constexpr std::string_view kCastingAttackKey = "attack";
constexpr std::string_view kCastingSkillKey = "skill";
constexpr std::string_view kCastingCancleTypeKey = "cancleType";
constexpr int32_t kMaxMobCastingFollowUpWeight = 1'000'000;

[[nodiscard]] std::optional<size_t> ParseCastingFollowUpIndex(
    const std::string_view name) {
  size_t index = 0;
  const auto [end, error] =
      std::from_chars(name.data(), name.data() + name.size(), index);
  if (error != std::errc{} || end != name.data() + name.size()) {
    return std::nullopt;
  }
  return index;
}

[[nodiscard]] std::expected<void, MobCastingBarPlanError> AddCastingFollowUps(
    const wz::MobTemplate& mob_template, const wz::WzProperty list,
    const MobCastingFollowUpKind kind, MobCastingFollowUps& out) {
  for (const wz::WzProperty child : list) {
    const std::optional<size_t> index = ParseCastingFollowUpIndex(child.name());
    if (!index.has_value() || *index > std::numeric_limits<uint8_t>::max()) {
      return std::unexpected(MobCastingBarPlanError::kBadFollowUpName);
    }
    if (kind == MobCastingFollowUpKind::kAttack &&
        *index >= mob_template.attacks().size()) {
      return std::unexpected(MobCastingBarPlanError::kMissingAttack);
    }
    if (kind == MobCastingFollowUpKind::kSkill &&
        !MakeMobSkillSlot(mob_template, *index).has_value()) {
      return std::unexpected(MobCastingBarPlanError::kUncommandableSkillSlot);
    }
    const int32_t weight = child.GetInt(0);
    if (weight <= 0) {
      continue;
    }
    if (out.count >= out.entries.size()) {
      return std::unexpected(MobCastingBarPlanError::kTooManyFollowUps);
    }
    out.entries[out.count++] = MobCastingFollowUp{
        .kind = kind,
        .index = static_cast<uint8_t>(*index),
        .weight = std::clamp(weight, 1, kMaxMobCastingFollowUpWeight)};
  }
  return {};
}

[[nodiscard]] std::expected<MobCastingFollowUps, MobCastingBarPlanError>
ReadCastingOutcome(const wz::MobTemplate& mob_template,
                   const wz::WzProperty outcome) {
  MobCastingFollowUps follow_ups;
  if (const auto added =
          AddCastingFollowUps(mob_template, outcome[kCastingAttackKey],
                              MobCastingFollowUpKind::kAttack, follow_ups);
      !added) {
    return std::unexpected(added.error());
  }
  if (const auto added =
          AddCastingFollowUps(mob_template, outcome[kCastingSkillKey],
                              MobCastingFollowUpKind::kSkill, follow_ups);
      !added) {
    return std::unexpected(added.error());
  }
  return follow_ups;
}

[[nodiscard]] uint16_t BuildPlayerCancleTypeMask() {
  uint16_t mask = 0;
  for (const wz::SkillEntry& skill : wz::SkillInfo::Get().skills()) {
    mask = static_cast<uint16_t>(mask | skill.cancle_type_mask());
  }
  return mask;
}

}  // namespace

MobCastingFollowUp MobCastingFollowUps::Pick(util::Rng* rng) const {
  const std::span<const MobCastingFollowUp> choices = list();
  if (choices.empty()) {
    return {};
  }
  if (choices.size() == 1 || rng == nullptr) {
    return choices.front();
  }
  int32_t total = 0;
  for (const MobCastingFollowUp& choice : choices) {
    total += choice.weight;
  }
  int32_t roll = rng->NextInt(0, total - 1);
  for (const MobCastingFollowUp& choice : choices) {
    if (roll < choice.weight) {
      return choice;
    }
    roll -= choice.weight;
  }
  return choices.back();
}

std::string_view MobCastingBarPlanErrorName(
    const MobCastingBarPlanError error) {
  switch (error) {
    case MobCastingBarPlanError::kNoSlot:
      return "no such info/skill slot";
    case MobCastingBarPlanError::kNotCastingBar:
      return "the slot is not MobSkill 214";
    case MobCastingBarPlanError::kNoLevel:
      return "MobSkill.img lacks the level";
    case MobCastingBarPlanError::kNoCastingTime:
      return "the level has no castingTime";
    case MobCastingBarPlanError::kNoSucceed:
      return "the level names no succeed follow-up";
    case MobCastingBarPlanError::kBadFollowUpName:
      return "a succeed / failed child is not an index";
    case MobCastingBarPlanError::kMissingAttack:
      return "a follow-up names an attack the template lacks";
    case MobCastingBarPlanError::kUncommandableSkillSlot:
      return "a follow-up names a skill slot the server cannot command";
    case MobCastingBarPlanError::kTooManyFollowUps:
      return "too many follow-ups";
  }
  return "unknown";
}

const wz::MobSkillLevelData* FindMobCastingBarLevel(
    const wz::MobTemplate& mob_template, const size_t slot) {
  const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
  if (slot >= skills.size() || slot >= constants::kMaxMobSkillSlots ||
      !IsMobCastingBarSkill(skills[slot].skill)) {
    return nullptr;
  }
  return wz::SkillInfo::Get().GetMobSkillLevelData(skills[slot].skill,
                                                   skills[slot].level);
}

std::expected<MobCastingBarPlan, MobCastingBarPlanError> PlanMobCastingBar(
    const wz::MobTemplate& mob_template, const size_t slot) {
  const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
  if (slot >= skills.size() || slot >= constants::kMaxMobSkillSlots) {
    return std::unexpected(MobCastingBarPlanError::kNoSlot);
  }
  const wz::MobSkillInfo& entry = skills[slot];
  if (!IsMobCastingBarSkill(entry.skill)) {
    return std::unexpected(MobCastingBarPlanError::kNotCastingBar);
  }
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
  if (data == nullptr) {
    return std::unexpected(MobCastingBarPlanError::kNoLevel);
  }
  if (data->casting_time <= 0) {
    return std::unexpected(MobCastingBarPlanError::kNoCastingTime);
  }
  const auto succeed =
      ReadCastingOutcome(mob_template, data->property[kCastingSucceedKey]);
  if (!succeed) {
    return std::unexpected(succeed.error());
  }
  if (succeed->count == 0) {
    return std::unexpected(MobCastingBarPlanError::kNoSucceed);
  }
  const auto failed =
      ReadCastingOutcome(mob_template, data->property[kCastingFailedKey]);
  if (!failed) {
    return std::unexpected(failed.error());
  }
  return MobCastingBarPlan{
      .slot = static_cast<uint8_t>(slot),
      .level = entry.level,
      .casting = std::chrono::milliseconds(data->casting_time),
      .cancle_type_mask =
          wz::ParseCancleTypeMask(data->property[kCastingCancleTypeKey]),
      .hide_bar = data->casting_bar_hide != 0,
      .succeed = *succeed,
      .failed = *failed};
}

uint16_t PlayerCancleTypeMask() {
  static const uint16_t mask = BuildPlayerCancleTypeMask();
  return mask;
}

void MobCastingBar::Start(const MobCastingBreakRule rule, const uint8_t slot,
                          const std::chrono::milliseconds casting,
                          const uint16_t cancle_type_mask,
                          const MobStatClock::time_point now,
                          const bool hide_bar) {
  running_ = true;
  hide_bar_ = hide_bar;
  rule_ = rule;
  slot_ = slot;
  cancle_type_mask_ = cancle_type_mask;
  cast_damage_ = 0;
  due_ = now + casting;
}

void MobCastingBar::Stop(const MobStatClock::time_point now) {
  if (!running_) {
    return;
  }
  running_ = false;
  next_start_at_ = now + constants::kCastingBarClientGrace;
}

std::chrono::milliseconds MobCastingBar::ReplayCasting(
    const MobStatClock::time_point now) const {
  if (now >= due_) {
    return constants::kMinCastingBarReplayCasting;
  }
  return std::max(std::chrono::ceil<std::chrono::milliseconds>(due_ - now),
                  constants::kMinCastingBarReplayCasting);
}

MobStatClock::time_point MobCastingBar::deadline() const {
  if (!running_) {
    return MobStatClock::time_point::max();
  }
  return rule_ == MobCastingBreakRule::kCancleType
             ? due_
             : due_ + constants::kCastingBarClientGrace;
}

bool MobCastingBar::BreaksOnPlayerSkill(const uint16_t skill_mask) const {
  return running_ && rule_ == MobCastingBreakRule::kCancleType &&
         (skill_mask & cancle_type_mask_) != 0;
}

bool MobCastingBar::TakeDamage(const int64_t dealt, const int64_t max_hp) {
  if (!running_ || rule_ != MobCastingBreakRule::kDamageOrStatus ||
      dealt <= 0 || max_hp <= 0) {
    return false;
  }
  cast_damage_ += dealt;
  return cast_damage_ >= max_hp / util::kPercent * kCastingBarBreakPercent;
}

bool MobCastingBar::BreaksOnStatus(const MobStatFlags& set) const {
  return running_ && rule_ == MobCastingBreakRule::kDamageOrStatus &&
         std::ranges::any_of(
             kCastingBarBreakStats,
             [&](const MobStatFlag stat) { return set.Test(stat); });
}

void LogMobCastingBarPlans(const wz::MobInfo& mobs) {
  const uint16_t player_mask = PlayerCancleTypeMask();
  size_t planned = 0;
  size_t refused = 0;
  for (const wz::MobTemplate& mob_template : mobs.mobs()) {
    const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
    const size_t count = std::min(skills.size(), constants::kMaxMobSkillSlots);
    for (size_t slot = 0; slot < count; ++slot) {
      if (!IsMobCastingBarSkill(skills[slot].skill)) {
        continue;
      }
      if (FindMobBehaviorFactory(mob_template.template_id()) != nullptr) {
        util::LogDebug(
            "[MobCastingBar] {} slot {} (214/{}) is run by its behavior",
            mob_template.template_id(), slot, skills[slot].level);
        continue;
      }
      const auto plan = PlanMobCastingBar(mob_template, slot);
      if (!plan) {
        ++refused;
        util::LogWarn("[MobCastingBar] {} slot {} (214/{}) is never cast: {}",
                      mob_template.template_id(), slot, skills[slot].level,
                      MobCastingBarPlanErrorName(plan.error()));
        continue;
      }
      ++planned;
      if ((plan->cancle_type_mask & player_mask) == 0) {
        util::LogWarn(
            "[MobCastingBar] {} slot {} (214/{}) cancleType mask {:#x} "
            "matches no player skill: the bar never breaks",
            mob_template.template_id(), slot, skills[slot].level,
            plan->cancle_type_mask);
      }
    }
  }
  util::LogInfo(
      "[MobCastingBar] {} WZ casting bars planned, {} refused, player "
      "cancleType mask {:#x}",
      planned, refused, player_mask);
}

}  // namespace lonems::game::mob
