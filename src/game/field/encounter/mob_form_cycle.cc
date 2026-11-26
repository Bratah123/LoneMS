#include "game/field/encounter/mob_form_cycle.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/field/encounter/boss_forms.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_config.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {
namespace {

constexpr int64_t kFormCyclePercent = 100;

[[nodiscard]] const wz::MobTemplate* FormCycleTemplate(
    const int32_t template_id) {
  return template_id != 0 ? wz::MobInfo::Get().GetMobTemplate(template_id)
                          : nullptr;
}

[[nodiscard]] const wz::MobTransInfo* FormCycleTrans(
    const int32_t template_id) {
  const wz::MobTemplate* mob = FormCycleTemplate(template_id);
  return mob != nullptr ? mob->trans() : nullptr;
}

[[nodiscard]] bool FormCycleWindowHolds(const wz::MobTransInfo& trans,
                                        const int64_t hp,
                                        const int64_t max_hp) {
  if (max_hp <= 0) {
    return false;
  }
  const int64_t scaled = hp * kFormCyclePercent;
  return scaled > int64_t{trans.hp_trigger_off} * max_hp &&
         scaled <= int64_t{trans.hp_trigger_on} * max_hp;
}

[[nodiscard]] std::chrono::milliseconds FormCycleLeaveDelay(
    const wz::MobTemplate* mob) {
  const int32_t duration = mob != nullptr ? mob->transform_duration() : 0;
  return duration > 0 ? std::chrono::milliseconds(duration)
                      : constants::kFormSwapFallbackMs;
}

[[nodiscard]] std::chrono::milliseconds FormCycleAppearLength(
    const wz::MobTemplate* mob, const mob::MobAppearType appear) {
  if (mob == nullptr || appear != mob::MobAppearType::kRegen) {
    return std::chrono::milliseconds{};
  }
  return std::chrono::milliseconds(std::max(mob->regen_duration(), 0));
}

[[nodiscard]] std::chrono::seconds FormCycleHomeGap(
    const wz::MobTransInfo* trans) {
  if (trans == nullptr) {
    return std::chrono::seconds{};
  }
  return std::chrono::seconds(std::max(trans->cooltime_s - trans->time_s, 0));
}

[[nodiscard]] size_t FormCyclePick(util::Rng* rng, const size_t count) {
  if (rng == nullptr || count <= 1) {
    return 0;
  }
  return static_cast<size_t>(
      rng->NextInt(0, static_cast<int32_t>(count) - 1));
}

}

MobFormCycle::MobFormCycle(const std::span<const int32_t> forms) {
  for (const int32_t form : forms) {
    if (form_count_ == forms_.size()) {
      break;
    }
    if (form != 0 && !IsForm(form)) {
      forms_[form_count_++] = form;
    }
  }
}

bool MobFormCycle::Begin(EncounterContext& context, const size_t body,
                         const int32_t field_id, const int32_t home_template,
                         const int32_t x, const int32_t y,
                         const mob::MobAppearType appear, const int64_t hp,
                         const FieldClock::time_point next_transform) {
  const wz::MobTemplate* home = FormCycleTemplate(home_template);
  if (body >= bodies_.size() || home == nullptr) {
    return false;
  }
  FormBody& slot = bodies_[body];
  slot = FormBody{};
  slot.used = true;
  slot.field_id = field_id;
  slot.home_template = home_template;
  slot.live_template = home_template;
  slot.max_hp = MobFullHp(*home);
  slot.hp = std::clamp<int64_t>(hp, 1, std::max<int64_t>(slot.max_hp, 1));
  slot.x = x;
  slot.y = y;
  slot.next_transform = next_transform;
  SetPending(body, home_template, appear, slot.hp, context.now());
  QueuePending(context, body);
  return slot.pending.queued;
}

