#include "game/field/pool/mob_pool.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <ranges>
#include <string_view>
#include <utility>

#include "game/field/field_config.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/channel_stats.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/seperate_soul.h"
#include "net/packets/field/mob_pool_packet.h"
#include "server/server_settings.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

// KMST FIELDOPT_NOMOBCAPACITYLIMIT, a Map.wz fieldLimit bit
constexpr int32_t kFieldOptNoMobCapacityLimit = 0x1000;
constexpr int64_t kHoursPerDay = 24;

MobRegen RegenOf(const wz::FieldLife& life) {
  if (life.mob_time > 0) {
    return life.regen_start > 0 && !life.mob_time_on_die ? MobRegen::kScheduled
                                                         : MobRegen::kTimed;
  }
  return life.mob_time < 0 ? MobRegen::kOnce : MobRegen::kCapacity;
}

// The next wave of a scheduled gen after now, on its mobTime grid
void AdvanceSchedule(MobGen& gen, const FieldClock::time_point now) {
  const FieldClock::duration behind = now - gen.next_regen;
  const int64_t missed = behind / gen.regen_delay;
  gen.next_regen += gen.regen_delay * (missed + 1);
}

mob::MobSpawn SpawnOf(const wz::FieldLife& life) {
  return mob::MobSpawn{.x = static_cast<int16_t>(life.x),
                       .y = static_cast<int16_t>(life.cy),
                       .foothold = static_cast<int16_t>(life.fh),
                       .flip = life.flip};
}

int32_t ServerControlPriority(const mob::Mob& mob, const user::User& user) {
  return mob::GetMobControlPriority(mob, user.position().x, user.position().y,
                                    user.dead());
}

bool SendsMobAttackBlock(const mob::Mob& mob) {
  return mob.blocked_attacks() != 0 && mob.mob_template().use_reaction() != 0;
}

void SendMobAttackBlockTo(const mob::Mob& mob, const user::User& user) {
  if (SendsMobAttackBlock(mob)) {
    user.socket().SendPacket(net::packets::mob_pool::MobAttackBlock(
        mob.object_id(), mob.blocked_attacks()));
  }
}

void SendRunningCastingBarTo(const mob::Mob& mob, const user::User& user,
                             const FieldClock::time_point now) {
  const mob::MobCastingBar& bar = mob.casting_bar();
  if (mob.dead() || !bar.running()) {
    return;
  }
  user.socket().SendPacket(net::packets::mob_pool::MobCastingBarStart(
      mob.object_id(), net::packets::mob_pool::MobCastingBarStartOf(
                           bar.ReplayCasting(now), bar.hide_bar())));
}

mob::MobControllerLevel FieldControlLevel(const UserPool& users) {
  return users.mob_aggro_owner() != nullptr
             ? mob::MobControllerLevel::kControlAggro
             : mob::MobControllerLevel::kControl;
}

void SetController(mob::Mob& mob, const user::User* controller,
                   const mob::MobControllerLevel level) {
  mob.SetController(controller == nullptr ? 0 : controller->character_id());
  if (controller != nullptr) {
    controller->socket().SendPacket(
        net::packets::mob_pool::MobChangeController(mob, level));
    SendMobAttackBlockTo(mob, *controller);
  }
}

}  // namespace

DayTime DayTimeAt(const int64_t unix_millis) {
  const int64_t hour =
      ((unix_millis / util::kMillisPerHour % kHoursPerDay) + kHoursPerDay) %
      kHoursPerDay;
  return hour >= kDayStartHour && hour < kNightStartHour ? DayTime::kDay
                                                         : DayTime::kNight;
}

bool IsMobGenLife(const wz::FieldLife& life) {
  return life.type == wz::LifeType::kMob && !life.hide && !life.dummy &&
         (life.limited_name.empty() ||
          life.limited_name == wz::kNoLifeLimitedName);
}

bool SpawnsAt(const wz::FieldLife& life, const DayTime day_time) {
  if (!life.use_day && !life.use_night) {
    return true;
  }
  return day_time == DayTime::kDay ? life.use_day : life.use_night;
}

