#include "game/skill/skill_event.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/job/job.h"
#include "game/mob/mob_skill.h"
#include "game/skill/skill.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

struct SkillEventEntry {
  int32_t skill_id = 0;
  SkillEvent event = SkillEvent::kCount;
  SkillEventHook hook = nullptr;
  const wz::SkillEntry* skill = nullptr;
};

struct PassiveSkillGateEntry {
  int32_t skill_id = 0;
  PassiveSkillGate gate = nullptr;
};

// How deep hooks may fire further events from inside a hook
constexpr int kMaxSkillEventDepth = 4;

std::vector<SkillEventEntry>& SkillEventHooks() {
  static std::vector<SkillEventEntry> hooks;
  return hooks;
}

std::vector<PassiveSkillGateEntry>& PassiveSkillGates() {
  static std::vector<PassiveSkillGateEntry> gates;
  return gates;
}

struct SkillHookRange {
  int32_t skill_id = 0;
  uint16_t begin = 0;
  uint16_t count = 0;
};

struct FixLevelHookSkill {
  int32_t skill_id = 0;
  int32_t req_level = 0;
  bool has_fix_level = false;
  bool always_root = false;
  bool is_equipment = false;
};

std::vector<SkillHookRange>& SkillHookRanges() {
  static std::vector<SkillHookRange> ranges;
  return ranges;
}

std::vector<uint16_t>& SkillHookIndices() {
  static std::vector<uint16_t> indices;
  return indices;
}

std::vector<FixLevelHookSkill>& FixLevelHookSkills() {
  static std::vector<FixLevelHookSkill> skills;
  return skills;
}

thread_local int skill_event_depth = 0;

struct DepthGuard {
  DepthGuard() { ++skill_event_depth; }
  ~DepthGuard() { --skill_event_depth; }
  DepthGuard(const DepthGuard&) = delete;
  DepthGuard& operator=(const DepthGuard&) = delete;
  DepthGuard(DepthGuard&&) = delete;
  DepthGuard& operator=(DepthGuard&&) = delete;
};

const SkillHookRange* FindSkillHookRange(const int32_t skill_id) {
  const std::vector<SkillHookRange>& ranges = SkillHookRanges();
  const auto found =
      std::ranges::lower_bound(ranges, skill_id, {}, &SkillHookRange::skill_id);
  return found != ranges.end() && found->skill_id == skill_id ? &*found
                                                              : nullptr;
}

}  // namespace

std::string_view SkillEventName(const SkillEvent event) {
  switch (event) {
    case SkillEvent::kStatChanged:
      return "kStatChanged";
    case SkillEvent::kAttackResolved:
      return "kAttackResolved";
    case SkillEvent::kHit:
      return "kHit";
    case SkillEvent::kTemporaryStatEnded:
      return "kTemporaryStatEnded";
    case SkillEvent::kTemporaryStatExpiring:
      return "kTemporaryStatExpiring";
    case SkillEvent::kSkillPrepared:
      return "kSkillPrepared";
    case SkillEvent::kTemporaryStatSet:
      return "kTemporaryStatSet";
    case SkillEvent::kEnterField:
      return "kEnterField";
    case SkillEvent::kDeath:
      return "kDeath";
    case SkillEvent::kSummonedRemoved:
      return "kSummonedRemoved";
    case SkillEvent::kFieldTick:
      return "kFieldTick";
    case SkillEvent::kMobHitReflected:
      return "kMobHitReflected";
    case SkillEvent::kMobHitMissed:
      return "kMobHitMissed";
    case SkillEvent::kDiseaseResisted:
      return "kDiseaseResisted";
    case SkillEvent::kSummonedHit:
      return "kSummonedHit";
    case SkillEvent::kTeleported:
      return "kTeleported";
    case SkillEvent::kDiseaseIncoming:
      return "kDiseaseIncoming";
    case SkillEvent::kSummonedAllyHit:
      return "kSummonedAllyHit";
    case SkillEvent::kSkillCostPaid:
      return "kSkillCostPaid";
    case SkillEvent::kComboRequest:
      return "kComboRequest";
    case SkillEvent::kAttackDamaging:
      return "kAttackDamaging";
    case SkillEvent::kForceAtomArrived:
      return "kForceAtomArrived";
    case SkillEvent::kMaxHpChanged:
      return "kMaxHpChanged";
    case SkillEvent::kFoxManActionSet:
      return "kFoxManActionSet";
    case SkillEvent::kRepeatSkillState:
      return "kRepeatSkillState";
    case SkillEvent::kEquipChanged:
      return "kEquipChanged";
    case SkillEvent::kTag:
      return "kTag";
    case SkillEvent::kZeroShareCashPart:
      return "kZeroShareCashPart";
    case SkillEvent::kZeroLastAssist:
      return "kZeroLastAssist";
    case SkillEvent::kMobExplosionStart:
      return "kMobExplosionStart";
    case SkillEvent::kFlameOrbRequest:
      return "kFlameOrbRequest";
    case SkillEvent::kSummonedAssistAttackDone:
      return "kSummonedAssistAttackDone";
    case SkillEvent::kMobBurnTick:
      return "kMobBurnTick";
    case SkillEvent::kMoved:
      return "kMoved";
    case SkillEvent::kDiseaseEnded:
      return "kDiseaseEnded";
    case SkillEvent::kCount:
      break;
  }
  return "unknown";
}