size_t MobFormCycle::Replace(EncounterContext& context, const size_t source,
                             const std::span<const int32_t> homes,
                             const int64_t hp,
                             const mob::MobAppearType appear) {
  if (source >= bodies_.size() || homes.empty() ||
      homes.size() > bodies_.size() || !bodies_[source].used) {
    return 0;
  }
  const FieldClock::time_point now = context.now();
  FormBody& from = bodies_[source];
  const int32_t field_id = from.field_id;
  int32_t x = from.x;
  int32_t y = from.y;
  std::chrono::milliseconds delay{};
  if (from.live != 0) {
    const std::optional<mob::MobView> view =
        context.GetMob(field_id, from.live);
    if (!view || !view->alive) {
      return 0;
    }
    from.leaving = from.live;
    if (!context.RemoveMob(field_id, from.live, mob::MobLeaveType::kRemove)) {
      from.leaving = 0;
      return 0;
    }
    x = view->x;
    y = view->y;
    delay = FormCycleLeaveDelay(FormCycleTemplate(from.live_template));
    from.live = 0;
  }
  size_t placed = 0;
  for (size_t index = 0; index < homes.size(); ++index) {
    const wz::MobTemplate* home = FormCycleTemplate(homes[index]);
    if (home == nullptr) {
      continue;
    }
    FormBody& slot = bodies_[index];
    const ObjectId leaving = slot.leaving;
    const ObjectId departed = slot.departed;
    slot = FormBody{};
    slot.leaving = leaving;
    slot.departed = departed;
    slot.used = true;
    slot.field_id = field_id;
    slot.home_template = homes[index];
    slot.live_template = homes[index];
    slot.max_hp = MobFullHp(*home);
    slot.hp = std::clamp<int64_t>(hp, 1, std::max<int64_t>(slot.max_hp, 1));
    slot.x = x;
    slot.y = y;
    slot.next_transform = now + delay + FormCycleAppearLength(home, appear) +
                          FormCycleHomeGap(home->trans());
    SetPending(index, homes[index], appear, slot.hp, now + delay);
    ++placed;
  }
  if (placed == bodies_.size()) {
    bodies_[0].partner = 1;
    bodies_[1].partner = 0;
  }
  Pump(context, now);
  return placed;
}

bool MobFormCycle::Revive(EncounterContext& context, const size_t body,
                          const int32_t template_id, const int64_t hp,
                          const FieldClock::time_point next_transform,
                          const FieldClock::time_point return_at) {
  const wz::MobTemplate* mob = FormCycleTemplate(template_id);
  if (body >= bodies_.size() || mob == nullptr || !bodies_[body].used ||
      !bodies_[body].dead) {
    return false;
  }
  FormBody& slot = bodies_[body];
  slot.dead = false;
  slot.live_template = template_id;
  slot.max_hp = MobFullHp(*mob);
  slot.hp = std::clamp<int64_t>(hp, 1, std::max<int64_t>(slot.max_hp, 1));
  slot.next_transform = next_transform;
  slot.return_at = return_at;
  slot.step_forced = false;
  slot.step_deadline = FieldClock::time_point::max();
  slot.retry_at = FieldClock::time_point::min();
  SetPending(body, template_id, mob::MobAppearType::kRegen, slot.hp,
             context.now());
  QueuePending(context, body);
  return true;
}

void MobFormCycle::SetStepForced(const size_t body, const bool forced) {
  if (body < bodies_.size()) {
    bodies_[body].step_forced = forced;
  }
}

void MobFormCycle::Stop() {
  for (FormBody& slot : bodies_) {
    slot.pending = FormPendingSpawn{};
  }
}

