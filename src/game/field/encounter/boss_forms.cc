#include "game/field/encounter/boss_forms.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {
namespace {

[[nodiscard]] bool IsBossFormLink(const wz::MobSkillInfo& entry,
                                  const wz::MobSkillLevelData& data) {
  return entry.after_dead != 0 &&
         mob::GetMobSkillFamily(entry.skill) == mob::MobSkillFamily::kSummon &&
         mob::IsFieldScriptMobSkillLevel(data) && data.link_hp != 0;
}

[[nodiscard]] mob::MobAppearType BossFormAppear(
    const wz::MobSkillLevelData& data) {
  return data.summon_effect >= 0 && std::in_range<int8_t>(data.summon_effect)
             ? static_cast<mob::MobAppearType>(data.summon_effect)
             : mob::MobAppearType::kRegen;
}

[[nodiscard]] std::chrono::milliseconds BossFormAttackChainLength(
    const std::span<const wz::MobAttackInfo> attacks, const int32_t first) {
  std::chrono::milliseconds length{};
  int32_t index = first;
  for (size_t step = 0; step < attacks.size(); ++step) {
    if (index < 0 || !std::cmp_less(index, attacks.size())) {
      break;
    }
    const wz::MobAttackInfo& attack = attacks[static_cast<size_t>(index)];
    length += mob::MobAttackShowLength(attack);
    index = attack.after_attack;
  }
  return length;
}

}

bool IsBossFormBusy(const mob::MobView& view) {
  return view.skill_pending || view.chain_queued || view.damage_sharing;
}

std::chrono::milliseconds BossFormLongestAction(const wz::MobTemplate& mob) {
  const std::span<const wz::MobAttackInfo> attacks = mob.attacks();
  std::chrono::milliseconds longest{};
  for (size_t index = 0; index < attacks.size(); ++index) {
    const std::chrono::milliseconds chain =
        BossFormAttackChainLength(attacks, static_cast<int32_t>(index));
    longest = std::max(longest, chain);
  }
  for (const wz::MobSkillInfo& entry : mob.skills()) {
    if (entry.after_dead != 0) {
      continue;
    }
    const std::chrono::milliseconds action(std::max(
        mob.skill_action_duration(mob::GetMobSkillEntryAction(entry)), 0));
    const std::chrono::milliseconds chain =
        BossFormAttackChainLength(attacks, entry.after_attack);
    longest = std::max(longest, action + chain);
  }
  return longest;
}

bool BossFormStepReady(const mob::MobView& view,
                       const FieldClock::time_point now,
                       const FieldClock::time_point deadline,
                       const std::chrono::milliseconds defer,
                       FieldClock::time_point& retry_at) {
  if (now >= deadline) {
    return true;
  }
  if (IsBossFormBusy(view)) {
    retry_at = std::min(now + defer, deadline);
    return false;
  }
  if (view.attack_shown_until > now) {
    retry_at = std::min(view.attack_shown_until, deadline);
    return false;
  }
  return true;
}

std::optional<FieldClock::time_point> QueueBossFormSpawn(
    EncounterContext& context, const int32_t field_id,
    const int32_t template_id, const int32_t x, const int32_t y,
    const mob::MobAppearType appear, const int64_t hp) {
  if (!context.SpawnMobWithHp(field_id, template_id, x, y, appear, hp)) {
    return std::nullopt;
  }
  return context.now() + constants::kBossFormBindWait;
}