MobCapacity GetMobCapacity(const wz::FieldTemplate& field) {
  if ((field.field_limit() & kFieldOptNoMobCapacityLimit) != 0) {
    return MobCapacity{.min = 0, .max = 0, .unlimited = true};
  }
  if (field.fixed_mob_capacity() > 0) {
    return MobCapacity{.min = field.fixed_mob_capacity(),
                       .max = field.fixed_mob_capacity(),
                       .unlimited = false};
  }
  int32_t left = std::numeric_limits<int32_t>::max();
  int32_t right = std::numeric_limits<int32_t>::min();
  int32_t top = std::numeric_limits<int32_t>::max();
  int32_t bottom = std::numeric_limits<int32_t>::min();
  for (const wz::StaticFoothold& foothold : field.footholds()) {
    left = std::min({left, int32_t{foothold.x1}, int32_t{foothold.x2}});
    right = std::max({right, int32_t{foothold.x1}, int32_t{foothold.x2}});
    top = std::min({top, int32_t{foothold.y1}, int32_t{foothold.y2}});
    bottom = std::max({bottom, int32_t{foothold.y1}, int32_t{foothold.y2}});
  }
  const int64_t width = left <= right ? int64_t{right} - left : 0;
  const int64_t height = top <= bottom ? int64_t{bottom} - top : 0;
  const double area =
      static_cast<double>(std::max(width, kMinMobCapacityWidth) *
                          std::max(height, kMinMobCapacityHeight));
  const double rate = field.mob_rate() > 0 ? field.mob_rate() : 1.0;
  constexpr int32_t kLargestMin =
      std::numeric_limits<int32_t>::max() / kMobCapacityMaxFactor;
  const auto min = static_cast<int32_t>(
      std::clamp(area * rate / static_cast<double>(kMobCapacityArea), 1.0,
                 static_cast<double>(kLargestMin)));
  return MobCapacity{
      .min = min, .max = min * kMobCapacityMaxFactor, .unlimited = false};
}

// Rises from min to max between the two field_config user percents
int32_t MobCapacityFor(const MobCapacity& capacity, const size_t user_count) {
  if (capacity.unlimited) {
    return std::numeric_limits<int32_t>::max();
  }
  const int64_t users = static_cast<int64_t>(
      std::min<size_t>(user_count, std::numeric_limits<int32_t>::max()));
  const int64_t min = capacity.min;
  const int64_t user_percent = users * 100;
  const int64_t rise_start = min * kMobCapacityRiseStartPercent;
  if (user_percent <= rise_start) {
    return capacity.min;
  }
  if (user_percent >= min * kMobCapacityFullPercent) {
    return capacity.max;
  }
  const int64_t rise_span =
      min * (kMobCapacityFullPercent - kMobCapacityRiseStartPercent);
  const int64_t raised =
      min + ((capacity.max - min) * (user_percent - rise_start) / rise_span);
  return static_cast<int32_t>(std::clamp<int64_t>(raised, min, capacity.max));
}

void MobPool::BuildGens(const wz::FieldTemplate& field_template,
                        const uint8_t channel_id,
                        const std::span<const wz::FieldLife> extra_mobs) {
  field_id_ = field_template.field_id();
  buffed_ = server::GetServerSettings().IsBuffedChannel(channel_id) &&
            !mob::IsJobLineField(field_id_);
  gens_.clear();
  timed_gens_.clear();
  next_due_regen_ = FieldClock::time_point::max();
  alive_requirements_.clear();
  extra_mobs_.assign(extra_mobs.begin(), extra_mobs.end());
  const std::array placements{field_template.lives(),
                              std::span<const wz::FieldLife>(extra_mobs_)};
  for (const wz::FieldLife& life : placements | std::views::join) {
    if (!IsMobGenLife(life) ||
        wz::MobInfo::Get().GetMobTemplate(life.id) == nullptr) {
      continue;
    }
    uint32_t alive_requirement = kNoAliveRequirement;
    if (life.mob_alive_req != 0) {
      const auto found =
          std::ranges::find(alive_requirements_, life.mob_alive_req,
                            &AliveRequirement::template_id);
      alive_requirement =
          static_cast<uint32_t>(found - alive_requirements_.begin());
      if (found == alive_requirements_.end()) {
        alive_requirements_.push_back(
            AliveRequirement{.template_id = life.mob_alive_req, .alive = 0});
      }
    }
    const MobRegen regen = RegenOf(life);
    const auto gen_index = static_cast<uint32_t>(gens_.size());
    gens_.push_back(MobGen{
        .life = &life,
        .regen = regen,
        .regen_delay = std::chrono::seconds(std::max(life.mob_time, 0)),
        .regen_start = std::chrono::seconds(std::max(life.regen_start, 0)),
        .next_regen = {},
        .alive = 0,
        .alive_requirement = alive_requirement});
    if (regen != MobRegen::kCapacity) {
      timed_gens_.push_back(gen_index);
    }
  }
  gens_.shrink_to_fit();
  timed_gens_.shrink_to_fit();
  alive_requirements_.shrink_to_fit();
  refill_candidates_.reserve(gens_.size());
  mobs_.Reserve(gens_.size());
  deadlines_.reserve(gens_.size());
  capacity_ = GetMobCapacity(field_template);
  create_interval_ =
      field_template.create_mob_interval() > 0
          ? std::chrono::milliseconds(field_template.create_mob_interval())
          : kDefaultCreateMobInterval;
}