FormSpawnResult MobFormCycle::OnSpawn(EncounterContext& context,
                                      const mob::Mob& mob,
                                      const int32_t field_id) {
  const int32_t template_id = mob.template_id();
  if (!IsForm(template_id) ||
      std::ranges::none_of(bodies_, [field_id](const FormBody& slot) {
        return slot.used && slot.field_id == field_id;
      })) {
    return FormSpawnResult{};
  }
  std::optional<size_t> chosen;
  for (size_t index = 0; index < bodies_.size(); ++index) {
    const FormBody& slot = bodies_[index];
    if (!slot.used || slot.field_id != field_id || !slot.pending.active ||
        !slot.pending.queued || slot.pending.template_id != template_id) {
      continue;
    }
    if (!chosen || slot.pending.order < bodies_[*chosen].pending.order) {
      chosen = index;
    }
  }
  if (!chosen) {
    if (!context.RemoveMob(field_id, mob.object_id(),
                           mob::MobLeaveType::kNoAnimation)) {
      util::LogWarn("[Instance {}] form cycle: removal of extra form {} not "
                    "queued",
                    context.instance_id(), mob.object_id());
    }
    util::LogWarn("[Instance {}] form cycle: form {} spawned as object {} "
                  "with no body expecting it, removed",
                  context.instance_id(), template_id, mob.object_id());
    return FormSpawnResult{.bind = FormSpawnBind::kRemoved, .body = 0};
  }
  FormBody& slot = bodies_[*chosen];
  const FormPendingSpawn pending = slot.pending;
  slot.pending = FormPendingSpawn{};
  slot.live = mob.object_id();
  slot.live_template = template_id;
  slot.x = mob.x();
  slot.y = mob.y();
  slot.max_hp = std::max<int64_t>(mob.max_hp(), 1);
  slot.hp = std::clamp<int64_t>(pending.hp, 1, slot.max_hp);
  if (mob.hp() != slot.hp &&
      !context.SetMobHp(field_id, slot.live, slot.hp, 0, false)) {
    util::LogWarn("[Instance {}] form cycle: HP {} of form {} not queued",
                  context.instance_id(), slot.hp, slot.live);
  }
  const FieldClock::time_point now = context.now();
  slot.active_at =
      now + FormCycleAppearLength(FormCycleTemplate(template_id),
                                  pending.appear);
  slot.transformed = template_id != slot.home_template;
  if (!slot.transformed) {
    slot.return_at = FieldClock::time_point::max();
  } else if (slot.return_at == FieldClock::time_point::max()) {
    const wz::MobTransInfo* home = FormCycleTrans(slot.home_template);
    slot.return_at =
        now + std::chrono::seconds(home != nullptr ? home->time_s : 0);
  }
  slot.step_deadline = FieldClock::time_point::max();
  slot.retry_at = FieldClock::time_point::min();
  return FormSpawnResult{.bind = FormSpawnBind::kBound, .body = *chosen};
}

void MobFormCycle::OnDamaged(const mob::Mob& mob, const int32_t field_id) {
  OnHealed(mob, field_id);
}

void MobFormCycle::OnHealed(const mob::Mob& mob, const int32_t field_id) {
  const std::optional<size_t> body = FindLive(mob.object_id(), field_id);
  if (!body) {
    return;
  }
  FormBody& slot = bodies_[*body];
  slot.hp = mob.hp();
  slot.max_hp = std::max<int64_t>(mob.max_hp(), 1);
  slot.x = mob.x();
  slot.y = mob.y();
}

std::optional<size_t> MobFormCycle::OnDie(const mob::Mob& mob,
                                          const int32_t field_id) {
  const std::optional<size_t> body = FindLive(mob.object_id(), field_id);
  if (!body) {
    return std::nullopt;
  }
  FormBody& slot = bodies_[*body];
  slot.dead = true;
  slot.departed = slot.live;
  slot.live = 0;
  slot.hp = 0;
  slot.x = mob.x();
  slot.y = mob.y();
  slot.pending = FormPendingSpawn{};
  slot.step_forced = false;
  slot.step_deadline = FieldClock::time_point::max();
  return body;
}

FormRemovalResult MobFormCycle::OnRemoved(const ObjectId mob_id,
                                          const int32_t field_id) {
  if (mob_id == 0) {
    return FormRemovalResult{};
  }
  for (size_t index = 0; index < bodies_.size(); ++index) {
    FormBody& slot = bodies_[index];
    if (!slot.used || slot.field_id != field_id) {
      continue;
    }
    if (mob_id == slot.leaving) {
      slot.leaving = 0;
      return FormRemovalResult{.removal = FormRemoval::kDeparted,
                               .body = index};
    }
    if (mob_id == slot.departed) {
      slot.departed = 0;
      return FormRemovalResult{.removal = FormRemoval::kDeparted,
                               .body = index};
    }
  }
  const std::optional<size_t> body = FindLive(mob_id, field_id);
  if (!body) {
    return FormRemovalResult{};
  }
  FormBody& slot = bodies_[*body];
  slot.live = 0;
  slot.dead = true;
  slot.pending = FormPendingSpawn{};
  return FormRemovalResult{.removal = FormRemoval::kLiveLost, .body = *body};
}