int64_t SkillValues::Get(const int32_t skill_id, const size_t index) const {
  if (index >= kSkillValueCount) {
    return 0;
  }
  for (size_t i = 0; i < count_; ++i) {
    if (entries_[i].skill_id == skill_id) {
      return entries_[i].values[index];
    }
  }
  return 0;
}

bool SkillValues::Has(const int32_t skill_id) const {
  for (size_t i = 0; i < count_; ++i) {
    if (entries_[i].skill_id == skill_id) {
      return true;
    }
  }
  return false;
}

bool SkillValues::Set(const int32_t skill_id, const size_t index,
                      const int64_t value) {
  if (index >= kSkillValueCount) {
    return false;
  }
  for (size_t i = 0; i < count_; ++i) {
    if (entries_[i].skill_id == skill_id) {
      entries_[i].values[index] = value;
      return true;
    }
  }
  if (count_ == entries_.size()) {
    return false;
  }
  entries_[count_] = {.skill_id = skill_id, .values = {}};
  entries_[count_].values[index] = value;
  ++count_;
  return true;
}

void SkillValues::Clear(const int32_t skill_id) {
  for (size_t i = 0; i < count_; ++i) {
    if (entries_[i].skill_id == skill_id) {
      entries_[i] = entries_[count_ - 1];
      entries_[count_ - 1] = {};
      --count_;
      return;
    }
  }
}

int32_t GetDragonFury(const SkillValues& values) {
  return static_cast<int32_t>(
      values.Get(SkillIdValue(kDragonFurySkill), kDragonFuryValue));
}

int32_t GetAranCombo(const SkillValues& values) {
  return static_cast<int32_t>(
      values.Get(SkillIdValue(kAranComboSkill), kAranComboValue));
}

uint8_t GetPassiveEffectFlags(const SkillValues& values) {
  uint8_t flags = 0;
  for (const PassiveEffect& effect : kPassiveEffects) {
    if (values.Get(SkillIdValue(effect.skill), 0) != 0) {
      flags |= effect.flag;
    }
  }
  return flags;
}

ClientCalcDamageValues::Values ClientCalcDamageValues::Read(
    const SkillValues& values, const int32_t skill_id) {
  Values set{};
  for (size_t index = 0; index < set.size(); ++index) {
    set[index] = values.Get(skill_id, index);
  }
  return set;
}

void ClientCalcDamageValues::Write(SkillValues& values, const int32_t skill_id,
                                   const Values& set) {
  if (std::ranges::all_of(set,
                          [](const int64_t value) { return value == 0; })) {
    values.Clear(skill_id);
    return;
  }
  for (size_t index = 0; index < set.size(); ++index) {
    if (!values.Set(skill_id, index, set[index])) {
      util::LogWarn("[Skill] no room for the client values of skill {}",
                    skill_id);
      return;
    }
  }
}

void ClientCalcDamageValues::PushPending(const PendingValues& pending) {
  if (count_ == pending_.size()) {
    util::LogWarn(
        "[Skill] {} CP 255 acknowledgements pending, the oldest (skill {}) "
        "counts as applied",
        pending_acknowledgements(), At(0).skill_id);
    if (At(0).markers == 0 && !At(0).proven) {
      Write(applied_, At(0).skill_id, At(0).values);
    }
    PopFront();
  }
  At(count_) = pending;
  ++count_;
}