void MobPool::IncreasePopulation(const int32_t percent) {
  if (percent <= 0 || started_) {
    return;
  }
  const auto capacity = [percent](const int32_t base) {
    return util::ClampToInt32(base + int64_t{base} * percent / util::kPercent);
  };
  capacity_.min = capacity(capacity_.min);
  capacity_.max = capacity(capacity_.max);
  const size_t original = gens_.size();
  int64_t extra = 0;
  for (size_t index = 0; index < original; ++index) {
    if (gens_[index].regen != MobRegen::kCapacity) {
      continue;
    }
    extra += percent;
    while (extra >= util::kPercent && gens_.size() < kMaxSpawnedMobsPerField) {
      const MobGen additional = gens_[index];
      gens_.push_back(additional);
      extra -= util::kPercent;
    }
  }
  refill_candidates_.reserve(gens_.size());
  mobs_.Reserve(gens_.size());
  deadlines_.reserve(gens_.size());
}

void MobPool::ApplyServerRates(const double capacity_rate,
                               const double spawn_rate) {
  if (started_) {
    return;
  }
  const int64_t capacity_percent =
      std::llround(capacity_rate * static_cast<double>(util::kPercent));
  if (capacity_percent > util::kPercent) {
    IncreasePopulation(util::ClampToInt32(capacity_percent - util::kPercent));
  } else if (capacity_percent < util::kPercent && !capacity_.unlimited) {
    const auto lower = [capacity_percent](const int32_t base) {
      return std::max(
          1, util::ClampToInt32(base * capacity_percent / util::kPercent));
    };
    capacity_.min = lower(capacity_.min);
    capacity_.max = lower(capacity_.max);
  }
  const auto scaled = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::duration<double, std::milli>(create_interval_) / spawn_rate);
  create_interval_ =
      std::max(scaled, std::min(create_interval_, kMinScaledCreateMobInterval));
}

bool MobPool::SetRespawnTemplates(const std::span<const int32_t> template_ids) {
  if (template_ids.size() > respawn_templates_.size()) {
    return false;
  }
  std::ranges::copy(template_ids, respawn_templates_.begin());
  respawn_template_count_ = template_ids.size();
  next_due_regen_ = FieldClock::time_point{};
  return true;
}

bool MobPool::SetSpawnRectEnabled(const SpawnRect& rect, const bool enabled) {
  const auto disabled = std::span(disabled_rects_).first(disabled_rect_count_);
  const auto found = std::ranges::find(disabled, rect);
  if (enabled) {
    if (found != disabled.end()) {
      *found = disabled_rects_[--disabled_rect_count_];
      next_due_regen_ = FieldClock::time_point{};
    }
    return true;
  }
  if (found != disabled.end()) {
    return true;
  }
  if (disabled_rect_count_ == disabled_rects_.size()) {
    return false;
  }
  disabled_rects_[disabled_rect_count_++] = rect;
  return true;
}

void MobPool::SpawnInitial(const FieldClock::time_point now,
                           const DayTime day_time, const UserPool& users,
                           util::Rng* rng) {
  if (single_spawn_ != nullptr) {
    if (!started_) {
      started_ = true;
      for (uint32_t index = 0; index < gens_.size(); ++index) {
        if (single_spawn_(gens_[index].life->id)) {
          Spawn(gens_[index], index, mob::MobAppearType::kRegen, users);
        }
      }
    }
    return;
  }
  if (!started_) {
    started_ = true;
    for (MobGen& gen : gens_) {
      gen.next_regen = now + gen.regen_start;
    }
    if (!timed_gens_.empty()) {
      next_due_regen_ = FieldClock::time_point{};
    }
  }
  SpawnDue(now, day_time, users);
  Refill(now, day_time, users, rng);
  next_create_ = now + create_interval_;
}

void MobPool::Update(const FieldClock::time_point now, const DayTime day_time,
                     const UserPool& users, util::Rng* rng) {
  if (users.empty()) {
    return;
  }
  SpawnDue(now, day_time, users);
  if (now >= next_create_) {
    next_create_ = now + create_interval_;
    Refill(now, day_time, users, rng);
  }
}

