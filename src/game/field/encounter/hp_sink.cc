#include "game/field/encounter/hp_sink.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/field/encounter/encounter.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "util/log.h"

namespace lonems::game::field {

namespace {

__extension__ typedef __int128 HpSinkWideHp;  // NOLINT(modernize-use-using)

}

bool HpSink::AddPart(const int32_t template_id, const int32_t shell,
                     const int64_t max_hp) {
  if (part_count_ == parts_.size()) {
    return false;
  }
  parts_[part_count_++] =
      HpSinkPart{.template_id = template_id, .shell = shell, .max_hp = max_hp};
  return true;
}

bool HpSink::AddStage(const int32_t template_id, const int64_t max_hp) {
  if (stage_count_ == stages_.size()) {
    return false;
  }
  stages_[stage_count_++] =
      HpSinkStage{.template_id = template_id, .max_hp = max_hp};
  return true;
}

HpSinkMember HpSink::OnSpawn(const mob::Mob& mob, const int32_t field_id) {
  const int32_t template_id = mob.template_id();
  if (policy_ == HpSinkPolicy::kForwardDealt) {
    if (!FindStageIndex(template_id)) {
      return HpSinkMember::kNone;
    }
    forward_stage_ =
        EncounterMobRef{.field_id = field_id, .mob_id = mob.object_id()};
    return HpSinkMember::kStage;
  }
  if (field_id != field_id_) {
    return HpSinkMember::kNone;
  }
  if (HpSinkPart* part = FindPartByTemplate(template_id)) {
    if (!part->spawned) {
      part->spawned = true;
      part->alive = true;
      part->mob_id = mob.object_id();
      part->max_hp = mob.max_hp();
    }
    return HpSinkMember::kPart;
  }
  return FindStageIndex(template_id) ? HpSinkMember::kStage
                                     : HpSinkMember::kNone;
}

int64_t HpSink::AdjustSinkDamage(const mob::Mob& mob, const int32_t field_id,
                                 const int64_t amount,
                                 const mob::MobDamageSource source) const {
  if (policy_ == HpSinkPolicy::kSyncFromParts && field_id == field_id_ &&
      source != mob::MobDamageSource::kEncounter &&
      FindStageIndex(mob.template_id())) {
    return 0;
  }
  return amount;
}

bool HpSink::OnDamaged(EncounterContext& context, const mob::Mob& mob,
                       const int32_t field_id,
                       const mob::MobDamagedEvent& event) const {
  if (policy_ == HpSinkPolicy::kForwardDealt) {
    if (FindPartByTemplate(mob.template_id()) != nullptr) {
      ForwardToStage(context, event.dealt, event.attacker);
    }
    return false;
  }
  return field_id == field_id_ && event.dealt > 0 &&
         FindPartByMob(mob.object_id()) != nullptr;
}

bool HpSink::OnHealed(const mob::Mob& mob, const int32_t field_id,
                      const int64_t healed) const {
  return policy_ == HpSinkPolicy::kSyncFromParts && field_id == field_id_ &&
         healed > 0 &&
         (FindPartByMob(mob.object_id()) != nullptr ||
          FindStageIndex(mob.template_id()));
}

HpSinkMember HpSink::OnDie(EncounterContext& context, const mob::Mob& mob,
                           const int32_t field_id,
                           const mob::MobDeathEvent& event) {
  if (policy_ == HpSinkPolicy::kForwardDealt) {
    if (FindPartByTemplate(mob.template_id()) != nullptr) {
      ForwardToStage(context, event.dealt, event.last_hitter);
      return HpSinkMember::kPart;
    }
    if (forward_stage_ && mob.object_id() == forward_stage_->mob_id) {
      forward_stage_.reset();
      return HpSinkMember::kStage;
    }
    return HpSinkMember::kNone;
  }
  if (field_id != field_id_) {
    return HpSinkMember::kNone;
  }
  if (HpSinkPart* part = FindPartByMob(mob.object_id())) {
    part->alive = false;
    return HpSinkMember::kPart;
  }
  const std::optional<size_t> stage = FindStageIndex(mob.template_id());
  if (!stage) {
    return HpSinkMember::kNone;
  }
  if (*stage + 1 < stage_count_) {
    live_stage_ = std::max(live_stage_, *stage + 1);
    return HpSinkMember::kStage;
  }
  return HpSinkMember::kLastStage;
}

bool HpSink::AllowShellRevive(const EncounterContext& context,
                              const mob::Mob& dead, const int32_t field_id,
                              const int32_t revive_template_id) const {
  if (field_id != field_id_) {
    return true;
  }
  const HpSinkPart* part = FindPartByMob(dead.object_id());
  if (part == nullptr || revive_template_id != part->shell) {
    return true;
  }
  return RemainingPartHp(context) > 0;
}

bool HpSink::Sync(EncounterContext& context, const uint32_t attacker) {
  if (attacker != 0) {
    last_attacker_ = attacker;
  }
  const std::optional<ObjectId> stage_mob = FindLiveStage(context);
  if (!stage_mob) {
    return true;
  }
  const int64_t target = StageTarget(RemainingPartHp(context));
  if (const std::optional<mob::MobView> view =
          context.GetMob(field_id_, *stage_mob);
      !view || view->hp == target) {
    return true;
  }
  const bool final_stage = live_stage_ + 1 == stage_count_;
  if (!context.SetMobHp(field_id_, *stage_mob, target, attacker,
                        final_stage)) {
    util::LogWarn("[Instance {}] HP sink: HP sync of {} not queued, retried",
                  context.instance_id(), *stage_mob);
    sync_pending_ = true;
    pending_attacker_ = attacker;
    return false;
  }
  return true;
}

std::optional<uint32_t> HpSink::TakePendingSync() {
  if (!sync_pending_) {
    return std::nullopt;
  }
  sync_pending_ = false;
  return pending_attacker_;
}

std::optional<ObjectId> HpSink::FindLiveStage(
    const EncounterContext& context) const {
  if (live_stage_ >= stage_count_) {
    return std::nullopt;
  }
  return context.FindMob(field_id_, stages_[live_stage_].template_id);
}

int64_t HpSink::RemainingPartHp(const EncounterContext& context) const {
  int64_t remaining = 0;
  for (const HpSinkPart& part : parts()) {
    if (!part.spawned) {
      remaining += part.max_hp;
      continue;
    }
    if (!part.alive) {
      continue;
    }
    const std::optional<mob::MobView> view =
        context.GetMob(field_id_, part.mob_id);
    if (view) {
      remaining += std::clamp<int64_t>(view->hp, 0, part.max_hp);
    }
  }
  return remaining;
}

void HpSink::ForwardToStage(EncounterContext& context, const int64_t dealt,
                            const uint32_t attacker) const {
  if (forward_stage_ && dealt > 0) {
    context.DamageMob(forward_stage_->field_id, forward_stage_->mob_id, dealt,
                      attacker);
  }
}

int64_t HpSink::StageTarget(const int64_t parts_remaining) const {
  int64_t parts_total = 0;
  for (const HpSinkPart& part : parts()) {
    parts_total += part.max_hp;
  }
  int64_t stages_total = 0;
  int64_t later_stages = 0;
  for (size_t index = 0; index < stage_count_; ++index) {
    stages_total += stages_[index].max_hp;
    if (index > live_stage_) {
      later_stages += stages_[index].max_hp;
    }
  }
  int64_t remaining = parts_remaining;
  if (stages_total != parts_total && parts_total > 0) {
    const HpSinkWideHp scaled =
        static_cast<HpSinkWideHp>(parts_remaining) * stages_total;
    remaining = static_cast<int64_t>((scaled + parts_total - 1) / parts_total);
  }
  return std::clamp<int64_t>(remaining - later_stages, 0,
                             stages_[live_stage_].max_hp);
}

const HpSinkPart* HpSink::FindPartByTemplate(const int32_t template_id) const {
  const std::span<const HpSinkPart> list = parts();
  const auto found =
      std::ranges::find(list, template_id, &HpSinkPart::template_id);
  return found == list.end() ? nullptr : &*found;
}

HpSinkPart* HpSink::FindPartByTemplate(const int32_t template_id) {
  const std::span<HpSinkPart> list = std::span(parts_).first(part_count_);
  const auto found =
      std::ranges::find(list, template_id, &HpSinkPart::template_id);
  return found == list.end() ? nullptr : &*found;
}

const HpSinkPart* HpSink::FindPartByMob(const ObjectId mob_id) const {
  if (mob_id == 0) {
    return nullptr;
  }
  const std::span<const HpSinkPart> list = parts();
  const auto found = std::ranges::find(list, mob_id, &HpSinkPart::mob_id);
  return found == list.end() ? nullptr : &*found;
}

HpSinkPart* HpSink::FindPartByMob(const ObjectId mob_id) {
  if (mob_id == 0) {
    return nullptr;
  }
  const std::span<HpSinkPart> list = std::span(parts_).first(part_count_);
  const auto found = std::ranges::find(list, mob_id, &HpSinkPart::mob_id);
  return found == list.end() ? nullptr : &*found;
}

std::optional<size_t> HpSink::FindStageIndex(const int32_t template_id) const {
  for (size_t index = 0; index < stage_count_; ++index) {
    if (stages_[index].template_id == template_id) {
      return index;
    }
  }
  return std::nullopt;
}

}