std::expected<BossFormPlan, std::string> BossFormPlan::Build(
    const int32_t first_template) {
  BossFormPlan plan;
  plan.forms_[0].template_id = first_template;
  plan.count_ = 1;
  const wz::MobInfo& mobs = wz::MobInfo::Get();
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  for (size_t index = 0; index < plan.count_; ++index) {
    const int32_t template_id = plan.forms_[index].template_id;
    const wz::MobTemplate* mob = mobs.GetMobTemplate(template_id);
    if (mob == nullptr) {
      return std::unexpected(
          std::format("form {} is no Mob.wz template", template_id));
    }
    const int64_t max_hp = MobFullHp(*mob);
    if (max_hp <= 0) {
      return std::unexpected(
          std::format("form {} has no max HP", template_id));
    }
    if (index == 0) {
      plan.max_hp_ = max_hp;
    } else if (max_hp != plan.max_hp_) {
      return std::unexpected(
          std::format("form {} has max HP {}, form {} has {}", template_id,
                      max_hp, first_template, plan.max_hp_));
    }
    plan.forms_[index].longest_action = BossFormLongestAction(*mob);
    for (const wz::MobSkillInfo& entry : mob->skills()) {
      const wz::MobSkillLevelData* data =
          skills.GetMobSkillLevelData(entry.skill, entry.level);
      if (data == nullptr || !IsBossFormLink(entry, *data)) {
        continue;
      }
      if (std::expected<void, std::string> linked = plan.Link(index, entry,
                                                               *data);
          !linked) {
        return std::unexpected(std::move(linked.error()));
      }
    }
    if (plan.forms_[index].next_count == 0) {
      return std::unexpected(
          std::format("form {} names no other form", template_id));
    }
  }
  for (const BossForm& form : plan.forms()) {
    if (!form.linked) {
      return std::unexpected(std::format(
          "no form links back to form {}, the set does not close",
          form.template_id));
    }
  }
  return plan;
}

std::expected<void, std::string> BossFormPlan::Link(
    const size_t source, const wz::MobSkillInfo& entry,
    const wz::MobSkillLevelData& data) {
  const int32_t source_template = forms_[source].template_id;
  if (data.summons.size() != 1) {
    return std::unexpected(
        std::format("{}/{} of form {} summons {} mobs, not one", entry.skill,
                    entry.level, source_template, data.summons.size()));
  }
  const int32_t target = data.summons.front();
  if (target == source_template) {
    return std::unexpected(std::format("{}/{} of form {} summons itself",
                                       entry.skill, entry.level, target));
  }
  if (data.after_effect <= 0) {
    return std::unexpected(std::format("{}/{} of form {} has no afterEffect",
                                       entry.skill, entry.level,
                                       source_template));
  }
  const mob::MobAppearType appear = BossFormAppear(data);
  const std::chrono::milliseconds period =
      std::chrono::seconds(data.after_effect);
  const std::span<BossForm> known = std::span(forms_).first(count_);
  auto found = std::ranges::find(known, target, &BossForm::template_id);
  BossForm* form = found != known.end() ? &*found : nullptr;
  if (form == nullptr) {
    if (count_ == forms_.size()) {
      return std::unexpected(std::format(
          "form {} names {}, past the {} forms a plan holds", source_template,
          target, forms_.size()));
    }
    form = &forms_[count_++];
    form->template_id = target;
  }
  if (form->linked && (form->appear != appear || form->period != period)) {
    return std::unexpected(std::format(
        "form {} is summoned with two appear types or periods", target));
  }
  form->linked = true;
  form->appear = appear;
  form->period = period;
  form->skill_level = entry.level;
  BossForm& from = forms_[source];
  if (std::ranges::contains(from.links(), target)) {
    return {};
  }
  if (from.next_count == from.next.size()) {
    return std::unexpected(std::format("form {} names more than {} forms",
                                       source_template, from.next.size()));
  }
  from.next[from.next_count++] = target;
  return {};
}

const BossForm* BossFormPlan::Find(const int32_t template_id) const {
  const std::span<const BossForm> known = forms();
  const auto found = std::ranges::find(known, template_id,
                                       &BossForm::template_id);
  return template_id != 0 && found != known.end() ? &*found : nullptr;
}