// Timed, scheduled and once lives whose time came. A missed wave is skipped
void MobPool::SpawnDue(const FieldClock::time_point now, const DayTime day_time,
                       const UserPool& users) {
  if (timed_gens_.empty() || now < next_due_regen_) {
    return;
  }
  auto next_due = FieldClock::time_point::max();
  for (const uint32_t index : timed_gens_) {
    MobGen& gen = gens_[index];
    if (gen.next_regen > now) {
      if (gen.alive == 0 || gen.regen == MobRegen::kScheduled) {
        next_due = std::min(next_due, gen.next_regen);
      }
      continue;
    }
    if (gen.alive == 0 && CanSpawn(gen, day_time)) {
      Spawn(gen, index, mob::MobAppearType::kRegen, users);
      if (gen.regen == MobRegen::kOnce) {
        gen.next_regen = FieldClock::time_point::max();
      }
    }
    if (gen.regen == MobRegen::kScheduled) {
      AdvanceSchedule(gen, now);
      next_due = std::min(next_due, gen.next_regen);
    } else if (gen.alive == 0) {
      next_due = std::min(next_due, gen.next_regen);
    }
  }
  next_due_regen_ = next_due;
}

bool MobPool::CanSpawn(const MobGen& gen, const DayTime day_time) const {
  if (!respawn_) {
    return false;
  }
  const auto templates =
      std::span(respawn_templates_).first(respawn_template_count_);
  if (!templates.empty() &&
      std::ranges::find(templates, gen.life->id) == templates.end()) {
    return false;
  }
  if (std::ranges::any_of(
          std::span(disabled_rects_).first(disabled_rect_count_),
          [&gen](const SpawnRect& rect) {
            return rect.Contains(gen.life->x, gen.life->y);
          })) {
    return false;
  }
  return SpawnsAt(*gen.life, day_time) &&
         (gen.alive_requirement == kNoAliveRequirement ||
          alive_requirements_[gen.alive_requirement].alive > 0);
}

// The dead mobTime 0 lives in random order, until the capacity is reached
void MobPool::Refill(const FieldClock::time_point now, const DayTime day_time,
                     const UserPool& users, util::Rng* rng) {
  const int32_t capacity = MobCapacityFor(capacity_, users.users().size());
  refill_candidates_.clear();
  for (uint32_t index = 0; index < gens_.size(); ++index) {
    const MobGen& gen = gens_[index];
    if (gen.alive == 0 && gen.regen == MobRegen::kCapacity &&
        gen.next_regen <= now && CanSpawn(gen, day_time)) {
      refill_candidates_.push_back(index);
    }
  }
  const auto spawned = [this] {
    return mobs_.size() - std::min(seperate_souls_.dummy_count(), mobs_.size());
  };
  while (!refill_candidates_.empty() && std::cmp_less(spawned(), capacity)) {
    const size_t pick =
        rng == nullptr
            ? 0
            : static_cast<size_t>(rng->NextInt(
                  0, static_cast<int32_t>(refill_candidates_.size() - 1)));
    const uint32_t index = refill_candidates_[pick];
    refill_candidates_[pick] = refill_candidates_.back();
    refill_candidates_.pop_back();
    Spawn(gens_[index], index, mob::MobAppearType::kRegen, users);
  }
}

void MobPool::Spawn(MobGen& gen, const uint32_t gen_index,
                    const mob::MobAppearType appear, const UserPool& users) {
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(gen.life->id);
  gen.alive = Insert(mob::Mob(*mob_template, SpawnOf(*gen.life), gen_index),
                     appear, users, nullptr);
}

ObjectId MobPool::SpawnAt(const wz::MobTemplate& mob_template,
                          const mob::MobSpawn& spawn,
                          const mob::MobAppearType appear,
                          const int32_t appear_option, const UserPool& users) {
  mob::Mob mob(mob_template, spawn, kNoMobGen);
  mob.set_appear_option(appear_option);
  return Insert(std::move(mob), appear, users, nullptr);
}

ObjectId MobPool::SpawnSummoned(const wz::MobTemplate& mob_template,
                                const mob::MobSpawn& spawn,
                                const mob::MobAppearType appear,
                                const ObjectId summoner, const bool link_hp,
                                const UserPool& users) {
  mob::Mob mob(mob_template, spawn, kNoMobGen);
  mob.set_summoner(summoner, link_hp);
  return Insert(std::move(mob), appear, users, nullptr);
}

ObjectId MobPool::SpawnCarried(const wz::MobTemplate& mob_template,
                               const mob::MobSpawn& spawn,
                               const ObjectId dead_mob,
                               std::unique_ptr<mob::MobBehavior> behavior,
                               const UserPool& users) {
  mob::Mob mob(mob_template, spawn, kNoMobGen);
  mob.set_appear_option(static_cast<int32_t>(dead_mob));
  return Insert(std::move(mob), mob::MobAppearType::kRevived, users,
                std::move(behavior));
}