void ClientCalcDamageValues::PushMarkers(const uint64_t count) {
  constexpr uint64_t kMaxMarkers = std::numeric_limits<uint32_t>::max();
  // A full ring keeps its CP 255 count: the newest marker gives up its entries
  if (count_ == pending_.size() && At(count_ - 1).markers != 0) {
    At(count_ - 1).has_before = false;
  }
  if (count_ != 0 && At(count_ - 1).markers != 0 &&
      !At(count_ - 1).has_before) {
    PendingValues& last = At(count_ - 1);
    last.markers =
        static_cast<uint32_t>(std::min(kMaxMarkers, last.markers + count));
    return;
  }
  PendingValues pending;
  pending.markers = static_cast<uint32_t>(std::min(kMaxMarkers, count));
  PushPending(pending);
}

void ClientCalcDamageValues::PopFront() {
  At(0) = {};
  head_ = (head_ + 1) % pending_.size();
  --count_;
}

void ClientCalcDamageValues::Push(const int32_t skill_id,
                                  const Values& values) {
  PendingValues pending;
  pending.skill_id = skill_id;
  pending.values = values;
  PushPending(pending);
}

void ClientCalcDamageValues::ExpectAcknowledgement() { PushMarkers(1); }

void ClientCalcDamageValues::ExpectAcknowledgement(
    const stat::TemporaryStatChanges& before,
    const std::chrono::steady_clock::time_point now) {
  if (count_ == pending_.size()) {
    PushMarkers(1);
    return;
  }
  PushPending({.markers = 1, .has_before = true, .before_at = now});
  before_[(head_ + count_ - 1) % before_.size()] = before;
}

bool ClientCalcDamageValues::HoldsBeforeAt(
    const size_t index,
    const std::chrono::steady_clock::time_point since) const {
  return index < count_ && At(index).has_before && At(index).before_at >= since;
}

bool ClientCalcDamageValues::IsBareMarkerAt(
    const size_t index,
    const std::chrono::steady_clock::time_point since) const {
  return index < count_ && At(index).markers != 0 &&
         !HoldsBeforeAt(index, since);
}

void ClientCalcDamageValues::ForgetBefore(
    const stat::CharacterTemporaryStat stat) {
  for (size_t index = 0; index < count_; ++index) {
    if (At(index).has_before && BeforeAt(index).Find(stat) != nullptr) {
      At(index).has_before = false;
    }
  }
}

void ClientCalcDamageValues::ApplyAtSetField(const int32_t skill_id,
                                             const Values& values,
                                             const bool changed) {
  Write(applied_, skill_id, values);
  if (changed) {
    PushMarkers(1);
  }
}

void ClientCalcDamageValues::ClearPending() {
  const uint64_t owed = pending_acknowledgements();
  for (size_t index = 0; index < count_; ++index) {
    const PendingValues& pending = At(index);
    if (pending.markers == 0 && !pending.proven) {
      Write(applied_, pending.skill_id, pending.values);
    }
  }
  pending_ = {};
  head_ = 0;
  count_ = 0;
  step_count_ = 0;
  if (owed != 0) {
    PushMarkers(owed);
  }
}

void ClientCalcDamageValues::Acknowledge() {
  if (count_ == 0) {
    return;
  }
  if (At(0).markers != 0) {
    if (--At(0).markers == 0) {
      PopFront();
    }
    return;
  }
  const PendingValues front = At(0);
  PopFront();
  if (front.proven) {
    return;
  }
  const Values previous = Read(applied_, front.skill_id);
  if (previous == front.values) {
    return;
  }
  Write(applied_, front.skill_id, front.values);
  const std::span<Step> steps = std::span(steps_).first(step_count_);
  const auto same = std::ranges::find_if(steps, [&](const Step& step) {
    return step.pending.skill_id == front.skill_id;
  });
  if (same != steps.end()) {
    same->pending = front;
    return;
  }
  if (step_count_ == steps_.size()) {
    std::ranges::rotate(steps_, std::next(steps_.begin()));
    --step_count_;
  }
  steps_[step_count_++] = Step{.pending = front, .previous = previous};
}