bool BossForms::Start(EncounterContext& context, const int32_t field_id,
                      const int32_t x, const int32_t y) {
  const BossForm* first = plan_.Find(plan_.first_template());
  if (started_ || first == nullptr) {
    return false;
  }
  started_ = true;
  field_id_ = field_id;
  template_id_ = first->template_id;
  hp_ = plan_.max_hp();
  x_ = x;
  y_ = y;
  next_swap_ = context.now() + first->period;
  swap_deadline_ = FieldClock::time_point::max();
  QueueSpawn(context);
  return !spawn_pending_;
}

BossFormSpawn BossForms::OnSpawn(EncounterContext& context,
                                 const mob::Mob& mob, const int32_t field_id) {
  if (!started_ || field_id != field_id_ ||
      plan_.Find(mob.template_id()) == nullptr) {
    return BossFormSpawn::kNotForm;
  }
  if (!killed_ && live_ == 0 && !spawn_pending_ &&
      mob.template_id() == template_id_) {
    live_ = mob.object_id();
    bind_by_ = FieldClock::time_point::max();
    x_ = mob.x();
    y_ = mob.y();
    if (mob.hp() != hp_ &&
        !context.SetMobHp(field_id_, live_, hp_, 0, false)) {
      util::LogWarn("[Instance {}] boss forms: HP {} of form {} not queued",
                    context.instance_id(), hp_, live_);
    }
    return BossFormSpawn::kBound;
  }
  if (!context.RemoveMob(field_id, mob.object_id(),
                         mob::MobLeaveType::kNoAnimation)) {
    util::LogWarn("[Instance {}] boss forms: removal of extra form {} not "
                  "queued",
                  context.instance_id(), mob.object_id());
  }
  util::LogWarn("[Instance {}] boss forms: form {} spawned as object {} "
                "while form {} is object {}, removed",
                context.instance_id(), mob.template_id(), mob.object_id(),
                template_id_, live_);
  return BossFormSpawn::kRemoved;
}

void BossForms::CopyLive(const mob::Mob& mob, const int32_t field_id) {
  if (live_ == 0 || field_id != field_id_ || mob.object_id() != live_) {
    return;
  }
  hp_ = mob.hp();
  x_ = mob.x();
  y_ = mob.y();
}

void BossForms::OnDamaged(const mob::Mob& mob, const int32_t field_id) {
  CopyLive(mob, field_id);
}

void BossForms::OnHealed(const mob::Mob& mob, const int32_t field_id) {
  CopyLive(mob, field_id);
}

bool BossForms::Due(EncounterContext& context,
                    const FieldClock::time_point now) {
  if (!started_ || killed_) {
    return false;
  }
  if (spawn_pending_) {
    return now >= retry_at_;
  }
  if (live_ == 0 && now >= bind_by_) {
    util::LogWarn("[Instance {}] boss forms: form {} never appeared, spawned "
                  "again",
                  context.instance_id(), template_id_);
    bind_by_ = FieldClock::time_point::max();
    spawn_pending_ = true;
    retry_at_ = now;
    return true;
  }
  if (live_ == 0 || now < next_swap_) {
    return false;
  }
  const std::optional<mob::MobView> view = context.GetMob(field_id_, live_);
  if (!view || !view->alive) {
    return false;
  }
  if (swap_deadline_ == FieldClock::time_point::max()) {
    const BossForm* form = plan_.Find(template_id_);
    const std::chrono::milliseconds cap =
        form != nullptr ? form->longest_action : std::chrono::milliseconds{};
    swap_deadline_ = next_swap_ + cap;
  }
  return BossFormStepReady(*view, now, swap_deadline_,
                           constants::kBossFormDeferMs, next_swap_);
}