ObjectId MobPool::SpawnScaledRevive(
    std::shared_ptr<const wz::MobTemplate> scaled, const mob::MobSpawn& spawn,
    const ObjectId dead_mob, std::unique_ptr<mob::MobBehavior> behavior,
    const UserPool& users) {
  mob::Mob mob(*scaled, spawn, kNoMobGen);
  mob.SetOwnedTemplate(std::move(scaled));
  mob.set_appear_option(static_cast<int32_t>(dead_mob));
  return Insert(std::move(mob), mob::MobAppearType::kRevived, users,
                std::move(behavior));
}

ObjectId MobPool::SpawnPrepared(mob::Mob mob, const mob::MobAppearType appear,
                                const UserPool& users) {
  return Insert(std::move(mob), appear, users, nullptr);
}

const wz::MobTemplate* MobPool::ChannelTemplateOf(
    const int32_t template_id) const {
  const mob::MobSpawnStats stats =
      mob::GetMobSpawnStats(field_id_, template_id, buffed_);
  return stats.forced_stat != nullptr
             ? stats.forced_stat
             : wz::MobInfo::Get().GetMobTemplate(template_id);
}

const wz::MobTemplate* MobPool::HitTemplateOf(const mob::Mob* const mob,
                                              const int32_t template_id) const {
  if (mob != nullptr && mob->template_id() == template_id) {
    return &mob->mob_template();
  }
  if (mob_scaler_ != nullptr) {
    if (const auto scaled = mob_scaler_->FindScaled(template_id)) {
      return scaled.get();
    }
  }
  return ChannelTemplateOf(template_id);
}

void MobPool::RefreshDeadline(const ObjectId object_id) {
  const size_t dense = mobs_.FindIndex(object_id);
  if (dense != ObjectSlots<mob::Mob>::kInvalidDenseIndex) {
    RefreshDeadlineAt(dense);
  }
}

void MobPool::RefreshDeadlineAt(const size_t index) {
  const FieldClock::time_point deadline =
      mobs_.objects()[index].next_deadline();
  deadlines_[index] = deadline;
  min_deadline_ = std::min(min_deadline_, deadline);
}

void MobPool::RecomputeMinDeadline() {
  auto earliest = FieldClock::time_point::max();
  for (const FieldClock::time_point deadline : deadlines_) {
    earliest = std::min(earliest, deadline);
  }
  min_deadline_ = earliest;
}

void MobPool::NoteMobDead(const ObjectId object_id) {
  const mob::Mob* mob = mobs_.Find(object_id);
  if (mob != nullptr && mob->dead() && mob->summoner() != 0) {
    AdjustSummonerCount(mob->summoner(), -1);
  }
}

void MobPool::NoteMobZoneChange(const int32_t delta) {
  if (delta > 0) {
    active_zone_mob_count_ += static_cast<size_t>(delta);
  } else if (delta < 0) {
    const auto loss = static_cast<size_t>(-delta);
    active_zone_mob_count_ =
        active_zone_mob_count_ > loss ? active_zone_mob_count_ - loss : 0;
  }
}

void MobPool::AdjustSummonerCount(const ObjectId summoner,
                                  const int32_t delta) {
  if (summoner == 0 || delta == 0) {
    return;
  }
  const auto found = std::ranges::find(summoner_counts_, summoner,
                                       &std::pair<ObjectId, uint32_t>::first);
  if (delta > 0) {
    if (found != summoner_counts_.end()) {
      found->second += static_cast<uint32_t>(delta);
    } else {
      summoner_counts_.emplace_back(summoner, static_cast<uint32_t>(delta));
    }
    return;
  }
  if (found == summoner_counts_.end()) {
    return;
  }
  const auto loss = static_cast<uint32_t>(-delta);
  if (found->second > loss) {
    found->second -= loss;
  } else {
    *found = summoner_counts_.back();
    summoner_counts_.pop_back();
  }
}

size_t MobPool::CountSummoned(const ObjectId summoner) const {
  if (summoner == 0) {
    return 0;
  }
  const auto found = std::ranges::find(summoner_counts_, summoner,
                                       &std::pair<ObjectId, uint32_t>::first);
  return found == summoner_counts_.end() ? 0 : found->second;
}

size_t MobPool::CountSummoned(const ObjectId summoner,
                              const std::span<const int32_t> templates) const {
  if (CountSummoned(summoner) == 0) {
    return 0;
  }
  return static_cast<size_t>(std::ranges::count_if(
      mobs_.objects(), [summoner, templates](const mob::Mob& mob) {
        return mob.summoner() == summoner && !mob.dead() &&
               std::ranges::contains(templates, mob.template_id());
      }));
}