void ClientCalcDamageValues::AppliedAt(const size_t depth,
                                       SkillValues& out) const {
  out = applied_;
  for (size_t index = 0; index < depth && index < count_; ++index) {
    if (HoldsValuesAt(index)) {
      const PendingValues& pending = At(index);
      Write(out, pending.skill_id, pending.values);
    }
  }
}

size_t ClientCalcDamageValues::pending_acknowledgements() const {
  size_t total = 0;
  for (size_t index = 0; index < count_; ++index) {
    total += std::max<size_t>(At(index).markers, 1);
  }
  return total;
}

bool ClientCalcDamageValues::HoldsValuesAt(const size_t index) const {
  return index < count_ && At(index).markers == 0 && !At(index).proven;
}

void ClientCalcDamageValues::Prove(const size_t depth) {
  for (size_t index = 0; index < depth && index < count_; ++index) {
    if (HoldsValuesAt(index)) {
      PendingValues& pending = At(index);
      Write(applied_, pending.skill_id, pending.values);
      pending.proven = true;
    }
  }
  step_count_ = 0;
}

void ClientCalcDamageValues::BeforeUnprovenSteps(SkillValues& out) const {
  out = applied_;
  for (size_t index = step_count_; index > 0; --index) {
    const Step& step = steps_[index - 1];
    Write(out, step.pending.skill_id, step.previous);
  }
}

void ClientCalcDamageValues::StepBack() {
  BeforeUnprovenSteps(applied_);
  for (size_t index = step_count_; index > 0; --index) {
    if (count_ == pending_.size()) {
      break;
    }
    head_ = (head_ + pending_.size() - 1) % pending_.size();
    ++count_;
    At(0) = steps_[index - 1].pending;
  }
  step_count_ = 0;
}

void SkillEventSubscriptions::Rebuild(const character::CharacterData& character,
                                      const stat::TemporaryStats& temporary,
                                      const SkillValues& values) {
  const std::vector<SkillEventEntry>& table = SkillEventHooks();
  next_skills_.clear();
  const auto add = [&](const int32_t skill_id) {
    if (FindSkillHookRange(skill_id) != nullptr) {
      next_skills_.push_back(skill_id);
    }
  };
  for (const character::SkillRecord& record : character.skill_records()) {
    if (record.level > 0) {
      add(record.skill_id);
    }
  }
  const int32_t job = character.character_stat().job;
  const int32_t char_level = character.character_stat().level;
  const bool has_equip_skills =
      !character.skill_level_bonus().record_ex2.empty();
  const bool is_phantom = job::IsPhantomJob(job);
  for (const FixLevelHookSkill& fix : FixLevelHookSkills()) {
    const bool may_have =
        (fix.is_equipment && has_equip_skills) ||
        (fix.has_fix_level &&
         (fix.always_root || (char_level >= fix.req_level &&
                              (is_phantom || job::IsMakingSkill(fix.skill_id) ||
                               CheckSkillRoot(job, fix.skill_id)))));
    if (may_have && GetSkillLevel(character, fix.skill_id).level > 0) {
      next_skills_.push_back(fix.skill_id);
    }
  }
  for (const stat::TemporaryStatEntry& entry : temporary.entries()) {
    add(entry.reason);
  }
  values.ForEachSkill(add);
  std::ranges::sort(next_skills_);
  const auto [first, last] = std::ranges::unique(next_skills_);
  next_skills_.erase(first, last);
  if (built_ && next_skills_ == skills_) {
    return;
  }
  built_ = true;
  skills_.swap(next_skills_);
  std::array<size_t, kSkillEventCount> counts{};
  const std::vector<uint16_t>& indices = SkillHookIndices();
  for (const int32_t skill_id : skills_) {
    const SkillHookRange* range = FindSkillHookRange(skill_id);
    if (range == nullptr) {
      continue;
    }
    for (uint16_t offset = 0; offset < range->count; ++offset) {
      const uint16_t hook_index = indices[range->begin + offset];
      ++counts[std::to_underlying(table[hook_index].event)];
    }
  }
  size_t total = 0;
  std::array<size_t, kSkillEventCount> write{};
  for (size_t event = 0; event < kSkillEventCount; ++event) {
    begin_[event] = total;
    write[event] = total;
    total += counts[event];
  }
  begin_[kSkillEventCount] = total;
  hooks_.resize(total);
  for (const int32_t skill_id : skills_) {
    const SkillHookRange* range = FindSkillHookRange(skill_id);
    if (range == nullptr) {
      continue;
    }
    for (uint16_t offset = 0; offset < range->count; ++offset) {
      const uint16_t hook_index = indices[range->begin + offset];
      const size_t event = std::to_underlying(table[hook_index].event);
      hooks_[write[event]++] = hook_index;
    }
  }
}