void MobFormCycle::Pump(EncounterContext& context,
                        const FieldClock::time_point now) {
  for (size_t index = 0; index < bodies_.size(); ++index) {
    FormBody& slot = bodies_[index];
    if (!slot.used || !slot.pending.active) {
      continue;
    }
    if (!slot.pending.queued) {
      if (now >= slot.pending.spawn_at) {
        QueuePending(context, index);
      }
      continue;
    }
    if (now >= slot.pending.bind_by) {
      util::LogWarn("[Instance {}] form cycle: form {} never appeared, "
                    "spawned again",
                    context.instance_id(), slot.pending.template_id);
      slot.pending.queued = false;
      QueuePending(context, index);
    }
  }
}

FormStep MobFormCycle::Due(EncounterContext& context, const size_t body,
                           const FieldClock::time_point now) {
  if (body >= bodies_.size()) {
    return FormStep::kNone;
  }
  FormBody& slot = bodies_[body];
  if (!slot.used || slot.dead || slot.live == 0 || now < slot.active_at ||
      now < slot.retry_at) {
    return FormStep::kNone;
  }
  const wz::MobTransInfo* home = FormCycleTrans(slot.home_template);
  const bool timed = slot.transformed
                         ? now >= slot.return_at
                         : slot.step_forced || now >= slot.next_transform;
  if (home == nullptr || !timed) {
    slot.step_deadline = FieldClock::time_point::max();
    return FormStep::kNone;
  }
  const std::optional<mob::MobView> view =
      context.GetMob(slot.field_id, slot.live);
  if (!view || !view->alive) {
    return FormStep::kNone;
  }
  slot.hp = view->hp;
  slot.max_hp = std::max<int64_t>(view->max_hp, 1);
  if (!slot.transformed && !slot.step_forced &&
      !FormCycleWindowHolds(*home, slot.hp, slot.max_hp)) {
    slot.step_deadline = FieldClock::time_point::max();
    return FormStep::kNone;
  }
  if (slot.step_deadline == FieldClock::time_point::max()) {
    const wz::MobTemplate* live = FormCycleTemplate(slot.live_template);
    slot.step_deadline =
        now + (live != nullptr ? BossFormLongestAction(*live)
                               : std::chrono::milliseconds{});
  }
  if (!BossFormStepReady(*view, now, slot.step_deadline,
                         constants::kFormStepDeferMs, slot.retry_at)) {
    return FormStep::kNone;
  }
  return slot.transformed ? FormStep::kReturn : FormStep::kTransform;
}

std::optional<FormStepResult> MobFormCycle::Step(EncounterContext& context,
                                                 const size_t body,
                                                 const FormStep step,
                                                 util::Rng* rng) {
  if (step == FormStep::kNone || body >= bodies_.size()) {
    return std::nullopt;
  }
  FormBody& slot = bodies_[body];
  if (!slot.used || slot.dead || slot.live == 0) {
    return std::nullopt;
  }
  const FieldClock::time_point now = context.now();
  const std::optional<mob::MobView> view =
      context.GetMob(slot.field_id, slot.live);
  const std::optional<int32_t> target = PickTarget(body, step, rng);
  if (!view || !view->alive || !target) {
    return std::nullopt;
  }
  const wz::MobTransInfo* live_trans = FormCycleTrans(slot.live_template);
  const bool partner_steps = PartnerSteps(
      context, body, live_trans != nullptr ? live_trans->with_mob : 0, now);
  FormStepResult result{.body = body,
                        .from_template = slot.live_template,
                        .to_template = *target,
                        .hp = view->hp,
                        .max_hp = view->max_hp};
  if (!LeaveInto(context, body, *target, *view)) {
    slot.retry_at = now + constants::kFormStepDeferMs;
    return std::nullopt;
  }
  StartStepTimers(body, step, now);
  if (partner_steps) {
    const auto partner = static_cast<size_t>(slot.partner);
    const FormStep partner_step =
        bodies_[partner].transformed ? FormStep::kReturn : FormStep::kTransform;
    const std::optional<mob::MobView> partner_view =
        context.GetMob(bodies_[partner].field_id, bodies_[partner].live);
    const std::optional<int32_t> partner_target =
        PickTarget(partner, partner_step, rng);
    result.partner_from = bodies_[partner].live_template;
    if (partner_view && partner_view->alive && partner_target &&
        LeaveInto(context, partner, *partner_target, *partner_view)) {
      StartStepTimers(partner, partner_step, now);
      result.partner_stepped = true;
      result.partner_to = *partner_target;
    }
  }
  result.hats = CastHats(context, slot.field_id, slot.home_template);
  return result;
}