ObjectId MobPool::Insert(mob::Mob mob, const mob::MobAppearType appear,
                         const UserPool& users,
                         std::unique_ptr<mob::MobBehavior> carried) {
  const mob::MobSpawnStats stats =
      mob::GetMobSpawnStats(field_id_, mob.template_id(), buffed_);
  if (mob_scaler_ != nullptr && mob.owned_template() == nullptr) {
    mob.SetOwnedTemplate(mob_scaler_->Scale(mob.mob_template()));
  }
  if (stats.forced_stat != nullptr && mob.owned_template() == nullptr) {
    mob.ApplyForcedStat(*stats.forced_stat);
  }
  if (!ref_image_mobs_.empty()) {
    const auto found = std::ranges::lower_bound(
        ref_image_mobs_, mob.template_id(), {}, &MobImageOverride::template_id);
    if (found != ref_image_mobs_.end() &&
        found->template_id == mob.template_id()) {
      mob.set_ref_image_mob_id(found->image_id);
    }
  }
  if (server::GetServerSettings().mob_maple_points_enabled) {
    mob.set_maple_point_reward(mob.owned_template() != nullptr
                                   ? mob::MobMaplePoints(mob.mob_template())
                                   : stats.maple_points);
  }
  const FieldClock::time_point spawned = FieldClock::now();
  mob.StartRemoveTimer(spawned);
  mob.mutable_skill_state().StartSpawnCooldowns(mob.mob_template().skills(),
                                                spawned);
  const ObjectId id = mobs_.Insert(std::move(mob));
  mob::Mob& inserted = *mobs_.Find(id);
  inserted.set_object_id(id);
  // A revive can carry the behavior on past an owned template's life
  const wz::MobTemplate* behavior_template =
      inserted.owned_template() != nullptr
          ? wz::MobInfo::Get().GetMobTemplate(inserted.template_id())
          : &inserted.mob_template();
  if (carried != nullptr) {
    inserted.set_behavior(std::move(carried));
  } else if (behavior_template != nullptr) {
    inserted.set_behavior(mob::CreateMobBehavior(*behavior_template));
  }
  const FieldClock::time_point deadline = inserted.next_deadline();
  deadlines_.push_back(deadline);
  min_deadline_ = std::min(min_deadline_, deadline);
  if (inserted.summoner() != 0 && !inserted.dead()) {
    AdjustSummonerCount(inserted.summoner(), 1);
  }
  if (inserted.current_zone_data_type() > 0) {
    NoteMobZoneChange(1);
  }
  if (inserted.behavior() != nullptr || report_all_spawns_ ||
      inserted.mob_template().stalking() != 0) {
    behavior_events_.push_back(
        MobBehaviorEvent{.type = MobBehaviorEventType::kSpawn, .mob_id = id});
  }
  CountAlive(inserted.template_id(), 1);
  if (appear == mob::MobAppearType::kTrembleRegen ||
      appear == mob::MobAppearType::kBlackMob) {
    inserted.set_enter_appear_type(appear);
  }
  users.Broadcast(net::packets::mob_pool::MobEnterField(inserted, appear));
  if (!users.empty()) {
    const user::User* controller = users.mob_aggro_owner() != nullptr
                                       ? users.mob_aggro_owner()
                                       : users.users().front();
    if (SendsMobAttackBlock(inserted)) {
      users.Broadcast(net::packets::mob_pool::MobAttackBlock(
                          inserted.object_id(), inserted.blocked_attacks()),
                      controller);
    }
    SetController(inserted, controller, FieldControlLevel(users));
  }
  return id;
}