bool SkillEventSubscriptions::Subscribes(const int32_t skill_id) const {
  return std::ranges::binary_search(skills_, skill_id);
}

std::span<const uint16_t> SkillEventSubscriptions::Get(
    const SkillEvent event) const {
  if (event >= SkillEvent::kCount) {
    return {};
  }
  const auto index = std::to_underlying(event);
  return std::span<const uint16_t>(hooks_).subspan(
      begin_[index], begin_[index + 1] - begin_[index]);
}

SkillEventHookCopy::SkillEventHookCopy(const std::span<const uint16_t> hooks)
    : count_(hooks.size()) {
  if (hooks.size() <= inline_.size()) {
    std::ranges::copy(hooks, inline_.begin());
  } else {
    spilled_.assign(hooks.begin(), hooks.end());
  }
}

std::span<const uint16_t> SkillEventHookCopy::hooks() const {
  if (count_ <= inline_.size()) {
    return std::span(inline_).first(count_);
  }
  return spilled_;
}

namespace {

std::vector<int32_t>& MigratedSkillValueSkills() {
  static std::vector<int32_t> skills;
  return skills;
}

}  // namespace

void RegisterMigratedSkillValues(const int32_t skill_id) {
  MigratedSkillValueSkills().push_back(skill_id);
}

SkillValues CopyMigratedSkillValues(const SkillValues& all) {
  SkillValues kept;
  for (const int32_t skill_id : MigratedSkillValueSkills()) {
    if (!all.Has(skill_id)) {
      continue;
    }
    for (size_t index = 0; index < kSkillValueCount; ++index) {
      std::ignore = kept.Set(skill_id, index, all.Get(skill_id, index));
    }
  }
  return kept;
}

void RegisterSkillEvent(const int32_t skill_id, const SkillEvent event,
                        const SkillEventHook hook) {
  SkillEventHooks().push_back(
      {.skill_id = skill_id, .event = event, .hook = hook, .skill = nullptr});
}

void RegisterPassiveSkillGate(const int32_t skill_id,
                              const PassiveSkillGate gate) {
  PassiveSkillGates().push_back({.skill_id = skill_id, .gate = gate});
}

