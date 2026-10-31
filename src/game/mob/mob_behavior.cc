#include "game/mob/mob_behavior.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/mob_skill_constants.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "util/log.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

// HP thresholds are percents strictly between these
constexpr uint8_t kMinHpThreshold = 1;
constexpr uint8_t kMaxHpThreshold = 99;

struct Registration {
  int32_t template_id = 0;
  MobBehaviorFactory factory = nullptr;
  std::string_view name;
};

struct Registry {
  std::vector<Registration> entries;
  bool sorted = false;
};

Registry& GetRegistry() {
  static Registry registry;
  return registry;
}

std::atomic<size_t>& LiveBehaviors() {
  static std::atomic<size_t> count = 0;
  return count;
}

}  // namespace

bool MobActionQueue::Push(const MobAction& action) {
  if (size_ == constants::kMaxQueuedMobActions) {
    return false;
  }
  if (actions_ == nullptr) {
    actions_ = std::make_unique<ActionRing>();
  }
  ActionRing& ring = *actions_;
  ring[(head_ + size_) % ring.size()] = action;
  ++size_;
  return true;
}

std::optional<MobAction> MobActionQueue::Pop() {
  if (size_ == 0) {
    return std::nullopt;
  }
  const ActionRing& ring = *actions_;
  const MobAction action = ring[head_];
  head_ = static_cast<uint16_t>((head_ + 1) % ring.size());
  --size_;
  return action;
}

size_t MobActionQueue::Clear() {
  const size_t dropped = size_;
  head_ = 0;
  size_ = 0;
  return dropped;
}

void MobActionQueue::NoteRefused(const std::string_view behavior) {
  if (refused_ == 0) {
    refused_by_ = behavior;
  }
  ++refused_;
}

size_t MobActionQueue::TakeRefused(std::string_view& behavior) {
  const size_t refused = refused_;
  behavior = refused_by_;
  refused_ = 0;
  refused_by_ = {};
  return refused;
}

MobBehavior::MobBehavior(const wz::MobTemplate& mob_template)
    : template_(&mob_template) {
  LiveBehaviors().fetch_add(1, std::memory_order_relaxed);
}

MobBehavior::~MobBehavior() {
  LiveBehaviors().fetch_sub(1, std::memory_order_relaxed);
}

bool MobBehavior::valid() const { return slots_valid_ && thresholds_valid_; }

size_t MobBehavior::LiveCount() {
  return LiveBehaviors().load(std::memory_order_relaxed);
}

void MobBehavior::Wake(const Mob& self, MobBehaviorContext& context) {
  wake_at_ = MobStatClock::time_point::max();
  OnUpdate(self, context);
}

void MobBehavior::OnSpawn([[maybe_unused]] const Mob& self,
                          [[maybe_unused]] MobBehaviorContext& context) {}

void MobBehavior::OnUpdate([[maybe_unused]] const Mob& self,
                           [[maybe_unused]] MobBehaviorContext& context) {}

int64_t MobBehavior::AdjustDamage([[maybe_unused]] const Mob& self,
                                  [[maybe_unused]] MobBehaviorContext& context,
                                  [[maybe_unused]] const uint32_t attacker,
                                  const int64_t amount) {
  return amount;
}

void MobBehavior::OnDamaged([[maybe_unused]] const Mob& self,
                            [[maybe_unused]] MobBehaviorContext& context,
                            [[maybe_unused]] const MobDamagedEvent& event) {}

void MobBehavior::OnHpThreshold([[maybe_unused]] const Mob& self,
                                [[maybe_unused]] MobBehaviorContext& context,
                                [[maybe_unused]] const uint8_t threshold) {}

std::optional<MobSkillCommand> MobBehavior::PickNextSkill(
    const Mob& self, MobBehaviorContext& context,
    const MobSkillPickContext& pick) {
  return WzPickNextSkill(self, context, pick);
}

MobSkillEffectMode MobBehavior::OnSkillCast(
    [[maybe_unused]] const Mob& self,
    [[maybe_unused]] MobBehaviorContext& context,
    [[maybe_unused]] const MobSkillCast& cast) {
  return MobSkillEffectMode::kWz;
}