void MobPool::Remove(const ObjectId object_id,
                     const mob::MobLeaveType leave_type,
                     const FieldClock::time_point now, const UserPool& users) {
  const size_t dense = mobs_.FindIndex(object_id);
  if (dense == ObjectSlots<mob::Mob>::kInvalidDenseIndex) {
    return;
  }
  const mob::Mob* mob = &mobs_.objects()[dense];
  const bool dummy = mob::IsSeperateSoulDummy(*mob);
  if (dummy) {
    seperate_souls_.ForgetDummy(object_id);
  }
  const ObjectId split_dummy = seperate_souls_.TakeByBody(object_id);
  if (mob->gen_index() < gens_.size()) {
    MobGen& gen = gens_[mob->gen_index()];
    gen.alive = 0;
    if (gen.regen == MobRegen::kCapacity || gen.regen == MobRegen::kTimed) {
      gen.next_regen = now + gen.regen_delay;
      if (gen.regen == MobRegen::kTimed) {
        next_due_regen_ = std::min(next_due_regen_, gen.next_regen);
      }
    }
  }
  if (!dummy) {
    CountAlive(mob->template_id(), -1);
  }
  if (mob->summoner() != 0 && !mob->dead()) {
    AdjustSummonerCount(mob->summoner(), -1);
  }
  if (mob->current_zone_data_type() > 0) {
    NoteMobZoneChange(-1);
  }
  // OnMobLeaveField 0xAF5E10 keeps an IsActive mob on dead type 0
  if (leave_type == mob::MobLeaveType::kRemove && mob->controller() != 0) {
    users.FlushBroadcasts();
    if (const user::User* controller = users.Find(mob->controller())) {
      controller->socket().SendPacket(
          net::packets::mob_pool::MobChangeController(
              *mob, mob::MobControllerLevel::kNone));
    }
  }
  users.Broadcast(net::packets::mob_pool::MobLeaveField(object_id, leave_type));
  if (!dummy && mob->mob_template().hp_tag_color() != 0) {
    users.Broadcast(net::packets::field::FieldEffectMobHpTag(
        net::packets::mob_pool::MobHpTagOf(
            *mob, net::packets::mob_pool::kHiddenMobHpTag)));
  }
  const size_t last = deadlines_.size() - 1;
  if (dense != last) {
    deadlines_[dense] = deadlines_[last];
  }
  deadlines_.pop_back();
  mobs_.Erase(object_id);
  if (deadlines_.empty()) {
    min_deadline_ = FieldClock::time_point::max();
  }
  if (split_dummy != 0) {
    Remove(split_dummy, leave_type, now, users);
  }
}

ObjectId MobPool::SpawnSeperateSoul(const ObjectId body_id,
                                    const mob::SeperateSoulSplit& split,
                                    const UserPool& users) {
  const mob::Mob* body = mobs_.Find(body_id);
  if (body == nullptr || body->dead() || seperate_souls_.full() ||
      seperate_souls_.FindByBody(body_id) != nullptr) {
    return 0;
  }
  mob::Mob dummy = body->MakeSeperateSoulDummy(kNoMobGen);
  const mob::MobTemporaryStatEntry soul =
      mob::MakeSeperateSoulC(body_id, split);
  if (dummy.SetTemporaryStat(std::span(&soul, 1)).IsEmpty()) {
    return 0;
  }
  const uint32_t body_controller = body->controller();
  // The insert can move the body, so nothing read from it is used after
  const ObjectId id = mobs_.Insert(std::move(dummy));
  mob::Mob& inserted = *mobs_.Find(id);
  inserted.set_object_id(id);
  const FieldClock::time_point deadline = inserted.next_deadline();
  deadlines_.push_back(deadline);
  min_deadline_ = std::min(min_deadline_, deadline);
  static_cast<void>(seperate_souls_.Add(mob::SeperateSoulLink{
      .body = body_id, .dummy = id, .owner = split.owner, .end = split.end}));
  users.Broadcast(net::packets::mob_pool::MobEnterField(
      inserted, mob::MobAppearType::kNormal));
  const user::User* controller = users.mob_aggro_owner();
  if (controller == nullptr) {
    controller = users.Find(body_controller);
  }
  if (controller == nullptr && !users.empty()) {
    controller = users.users().front();
  }
  if (controller != nullptr) {
    SetController(inserted, controller, FieldControlLevel(users));
  }
  return id;
}

bool MobPool::EndSeperateSoul(const ObjectId body,
                              const mob::MobLeaveType leave,
                              const FieldClock::time_point now,
                              const UserPool& users) {
  if (seperate_souls_.FindByBody(body) == nullptr) {
    return false;
  }
  if (const ObjectId dummy = seperate_souls_.TakeByBody(body); dummy != 0) {
    Remove(dummy, leave, now, users);
  }
  return true;
}

void MobPool::NoteControllerChange(const mob::Mob& mob,
                                   const uint32_t old_controller) {
  if (mob.behavior() != nullptr) {
    behavior_events_.push_back(
        MobBehaviorEvent{.type = MobBehaviorEventType::kControllerChange,
                         .mob_id = mob.object_id(),
                         .old_controller = old_controller});
  }
}

void MobPool::CountAlive(const int32_t template_id, const int32_t delta) {
  for (AliveRequirement& requirement : alive_requirements_) {
    if (requirement.template_id == template_id) {
      const int32_t before = requirement.alive;
      requirement.alive += delta;
      if (before == 0 && requirement.alive > 0 && !timed_gens_.empty()) {
        next_due_regen_ = FieldClock::time_point{};
      }
      return;
    }
  }
}