size_t MobFormCycle::CastHats(EncounterContext& context,
                              const int32_t field_id,
                              const int32_t home_template) {
  const wz::MobTransInfo* trans = FormCycleTrans(home_template);
  if (trans == nullptr || trans->skill_count == 0) {
    return 0;
  }
  const std::span<const wz::MobSkillRef> hats = trans->skill_list();
  std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
  const size_t count = context.FindUsers(field_id, users);
  util::Rng* rng = context.rng();
  size_t applied = 0;
  for (const EncounterUserView& user : std::span(users).first(count)) {
    const wz::MobSkillRef& hat = hats[FormCyclePick(rng, hats.size())];
    const wz::MobSkillLevelData* data =
        mob::GetUsableDiseaseLevel(hat.skill, hat.level);
    if (data == nullptr) {
      continue;
    }
    if (context.ApplyUserDisease(field_id, user.character_id, hat.skill,
                                 hat.level, data->ignore_resist != 0, false)) {
      ++applied;
    }
  }
  return applied;
}

bool MobFormCycle::IsForm(const int32_t template_id) const {
  return template_id != 0 &&
         std::ranges::contains(std::span(forms_).first(form_count_),
                               template_id);
}

bool MobFormCycle::IsLeaving(const ObjectId mob_id) const {
  return mob_id != 0 &&
         std::ranges::any_of(bodies_, [mob_id](const FormBody& slot) {
           return slot.used && slot.leaving == mob_id;
         });
}

bool MobFormCycle::InGap() const {
  return std::ranges::any_of(bodies_, [](const FormBody& slot) {
    return slot.used && !slot.dead && slot.live == 0;
  });
}

bool MobFormCycle::AllDead() const {
  return std::ranges::all_of(bodies_, [](const FormBody& slot) {
    return !slot.used || slot.dead;
  });
}

std::optional<size_t> MobFormCycle::FindLive(const ObjectId mob_id,
                                             const int32_t field_id) const {
  if (mob_id == 0) {
    return std::nullopt;
  }
  for (size_t index = 0; index < bodies_.size(); ++index) {
    const FormBody& slot = bodies_[index];
    if (slot.used && slot.field_id == field_id && slot.live == mob_id) {
      return index;
    }
  }
  return std::nullopt;
}

int64_t MobFormCycle::CurrentHp(const EncounterContext& context,
                                const size_t body) const {
  if (body >= bodies_.size()) {
    return 0;
  }
  const FormBody& slot = bodies_[body];
  if (slot.live != 0) {
    if (const std::optional<mob::MobView> view =
            context.GetMob(slot.field_id, slot.live);
        view && view->alive) {
      return view->hp;
    }
  }
  return slot.hp;
}

FieldClock::time_point MobFormCycle::NextWake() const {
  FieldClock::time_point wake = FieldClock::time_point::max();
  for (const FormBody& slot : bodies_) {
    if (!slot.used || slot.dead) {
      continue;
    }
    if (slot.pending.active) {
      wake = std::min(wake, slot.pending.queued ? slot.pending.bind_by
                                                : slot.pending.spawn_at);
    }
    const wz::MobTransInfo* home = FormCycleTrans(slot.home_template);
    if (slot.live == 0 || home == nullptr) {
      continue;
    }
    FieldClock::time_point at = FieldClock::time_point::max();
    if (slot.transformed) {
      at = slot.return_at;
    } else if (slot.step_forced) {
      at = FieldClock::time_point::min();
    } else if (FormCycleWindowHolds(*home, slot.hp, slot.max_hp)) {
      at = slot.next_transform;
    }
    if (at != FieldClock::time_point::max()) {
      wake = std::min(wake, std::max({at, slot.active_at, slot.retry_at}));
    }
  }
  return wake;
}