std::optional<BossFormSwap> BossForms::Swap(EncounterContext& context,
                                            util::Rng* rng) {
  const FieldClock::time_point now = context.now();
  if (spawn_pending_) {
    QueueSpawn(context);
    return std::nullopt;
  }
  const BossForm* form = plan_.Find(template_id_);
  const std::optional<mob::MobView> view =
      live_ != 0 ? context.GetMob(field_id_, live_) : std::nullopt;
  if (form == nullptr || form->next_count == 0 || !view || !view->alive) {
    return std::nullopt;
  }
  const std::span<const int32_t> links = form->links();
  const size_t pick =
      rng != nullptr
          ? static_cast<size_t>(
                rng->NextInt(0, static_cast<int32_t>(links.size()) - 1))
          : 0;
  const BossForm* next = plan_.Find(links[pick]);
  if (next == nullptr ||
      !context.RemoveMob(field_id_, live_, mob::MobLeaveType::kNoAnimation)) {
    next_swap_ = now + constants::kBossFormDeferMs;
    return std::nullopt;
  }
  hp_ = std::clamp<int64_t>(view->hp, 1, plan_.max_hp());
  x_ = view->x;
  y_ = view->y;
  const BossFormSwap swap{.from_template = template_id_,
                          .to_template = next->template_id,
                          .hp = hp_,
                          .max_hp = plan_.max_hp()};
  leaving_ = live_;
  live_ = 0;
  template_id_ = next->template_id;
  next_swap_ = now + next->period;
  swap_deadline_ = FieldClock::time_point::max();
  QueueSpawn(context);
  return swap;
}

bool BossForms::IsLeaving(const ObjectId mob_id) const {
  return mob_id != 0 && mob_id == leaving_;
}

void BossForms::Heal(EncounterContext& context, const int64_t amount) {
  if (!started_ || killed_ || amount <= 0) {
    return;
  }
  if (live_ != 0) {
    if (const std::optional<mob::MobView> view =
            context.GetMob(field_id_, live_);
        view && view->alive) {
      hp_ = view->hp;
    }
  }
  hp_ += std::min(amount, plan_.max_hp() - hp_);
  if (live_ != 0 && !context.SetMobHp(field_id_, live_, hp_, 0, false)) {
    util::LogWarn("[Instance {}] boss forms: heal of form {} to {} not "
                  "queued",
                  context.instance_id(), live_, hp_);
  }
}

bool BossForms::OnRemovedWithoutDeath(const ObjectId mob_id,
                                      const int32_t field_id) {
  if (mob_id == 0 || field_id != field_id_) {
    return false;
  }
  if (mob_id == leaving_) {
    leaving_ = 0;
    return false;
  }
  if (mob_id != live_) {
    return false;
  }
  live_ = 0;
  return !killed_;
}

bool BossForms::OnDie(const mob::Mob& mob, const int32_t field_id) {
  if (killed_ || live_ == 0 || field_id != field_id_ ||
      mob.object_id() != live_) {
    return false;
  }
  killed_ = true;
  hp_ = 0;
  return true;
}

FieldClock::time_point BossForms::next_wake() const {
  if (!started_ || killed_) {
    return FieldClock::time_point::max();
  }
  if (spawn_pending_) {
    return retry_at_;
  }
  return live_ != 0 ? next_swap_ : bind_by_;
}

void BossForms::QueueSpawn(EncounterContext& context) {
  const BossForm* form = plan_.Find(template_id_);
  const std::optional<FieldClock::time_point> bind_by =
      form != nullptr ? QueueBossFormSpawn(context, field_id_, template_id_,
                                           x_, y_, form->appear, hp_)
                      : std::nullopt;
  if (bind_by) {
    spawn_pending_ = false;
    retry_at_ = FieldClock::time_point::max();
    bind_by_ = *bind_by;
    return;
  }
  spawn_pending_ = true;
  retry_at_ = context.now() + constants::kBossFormDeferMs;
  util::LogWarn("[Instance {}] boss forms: spawn of form {} at ({}, {}) not "
                "queued, retried",
                context.instance_id(), template_id_, x_, y_);
}

}