void MobPool::SendEnterField(const user::User& user,
                             const FieldClock::time_point now) const {
  for (const mob::Mob& mob : mobs_.objects()) {
    user.socket().SendPacket(
        net::packets::mob_pool::MobEnterField(mob, mob.enter_appear_type()));
    SendMobAttackBlockTo(mob, user);
    SendRunningCastingBarTo(mob, user, now);
  }
}

void MobPool::OnUserEnter(const user::User& user, const UserPool& users) {
  const user::User* controller =
      users.mob_aggro_owner() != nullptr ? users.mob_aggro_owner() : &user;
  for (mob::Mob& mob : mobs_.objects()) {
    if (mob.controller() == 0) {
      SetController(mob, controller, FieldControlLevel(users));
      NoteControllerChange(mob, 0);
    }
  }
}

void MobPool::OnUserLeave(const user::User& user, const UserPool& users) {
  users.FlushBroadcasts();
  const user::User* next = users.mob_aggro_owner() != nullptr
                               ? users.mob_aggro_owner()
                               : users.FirstOther(user);
  for (mob::Mob& mob : mobs_.objects()) {
    mob.ForgetClientMp(user.character_id());
    if (mob.controller() == user.character_id()) {
      SetController(mob, next, FieldControlLevel(users));
      NoteControllerChange(mob, user.character_id());
    }
    mob.ForgetParkedAttackChain(user.character_id());
  }
}

void MobPool::OnMobAggroOwnerChanged(const UserPool& users,
                                     const FieldClock::time_point now) {
  const user::User* owner = users.mob_aggro_owner();
  if (owner == nullptr) {
    return;
  }
  for (mob::Mob& mob : mobs_.objects()) {
    if (!mob.dead() && mob.controller() != owner->character_id()) {
      TransferControl(mob, *owner, users, now);
    }
  }
}

MobApplyControlResult MobPool::ApplyControl(const ObjectId object_id,
                                            const user::User& requester,
                                            const UserPool& users,
                                            const FieldClock::time_point now) {
  mob::Mob* mob = mobs_.Find(object_id);
  if (mob == nullptr) {
    return MobApplyControlResult::kUnknownMob;
  }
  if (mob->dead()) {
    return MobApplyControlResult::kDead;
  }
  if (!mob::SendsApplyControl(*mob) || mob::IsSeperateSoulDummy(*mob)) {
    return MobApplyControlResult::kNotApplicable;
  }
  const uint32_t old_controller = mob->controller();
  if (old_controller == requester.character_id()) {
    return MobApplyControlResult::kAlreadyController;
  }
  if (users.mob_aggro_owner() != nullptr &&
      users.mob_aggro_owner() != &requester) {
    return MobApplyControlResult::kNotCloser;
  }
  if (now - mob->control_applied_at() < kMobApplyControlInterval) {
    return MobApplyControlResult::kTooSoon;
  }
  const user::User* current =
      old_controller == 0 ? nullptr : users.Find(old_controller);
  if (current != nullptr &&
      (!current->dead() || mob->mob_template().stalking() != 0) &&
      mob->ControllerPinned(now)) {
    return MobApplyControlResult::kNotCloser;
  }
  if (current != nullptr && ServerControlPriority(*mob, *current) <=
                                ServerControlPriority(*mob, requester)) {
    return MobApplyControlResult::kNotCloser;
  }
  TransferControl(*mob, requester, users, now);
  return MobApplyControlResult::kChanged;
}

void MobPool::TransferControl(mob::Mob& mob, const user::User& controller,
                              const UserPool& users,
                              const FieldClock::time_point now) {
  const uint32_t old_controller = mob.controller();
  // CMob::OnMove 0xAE8840 interrupts a controlled mob, so relays go first
  users.FlushBroadcasts();
  if (const user::User* current = users.Find(old_controller)) {
    current->socket().SendPacket(net::packets::mob_pool::MobChangeController(
        mob, mob::MobControllerLevel::kNone));
  }
  SetController(mob, &controller, mob::MobControllerLevel::kControlAggro);
  mob.set_control_applied_at(now);
  NoteControllerChange(mob, old_controller);
}

bool MobPool::ForceController(const ObjectId object_id,
                              const user::User& controller,
                              const UserPool& users,
                              const FieldClock::time_point pin_until,
                              const FieldClock::time_point now) {
  mob::Mob* mob = mobs_.Find(object_id);
  if (mob == nullptr || mob->dead() || mob::IsSeperateSoulDummy(*mob)) {
    return false;
  }
  if (users.mob_aggro_owner() != nullptr &&
      users.mob_aggro_owner() != &controller) {
    return false;
  }
  if (mob->controller() != controller.character_id()) {
    TransferControl(*mob, controller, users, now);
  }
  mob->PinController(pin_until);
  return true;
}

}  // namespace lonems::game::field