bool MobFormCycle::LeaveInto(EncounterContext& context, const size_t body,
                             const int32_t target, const mob::MobView& view) {
  FormBody& slot = bodies_[body];
  const wz::MobTemplate* old = FormCycleTemplate(slot.live_template);
  const ObjectId previous_leaving = slot.leaving;
  slot.leaving = slot.live;
  if (!context.RemoveMob(slot.field_id, slot.live,
                         mob::MobLeaveType::kRemove)) {
    slot.leaving = previous_leaving;
    return false;
  }
  slot.live = 0;
  slot.max_hp = std::max<int64_t>(view.max_hp, 1);
  slot.hp = std::clamp<int64_t>(view.hp, 1, slot.max_hp);
  slot.x = view.x;
  slot.y = view.y;
  slot.live_template = target;
  slot.step_deadline = FieldClock::time_point::max();
  slot.retry_at = FieldClock::time_point::min();
  SetPending(body, target, mob::MobAppearType::kRegen, slot.hp,
             context.now() + FormCycleLeaveDelay(old));
  return true;
}

void MobFormCycle::SetPending(const size_t body, const int32_t template_id,
                              const mob::MobAppearType appear,
                              const int64_t hp,
                              const FieldClock::time_point spawn_at) {
  bodies_[body].pending = FormPendingSpawn{.template_id = template_id,
                                           .appear = appear,
                                           .hp = hp,
                                           .spawn_at = spawn_at,
                                           .order = ++next_order_,
                                           .queued = false,
                                           .active = true};
}

void MobFormCycle::QueuePending(EncounterContext& context, const size_t body) {
  FormBody& slot = bodies_[body];
  FormPendingSpawn& pending = slot.pending;
  const std::optional<FieldClock::time_point> bind_by =
      QueueBossFormSpawn(context, slot.field_id, pending.template_id, slot.x,
                         slot.y, pending.appear,
                         std::max<int64_t>(pending.hp, 1));
  if (bind_by) {
    pending.queued = true;
    pending.bind_by = *bind_by;
    return;
  }
  pending.queued = false;
  pending.spawn_at = context.now() + constants::kFormStepDeferMs;
  util::LogWarn("[Instance {}] form cycle: spawn of form {} at ({}, {}) not "
                "queued, retried",
                context.instance_id(), pending.template_id, slot.x, slot.y);
}

void MobFormCycle::StartStepTimers(const size_t body, const FormStep step,
                                   const FieldClock::time_point now) {
  FormBody& slot = bodies_[body];
  const wz::MobTransInfo* home = FormCycleTrans(slot.home_template);
  if (step == FormStep::kTransform) {
    slot.transformed = true;
    slot.return_at =
        now + std::chrono::seconds(home != nullptr ? home->time_s : 0);
    slot.next_transform =
        now + std::chrono::seconds(home != nullptr ? home->cooltime_s : 0);
    return;
  }
  slot.transformed = false;
  slot.return_at = FieldClock::time_point::max();
}

bool MobFormCycle::PartnerSteps(const EncounterContext& context,
                                const size_t body, const int32_t with_mob,
                                const FieldClock::time_point now) const {
  const int32_t partner = bodies_[body].partner;
  if (with_mob == 0 || partner < 0 ||
      std::cmp_greater_equal(partner, bodies_.size())) {
    return false;
  }
  const FormBody& slot = bodies_[static_cast<size_t>(partner)];
  if (!slot.used || slot.dead || slot.live == 0 ||
      slot.live_template != with_mob || now < slot.active_at) {
    return false;
  }
  const std::optional<mob::MobView> view =
      context.GetMob(slot.field_id, slot.live);
  return view && view->alive && !IsBossFormBusy(*view) &&
         view->attack_shown_until <= now;
}

std::optional<int32_t> MobFormCycle::PickTarget(const size_t body,
                                                const FormStep step,
                                                util::Rng* rng) const {
  const FormBody& slot = bodies_[body];
  if (step == FormStep::kReturn) {
    return slot.home_template;
  }
  const wz::MobTransInfo* trans = FormCycleTrans(slot.live_template);
  if (trans == nullptr || trans->target_count == 0) {
    return std::nullopt;
  }
  const std::span<const int32_t> targets = trans->target_list();
  return targets[FormCyclePick(rng, targets.size())];
}

}