bool FreezeSkillEvents() {
  std::vector<SkillEventEntry>& hooks = SkillEventHooks();
  std::ranges::stable_sort(hooks, {}, [](const SkillEventEntry& entry) {
    return std::pair(entry.event, entry.skill_id);
  });
  bool valid = true;
  if (hooks.size() > std::numeric_limits<uint16_t>::max()) {
    util::LogError("[Skill] {} skill event hooks do not fit a u16 index",
                   hooks.size());
    valid = false;
  }
  std::array<size_t, kSkillEventCount> per_event{};
  for (size_t i = 0; i < hooks.size(); ++i) {
    SkillEventEntry& entry = hooks[i];
    if (entry.event >= SkillEvent::kCount) {
      util::LogError("[Skill] skill {} has a hook on an unknown event",
                     entry.skill_id);
      valid = false;
      continue;
    }
    ++per_event[std::to_underlying(entry.event)];
    if (i > 0 && hooks[i - 1].event == entry.event &&
        hooks[i - 1].skill_id == entry.skill_id) {
      util::LogError("[Skill] skill {} has two {} hooks", entry.skill_id,
                     SkillEventName(entry.event));
      valid = false;
    }
    entry.skill = wz::SkillInfo::Get().GetSkill(entry.skill_id);
    if (entry.skill == nullptr) {
      util::LogError("[Skill] {} hook for skill {}, which Skill.wz lacks",
                     SkillEventName(entry.event), entry.skill_id);
      valid = false;
    }
  }
  hooks.shrink_to_fit();
  std::vector<std::pair<int32_t, uint16_t>> by_skill;
  by_skill.reserve(hooks.size());
  for (size_t i = 0; i < hooks.size(); ++i) {
    by_skill.emplace_back(hooks[i].skill_id, static_cast<uint16_t>(i));
  }
  std::ranges::stable_sort(by_skill, {}, &std::pair<int32_t, uint16_t>::first);
  std::vector<SkillHookRange>& ranges = SkillHookRanges();
  std::vector<uint16_t>& indices = SkillHookIndices();
  ranges.clear();
  indices.clear();
  indices.reserve(by_skill.size());
  for (size_t i = 0; i < by_skill.size();) {
    const int32_t skill_id = by_skill[i].first;
    const auto begin = static_cast<uint16_t>(indices.size());
    while (i < by_skill.size() && by_skill[i].first == skill_id) {
      indices.push_back(by_skill[i].second);
      ++i;
    }
    ranges.push_back({.skill_id = skill_id,
                      .begin = begin,
                      .count = static_cast<uint16_t>(indices.size() - begin)});
  }
  ranges.shrink_to_fit();
  indices.shrink_to_fit();
  std::vector<FixLevelHookSkill>& fix_level_skills = FixLevelHookSkills();
  fix_level_skills.clear();
  for (const SkillHookRange& range : ranges) {
    const int32_t skill_id = range.skill_id;
    const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
    if (entry != nullptr &&
        (entry->fix_level() > 0 || IsEquipmentSkill(skill_id))) {
      const int32_t root = GetSkillRoot(skill_id);
      fix_level_skills.push_back(
          {.skill_id = skill_id,
           .req_level = entry->req_level(),
           .has_fix_level = entry->fix_level() > 0,
           .always_root = root == 0 || job::IsBeginnerJob(root) || root >= 8000,
           .is_equipment = IsEquipmentSkill(skill_id)});
    }
  }
  fix_level_skills.shrink_to_fit();
  std::string counts;
  for (size_t index = 0; index < kSkillEventCount; ++index) {
    counts += std::format("{}{} {}", index == 0 ? "" : ", ",
                          SkillEventName(static_cast<SkillEvent>(index)),
                          per_event[index]);
  }
  util::LogInfo("[Skill] {} skill event hooks over {} skills: {}", hooks.size(),
                ranges.size(), counts);

  std::vector<PassiveSkillGateEntry>& gates = PassiveSkillGates();
  std::ranges::stable_sort(gates, {}, &PassiveSkillGateEntry::skill_id);
  for (size_t i = 0; i < gates.size(); ++i) {
    const int32_t skill_id = gates[i].skill_id;
    if (i > 0 && gates[i - 1].skill_id == skill_id) {
      util::LogError("[Skill] skill {} has two passive skill gates", skill_id);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
      util::LogError(
          "[Skill] passive skill gate for skill {}, which "
          "Skill.wz lacks",
          skill_id);
      valid = false;
    }
  }
  gates.shrink_to_fit();
  util::LogInfo("[Skill] {} passive skill gates registered", gates.size());
  return valid;
}

PassiveSkillGate FindPassiveSkillGate(const int32_t skill_id) {
  const std::vector<PassiveSkillGateEntry>& gates = PassiveSkillGates();
  const auto found = std::ranges::lower_bound(gates, skill_id, {},
                                              &PassiveSkillGateEntry::skill_id);
  return found != gates.end() && found->skill_id == skill_id ? found->gate
                                                             : nullptr;
}

bool HasSkillEvent(const int32_t skill_id, const SkillEvent event) {
  const std::vector<SkillEventEntry>& hooks = SkillEventHooks();
  const auto found = std::ranges::lower_bound(
      hooks, std::pair(event, skill_id), {}, [](const SkillEventEntry& entry) {
        return std::pair(entry.event, entry.skill_id);
      });
  return found != hooks.end() && found->event == event &&
         found->skill_id == skill_id;
}

bool HasSkillEvents(const int32_t skill_id) {
  return FindSkillHookRange(skill_id) != nullptr;
}

int32_t SkillEventHookSkill(const uint16_t hook) {
  const std::vector<SkillEventEntry>& hooks = SkillEventHooks();
  return hook < hooks.size() ? hooks[hook].skill_id : 0;
}

SkillEvent SkillEventHookEvent(const uint16_t hook) {
  const std::vector<SkillEventEntry>& hooks = SkillEventHooks();
  return hook < hooks.size() ? hooks[hook].event : SkillEvent::kCount;
}

void RunSkillEvents(user::User& user, const SkillEvent event,
                    SkillEventData& data) {
  RunSkillEvents(user, event, data, user.skills().skill_events().Get(event));
}

