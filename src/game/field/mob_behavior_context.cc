#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/seperate_soul.h"
#include "user/user.h"
#include "util/rng.h"

namespace lonems::game::mob {

namespace {

[[nodiscard]] int64_t DistanceSquared(const int32_t x0, const int32_t y0,
                                      const int32_t x1, const int32_t y1) {
  const int64_t dx = int64_t{x0} - x1;
  const int64_t dy = int64_t{y0} - y1;
  return (dx * dx) + (dy * dy);
}

}  // namespace

MobBehaviorContext::MobBehaviorContext(field::Field& field,
                                       MobActionQueue* queue,
                                       const uint32_t mob_id,
                                       const MobStatClock::time_point now,
                                       const std::string_view behavior,
                                       const bool has_behavior)
    : field_(&field),
      queue_(queue),
      mob_id_(mob_id),
      now_(now),
      behavior_(behavior),
      has_behavior_(has_behavior) {}

MobBehaviorContext::~MobBehaviorContext() {
  if (has_behavior_) {
    field_->RefreshMobDeadline(mob_id_);
  }
}

util::Rng* MobBehaviorContext::rng() const { return field_->rng(); }

int32_t MobBehaviorContext::field_id() const { return field_->field_id(); }

bool MobBehaviorContext::in_instance() const {
  return field_->instance() != nullptr;
}

size_t MobBehaviorContext::user_count() const {
  return field_->user_pool().users().size();
}

size_t MobBehaviorContext::UsersInRect(const MobRect& relative,
                                       const std::span<uint32_t> out) const {
  const Mob* self = field_->mob_pool().Find(mob_id_);
  if (self == nullptr) {
    return 0;
  }
  const MobRect rect =
      MakeMobRect(relative, self->x(), self->y(), self->facing_left());
  size_t count = 0;
  for (const user::User* user : field_->user_pool().users()) {
    if (count == out.size()) {
      break;
    }
    if (rect.Contains(user->position().x, user->position().y)) {
      out[count++] = user->character_id();
    }
  }
  return count;
}

std::optional<uint32_t> MobBehaviorContext::NearestUser() const {
  const Mob* self = field_->mob_pool().Find(mob_id_);
  if (self == nullptr) {
    return std::nullopt;
  }
  std::optional<uint32_t> nearest;
  int64_t best = std::numeric_limits<int64_t>::max();
  for (const user::User* user : field_->user_pool().users()) {
    const int64_t distance = DistanceSquared(
        self->x(), self->y(), user->position().x, user->position().y);
    if (distance < best) {
      best = distance;
      nearest = user->character_id();
    }
  }
  return nearest;
}

std::optional<uint32_t> MobBehaviorContext::RandomUser() const {
  const std::span<user::User* const> users = field_->user_pool().users();
  util::Rng* generator = rng();
  if (users.empty() || generator == nullptr) {
    return std::nullopt;
  }
  const auto index = static_cast<size_t>(
      generator->NextInt(0, static_cast<int32_t>(users.size()) - 1));
  return users[index]->character_id();
}

size_t MobBehaviorContext::CountMobs(const int32_t template_id) const {
  return CountMobs(std::span(&template_id, 1));
}

size_t MobBehaviorContext::CountMobs(
    const std::span<const int32_t> template_ids) const {
  return static_cast<size_t>(std::ranges::count_if(
      field_->mob_pool().mobs(), [&template_ids](const Mob& mob) {
        return !mob.dead() && !IsSeperateSoulDummy(mob) &&
               std::ranges::contains(template_ids, mob.template_id());
      }));
}

size_t MobBehaviorContext::FindMobs(const int32_t template_id,
                                    const std::span<uint32_t> out) const {
  size_t count = 0;
  for (const Mob& mob : field_->mob_pool().mobs()) {
    if (count == out.size()) {
      break;
    }
    if (!mob.dead() && mob.template_id() == template_id) {
      out[count++] = mob.object_id();
    }
  }
  return count;
}

std::optional<MobView> MobBehaviorContext::GetMob(
    const uint32_t object_id) const {
  const Mob* mob = field_->mob_pool().Find(object_id);
  if (mob == nullptr) {
    return std::nullopt;
  }
  return MobView{.object_id = mob->object_id(),
                 .template_id = mob->template_id(),
                 .hp = mob->hp(),
                 .max_hp = mob->max_hp(),
                 .hp_percent = mob->hp_percent(),
                 .x = mob->x(),
                 .y = mob->y(),
                 .controller = mob->controller(),
                 .alive = !mob->dead(),
                 .skill_pending = mob->skill_state().HasLivePending(now_),
                 .chain_queued = mob->HasQueuedChainStep(),
                 .damage_sharing = mob->IsDamageSharingOpen(now_),
                 .attack_shown_until = mob->ReportedAttackShownUntil()};
}

bool MobBehaviorContext::CommandSkill(const uint8_t slot) {
  return Queue(CommandSkillAction{.slot = slot, .scripted = true});
}

bool MobBehaviorContext::SetMobStats(
    const uint32_t target,
    const std::span<const MobTemporaryStatEntry> entries) {
  SetMobStatsAction action{.target = target};
  if (entries.empty() || entries.size() > action.entries.size()) {
    return false;
  }
  std::ranges::copy(entries, action.entries.begin());
  action.count = static_cast<uint8_t>(entries.size());
  return Queue(action);
}

bool MobBehaviorContext::ResetMobStats(const uint32_t target,
                                       const MobStatFlags& flags) {
  return Queue(ResetMobStatsAction{.target = target, .flags = flags});
}

bool MobBehaviorContext::HealMob(const uint32_t target, const int64_t amount) {
  return Queue(HealMobAction{.target = target, .amount = amount});
}

bool MobBehaviorContext::SetZone(const int32_t zone) {
  return Queue(SetZoneAction{.zone = zone});
}

bool MobBehaviorContext::SignalMob(const uint32_t target, const int32_t signal,
                                   const int64_t value) {
  return Queue(
      SignalMobAction{.target = target, .signal = signal, .value = value});
}

bool MobBehaviorContext::SignalEncounter(const int32_t signal,
                                         const int64_t value) {
  return Queue(SignalEncounterAction{.signal = signal, .value = value});
}

bool MobBehaviorContext::ApplyUserDisease(const MobUserSelector& users,
                                          const int32_t skill,
                                          const int32_t level) {
  return Queue(
      ApplyUserDiseaseAction{.users = users, .skill = skill, .level = level});
}

bool MobBehaviorContext::WarpUsers(const MobUserSelector& users,
                                   const int32_t field_id,
                                   const uint8_t portal) {
  return Queue(
      WarpUsersAction{.users = users, .field_id = field_id, .portal = portal});
}

size_t MobBehaviorContext::CountSummoned(
    const std::span<const int32_t> templates) const {
  return field_->mob_pool().CountSummoned(mob_id_, templates);
}

bool MobBehaviorContext::SpawnMob(const int32_t template_id, const int32_t x,
                                  const int32_t y, const MobAppearType appear,
                                  const bool as_summon) {
  return Queue(SpawnMobAction{.template_id = template_id,
                              .x = x,
                              .y = y,
                              .appear = appear,
                              .as_summon = as_summon});
}

bool MobBehaviorContext::RemoveMobs(const uint32_t target,
                                    const int32_t template_id,
                                    const MobLeaveType leave) {
  return Queue(RemoveMobsAction{
      .target = target, .template_id = template_id, .leave = leave});
}

bool MobBehaviorContext::DamageMob(const uint32_t target, const int64_t amount,
                                   const uint32_t attacker) {
  return Queue(DamageMobAction{
      .target = target, .amount = amount, .attacker = attacker});
}

bool MobBehaviorContext::Destroy(const MobLeaveType leave) {
  return Queue(DestroyAction{.leave = leave});
}

bool MobBehaviorContext::ResetSuspend() { return Queue(ResetSuspendAction{}); }

bool MobBehaviorContext::Queue(const MobActionBody& body) {
  if (queue_ == nullptr) {
    return false;
  }
  if (!queue_->Push(
          MobAction{.source = mob_id_, .behavior = behavior_, .body = body})) {
    queue_->NoteRefused(behavior_);
    return false;
  }
  return true;
}

}  // namespace lonems::game::mob