void MobBehavior::OnSkillEffect(
    [[maybe_unused]] const Mob& self,
    [[maybe_unused]] MobBehaviorContext& context,
    [[maybe_unused]] const MobSkillEffectResult& result) {}

void MobBehavior::OnStatusChanged([[maybe_unused]] const Mob& self,
                                  [[maybe_unused]] MobBehaviorContext& context,
                                  [[maybe_unused]] const MobStatFlags& set,
                                  [[maybe_unused]] const MobStatFlags& reset) {}

void MobBehavior::OnControllerChange(
    [[maybe_unused]] const Mob& self,
    [[maybe_unused]] MobBehaviorContext& context,
    [[maybe_unused]] const uint32_t old_controller) {}

void MobBehavior::OnUserEnter([[maybe_unused]] const Mob& self,
                              [[maybe_unused]] MobBehaviorContext& context,
                              [[maybe_unused]] const uint32_t character_id) {}

void MobBehavior::OnUserLeave([[maybe_unused]] const Mob& self,
                              [[maybe_unused]] MobBehaviorContext& context,
                              [[maybe_unused]] const uint32_t character_id) {}

void MobBehavior::OnSignal([[maybe_unused]] const Mob& self,
                           [[maybe_unused]] MobBehaviorContext& context,
                           [[maybe_unused]] const int32_t signal,
                           [[maybe_unused]] const int64_t value) {}

void MobBehavior::OnDeath([[maybe_unused]] const Mob& self,
                          [[maybe_unused]] MobBehaviorContext& context,
                          [[maybe_unused]] const MobDeathEvent& event) {}

MobReviveChoice MobBehavior::ChooseRevive(
    [[maybe_unused]] const Mob& self,
    [[maybe_unused]] MobBehaviorContext& context,
    [[maybe_unused]] const int32_t revive_template_id) {
  return MobReviveChoice::kSpawn;
}

void MobBehavior::OnAttackHitUser(const Mob& self, MobBehaviorContext& context,
                                  const MobAttackHit& hit) {
  WzOnAttackHitUser(self, context, hit);
}

// The client never reads attack disease (only Map.wz obstacles push it)
void WzOnAttackHitUser(const Mob& mob, MobBehaviorContext& context,
                       const MobAttackHit& hit) {
  const std::span<const wz::MobAttackInfo> attacks =
      mob.mob_template().attacks();
  if (hit.attack_index < 0 ||
      static_cast<size_t>(hit.attack_index) >= attacks.size()) {
    return;
  }
  const wz::MobAttackInfo& attack =
      attacks[static_cast<size_t>(hit.attack_index)];
  if (attack.disease <= 0 ||
      GetUsableDiseaseLevel(attack.disease, attack.level) == nullptr) {
    return;
  }
  static_cast<void>(context.ApplyUserDisease(
      MobUserSelector::Character(hit.character_id), attack.disease,
      attack.level));
}

std::optional<uint8_t> MobBehavior::RequireSkillSlot(const MobSkillId skill,
                                                     const uint8_t level) {
  const std::span<const wz::MobSkillInfo> skills = template_->skills();
  for (size_t index = 0; index < skills.size(); ++index) {
    if (skills[index].skill == MobSkillIdValue(skill) &&
        std::cmp_equal(skills[index].level, level) &&
        MakeMobSkillSlot(*template_, index).has_value()) {
      return static_cast<uint8_t>(index);
    }
  }
  if (slots_valid_) {
    missing_skill_ = MobSkillIdValue(skill);
    missing_level_ = level;
  }
  slots_valid_ = false;
  return std::nullopt;
}