void RunSkillEvents(user::User& user, const SkillEvent event,
                    SkillEventData& data,
                    const std::span<const uint16_t> hooks) {
  if (hooks.empty()) {
    return;
  }
  if (skill_event_depth >= kMaxSkillEventDepth) {
    util::LogWarn("[Skill] {} for character {} skipped: hooks nested {} deep",
                  SkillEventName(event), user.character_id(),
                  skill_event_depth);
    return;
  }
  const SkillEventHookCopy run(hooks);
  const std::vector<SkillEventEntry>& table = SkillEventHooks();
  const DepthGuard depth;
  for (const uint16_t index : run.hooks()) {
    if (index >= table.size()) {
      continue;
    }
    const SkillEventEntry& entry = table[index];
    if (entry.event != event || (data.subject_skill_id != 0 &&
                                 entry.skill_id != data.subject_skill_id)) {
      continue;
    }
    const int32_t level = user.skills().GetLearnedSkill(entry.skill_id).level;
    entry.hook(user, *entry.skill, level, data);
    if ((event == SkillEvent::kHit && data.hit.prevented) ||
        (event == SkillEvent::kDiseaseIncoming &&
         data.disease_incoming.prevented)) {
      break;
    }
  }
}

TemporaryStatEndWatch::TemporaryStatEndWatch(
    const SkillEventSubscriptions& subscriptions,
    const stat::TemporaryStats& temporary)
    : hooks_(subscriptions.Get(SkillEvent::kTemporaryStatEnded)) {
  if (!subscriptions.Get(SkillEvent::kDiseaseEnded).empty()) {
    disease_count_ = static_cast<size_t>(
        std::ranges::count_if(temporary.entries(), mob::IsMobDiseaseEntry));
  }
  for (const uint16_t hook : hooks_.hooks()) {
    const int32_t skill_id = SkillEventHookSkill(hook);
    for (const stat::TemporaryStatEntry& entry : temporary.entries()) {
      if (entry.reason != skill_id) {
        continue;
      }
      if (entry_count_ == entries_.size()) {
        util::LogWarn("[Skill] skill {} holds more than {} temporary stats",
                      skill_id, entries_.size());
        break;
      }
      entries_[entry_count_++] = entry;
    }
  }
}

void TemporaryStatEndWatch::Fire(user::User& user,
                                 const TemporaryStatEndReason reason) const {
  FireReasonsEnded(user, reason);
  if (disease_count_ > 0 &&
      std::cmp_less(
          std::ranges::count_if(user.buffs().temporary_stats().entries(),
                                mob::IsMobDiseaseEntry),
          disease_count_)) {
    SkillEventData data;
    RunSkillEvents(user, SkillEvent::kDiseaseEnded, data);
  }
}

void TemporaryStatEndWatch::FireReasonsEnded(
    user::User& user, const TemporaryStatEndReason reason) const {
  if (entry_count_ == 0) {
    return;
  }
  std::array<stat::TemporaryStatEntry, kMaxEndedTemporaryStats> ended{};
  const std::span<const stat::TemporaryStatEntry> captured =
      std::span(entries_).first(entry_count_);
  for (size_t i = 0; i < captured.size(); ++i) {
    const int32_t skill_id = captured[i].reason;
    const bool first = std::ranges::none_of(
        captured.first(i), [skill_id](const stat::TemporaryStatEntry& entry) {
          return entry.reason == skill_id;
        });
    if (!first) {
      continue;
    }
    size_t count = 0;
    for (const stat::TemporaryStatEntry& entry : captured.subspan(i)) {
      if (entry.reason == skill_id &&
          !std::ranges::any_of(user.buffs().temporary_stats().entries(),
                               [&entry](const stat::TemporaryStatEntry& held) {
                                 return held.stat == entry.stat &&
                                        held.reason == entry.reason;
                               })) {
        ended[count++] = entry;
      }
    }
    if (count == 0) {
      continue;
    }
    SkillEventData data;
    data.subject_skill_id = skill_id;
    data.temporary_stat_ended = {
        .entries =
            std::span<const stat::TemporaryStatEntry>(ended).first(count),
        .reason = reason};
    RunSkillEvents(user, SkillEvent::kTemporaryStatEnded, data, hooks_.hooks());
  }
}
}  // namespace lonems::game::skill