void MobBehavior::SetHpThresholds(
    const std::initializer_list<uint8_t> thresholds) {
  hp_threshold_count_ = 0;
  if (thresholds.size() > hp_thresholds_.size()) {
    thresholds_valid_ = false;
    return;
  }
  uint8_t previous = kMaxHpThreshold + 1;
  for (const uint8_t threshold : thresholds) {
    if (threshold < kMinHpThreshold || threshold > kMaxHpThreshold ||
        threshold >= previous) {
      thresholds_valid_ = false;
    }
    previous = threshold;
    hp_thresholds_[hp_threshold_count_++] = threshold;
  }
}

void MobBehavior::WakeAt(const MobStatClock::time_point when) {
  wake_at_ = std::min(wake_at_, when);
}

void MobBehavior::ClearWake() { wake_at_ = MobStatClock::time_point::max(); }

void RegisterMobBehavior(const int32_t template_id,
                         const MobBehaviorFactory factory,
                         const std::string_view name) {
  Registry& registry = GetRegistry();
  registry.entries.push_back(Registration{
      .template_id = template_id, .factory = factory, .name = name});
  registry.sorted = false;
}

bool FreezeMobBehaviors() {
  Registry& registry = GetRegistry();
  std::ranges::stable_sort(registry.entries, {}, &Registration::template_id);
  bool ok = true;
  std::vector<Registration> kept;
  kept.reserve(registry.entries.size());
  for (const Registration& entry : registry.entries) {
    if (!kept.empty() && kept.back().template_id == entry.template_id) {
      util::LogError("[MobAI] {} is registered twice ({} and {})",
                     entry.template_id, kept.back().name, entry.name);
      ok = false;
      continue;
    }
    const wz::MobTemplate* mob_template =
        wz::MobInfo::Get().GetMobTemplate(entry.template_id);
    if (mob_template == nullptr) {
      util::LogError("[MobAI] {} registers {}, which Mob.wz lacks", entry.name,
                     entry.template_id);
      ok = false;
      continue;
    }
    const std::unique_ptr<MobBehavior> probe = entry.factory(*mob_template);
    if (probe == nullptr) {
      util::LogError("[MobAI] {} builds nothing for {}", entry.name,
                     entry.template_id);
      ok = false;
      continue;
    }
    if (!probe->slots_valid_) {
      util::LogError("[MobAI] {} needs skill ({}, {}), which {} cannot cast",
                     entry.name, probe->missing_skill_, probe->missing_level_,
                     entry.template_id);
      ok = false;
      continue;
    }
    if (!probe->thresholds_valid_) {
      util::LogError("[MobAI] {} declares bad HP thresholds for {}", entry.name,
                     entry.template_id);
      ok = false;
      continue;
    }
    kept.push_back(entry);
  }
  registry.entries = std::move(kept);
  registry.sorted = true;
  util::LogInfo("[MobAI] {} mob behaviors registered", registry.entries.size());
  return ok;
}

MobBehaviorFactory FindMobBehaviorFactory(const int32_t template_id) {
  const Registry& registry = GetRegistry();
  if (!registry.sorted) {
    const auto found = std::ranges::find(registry.entries, template_id,
                                         &Registration::template_id);
    return found == registry.entries.end() ? nullptr : found->factory;
  }
  const auto found = std::ranges::lower_bound(registry.entries, template_id, {},
                                              &Registration::template_id);
  return found == registry.entries.end() || found->template_id != template_id
             ? nullptr
             : found->factory;
}

std::unique_ptr<MobBehavior> CreateMobBehavior(
    const wz::MobTemplate& mob_template) {
  const Registry& registry = GetRegistry();
  const auto found =
      std::ranges::lower_bound(registry.entries, mob_template.template_id(), {},
                               &Registration::template_id);
  if (!registry.sorted || found == registry.entries.end() ||
      found->template_id != mob_template.template_id()) {
    return nullptr;
  }
  std::unique_ptr<MobBehavior> behavior = found->factory(mob_template);
  if (behavior == nullptr || !behavior->valid()) {
    util::LogError(
        "[MobAI] {} is not valid for {}, the mob runs the WZ "
        "default",
        found->name, mob_template.template_id());
    return nullptr;
  }
  behavior->name_ = found->name;
  return behavior;
}

}  // namespace lonems::game::mob
