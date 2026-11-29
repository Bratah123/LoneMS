#ifndef LONEMS_GAME_FIELD_POOL_MOB_POOL_H_
#define LONEMS_GAME_FIELD_POOL_MOB_POOL_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <vector>

#include "game/constants/instance/party_quest_constants.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/changeable_mob.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/seperate_soul.h"
#include "user/user_fwd.h"
#include "util/rng.h"
#include "wz/field_info.h"

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

// A MobGen whose Map.wz life has no mobAliveReq
inline constexpr uint32_t kNoAliveRequirement =
    std::numeric_limits<uint32_t>::max();

// How a Map.wz mob life comes back, from mobTime, regenStart and mobTimeOnDie
enum class MobRegen : uint8_t {
  // mobTime 0: refilled up to the field's mob capacity
  kCapacity,
  // mobTime > 0: mobTime seconds after its death, past the capacity
  kTimed,
  // mobTime > 0 with regenStart: every mobTime seconds, when it is dead
  kScheduled,
  // mobTime < 0: once per field lifetime
  kOnce,
};

// One Map.wz life entry of type mob and the mob it keeps alive
struct MobGen {
  const wz::FieldLife* life = nullptr;
  MobRegen regen = MobRegen::kCapacity;
  std::chrono::milliseconds regen_delay{};
  std::chrono::milliseconds regen_start{};
  FieldClock::time_point next_regen;
  ObjectId alive = 0;
  uint32_t alive_requirement = kNoAliveRequirement;
};

// The time of day Map.wz useDay and useNight select, by the field_config hours
enum class DayTime : uint8_t {
  kDay,
  kNight,
};
[[nodiscard]] DayTime DayTimeAt(int64_t unix_millis);
// Whether a Map.wz life is a MobGen: a shown mob, not a dummy, no limitedname
[[nodiscard]] bool IsMobGenLife(const wz::FieldLife& life);
// Map.wz useDay / useNight. A life that sets neither spawns at any hour
[[nodiscard]] bool SpawnsAt(const wz::FieldLife& life, DayTime day_time);

// A behavior hook a pool change owes, run by the Field at its next drain
enum class MobBehaviorEventType : uint8_t {
  kSpawn,
  kControllerChange,
};

struct MobBehaviorEvent {
  MobBehaviorEventType type = MobBehaviorEventType::kSpawn;
  ObjectId mob_id = 0;
  uint32_t old_controller = 0;
};

// CMob::ApplyControl 0xAB69E0 sends at most once a second per mob (+0x1E4)
inline constexpr std::chrono::milliseconds kMobApplyControlInterval{1000};

// What a CP 642 did. Only kChanged sends a packet
enum class MobApplyControlResult : uint8_t {
  kChanged,
  kUnknownMob,
  kDead,
  kNotApplicable,
  kAlreadyController,
  kTooSoon,
  kNotCloser,
};

// How many mobs a field keeps alive: min with one user, up to max when full
struct MobCapacity {
  int32_t min = 1;
  int32_t max = 1;
  bool unlimited = false;
};
struct MobImageOverride {
  int32_t template_id = 0;
  int32_t image_id = 0;
};
[[nodiscard]] MobCapacity GetMobCapacity(const wz::FieldTemplate& field);
[[nodiscard]] int32_t MobCapacityFor(const MobCapacity& capacity,
                                     size_t user_count);

// A rect of field coordinates whose Map.wz mob lives a script switched off
struct SpawnRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;

  [[nodiscard]] bool Contains(int32_t x, int32_t y) const {
    return x >= left && x <= right && y >= top && y <= bottom;
  }
  friend bool operator==(const SpawnRect&, const SpawnRect&) = default;
};

// Client CMobPool
class MobPool {
 public:
  void BuildGens(const wz::FieldTemplate& field_template,
                 uint8_t channel_id = 0,
                 std::span<const wz::FieldLife> extra_mobs = {});

  [[nodiscard]] mob::Mob* Find(ObjectId object_id) {
    return mobs_.Find(object_id);
  }
  [[nodiscard]] const mob::Mob* Find(ObjectId object_id) const {
    return mobs_.Find(object_id);
  }
  [[nodiscard]] size_t size() const { return mobs_.size(); }
  [[nodiscard]] std::span<const mob::Mob> mobs() const {
    return mobs_.objects();
  }
  [[nodiscard]] std::span<mob::Mob> mutable_mobs() { return mobs_.objects(); }
  [[nodiscard]] FieldClock::time_point min_deadline() const {
    return min_deadline_;
  }
  [[nodiscard]] std::span<const FieldClock::time_point> deadlines() const {
    return deadlines_;
  }
  void RefreshDeadline(ObjectId object_id);
  void RefreshDeadlineAt(size_t index);
  void RecomputeMinDeadline();
  void NoteMobDead(ObjectId object_id);
  void NoteMobZoneChange(int32_t delta);
  [[nodiscard]] size_t active_zone_mob_count() const {
    return active_zone_mob_count_;
  }
  [[nodiscard]] std::span<const MobGen> gens() const { return gens_; }
  [[nodiscard]] bool buffed() const { return buffed_; }
  [[nodiscard]] const MobCapacity& capacity() const { return capacity_; }
  void IncreasePopulation(int32_t percent);
  // Only before the first spawn, like IncreasePopulation
  void ApplyServerRates(double capacity_rate, double spawn_rate);
  void set_ref_image_mobs(std::span<const MobImageOverride> images) {
    ref_image_mobs_ = images;
  }

  // The first user arrived. The field's first call starts the regenStart waits
  void SpawnInitial(FieldClock::time_point now, DayTime day_time,
                    const UserPool& users, util::Rng* rng);
  // Due timed lives and the capacity refill, only while the field has users
  void Update(FieldClock::time_point now, DayTime day_time,
              const UserPool& users, util::Rng* rng);
  // A mob with no MobGen, such as a revive, at a point of the field
  ObjectId SpawnAt(const wz::MobTemplate& mob_template,
                   const mob::MobSpawn& spawn, mob::MobAppearType appear,
                   int32_t appear_option, const UserPool& users);
  // A summon skill's mob, which counts toward its caster's limit
  ObjectId SpawnSummoned(const wz::MobTemplate& mob_template,
                         const mob::MobSpawn& spawn, mob::MobAppearType appear,
                         ObjectId summoner, bool link_hp,
                         const UserPool& users);
  // A revive that keeps the dead mob's behavior object
  ObjectId SpawnCarried(const wz::MobTemplate& mob_template,
                        const mob::MobSpawn& spawn, ObjectId dead_mob,
                        std::unique_ptr<mob::MobBehavior> behavior,
                        const UserPool& users);
  ObjectId SpawnScaledRevive(std::shared_ptr<const wz::MobTemplate> scaled,
                             const mob::MobSpawn& spawn, ObjectId dead_mob,
                             std::unique_ptr<mob::MobBehavior> behavior,
                             const UserPool& users);
  // A mob the caller built, such as one with an owned template. Never respawns
  ObjectId SpawnPrepared(mob::Mob mob, mob::MobAppearType appear,
                         const UserPool& users);
  // The template a spawn gets here: the buffed or observed one, or the WZ one
  [[nodiscard]] const wz::MobTemplate* ChannelTemplateOf(
      int32_t template_id) const;
  [[nodiscard]] const wz::MobTemplate* HitTemplateOf(const mob::Mob* mob,
                                                     int32_t template_id) const;
  // A split body's dummy leaves with it, the same way
  void Remove(ObjectId object_id, mob::MobLeaveType leave_type,
              FieldClock::time_point now, const UserPool& users);
  // A dummy at the body's point that enters with SeperateSoulC. 0: refused
  ObjectId SpawnSeperateSoul(ObjectId body, const mob::SeperateSoulSplit& split,
                             const UserPool& users);
  // Drops the body's link and its dummy. False when the body had no link
  bool EndSeperateSoul(ObjectId body, mob::MobLeaveType leave,
                       FieldClock::time_point now, const UserPool& users);
  [[nodiscard]] const mob::SeperateSoulLinks& seperate_souls() const {
    return seperate_souls_;
  }
  // Live mobs a summon skill of this caster spawned
  [[nodiscard]] size_t CountSummoned(ObjectId summoner) const;
  [[nodiscard]] size_t CountSummoned(ObjectId summoner,
                                     std::span<const int32_t> templates) const;
  // While an encounter runs, every spawn reaches the drain, not only AI mobs
  void set_report_all_spawns(const bool report) { report_all_spawns_ = report; }
  // Every changeableMob spawn takes the scaler's stats. Null: WZ stats
  void set_mob_scaler(mob::ChangeableMobScaler* scaler) {
    mob_scaler_ = scaler;
  }
  [[nodiscard]] const mob::ChangeableMobScaler* mob_scaler() const {
    return mob_scaler_;
  }
  // Off: no Map.wz life spawns or comes back, the first fill included
  void set_respawn(const bool on) {
    respawn_ = on;
    if (on) {
      next_due_regen_ = FieldClock::time_point{};
    }
  }
  [[nodiscard]] bool respawn() const { return respawn_; }
  // Each wanted Map.wz life spawns once at the first user and never again
  void set_single_spawn(bool (*const wanted)(int32_t template_id)) {
    single_spawn_ = wanted;
    respawn_ = false;
  }
  // Only these templates come back. Empty: all. False past the cap
  bool SetRespawnTemplates(std::span<const int32_t> template_ids);
  // False when the disabled set is full
  bool SetSpawnRectEnabled(const SpawnRect& rect, bool enabled);

  void SendEnterField(const user::User& user, FieldClock::time_point now) const;
  void OnUserEnter(const user::User& user, const UserPool& users);
  void OnUserLeave(const user::User& user, const UserPool& users);
  void OnMobAggroOwnerChanged(const UserPool& users,
                              FieldClock::time_point now);
  // CP 642: control moves, with aggro, to a requester the server finds closer
  MobApplyControlResult ApplyControl(ObjectId object_id,
                                     const user::User& requester,
                                     const UserPool& users,
                                     FieldClock::time_point now);
  bool ForceController(ObjectId object_id, const user::User& controller,
                       const UserPool& users, FieldClock::time_point pin_until,
                       FieldClock::time_point now);

  // Spawns and controller changes of mobs with a behavior, for the drain
  [[nodiscard]] std::vector<MobBehaviorEvent>& behavior_events() {
    return behavior_events_;
  }

 private:
  // Live mobs of one Map.wz mobAliveReq template
  struct AliveRequirement {
    int32_t template_id = 0;
    int32_t alive = 0;
  };

  void SpawnDue(FieldClock::time_point now, DayTime day_time,
                const UserPool& users);
  void Refill(FieldClock::time_point now, DayTime day_time,
              const UserPool& users, util::Rng* rng);
  [[nodiscard]] bool CanSpawn(const MobGen& gen, DayTime day_time) const;
  void Spawn(MobGen& gen, uint32_t gen_index, mob::MobAppearType appear,
             const UserPool& users);
  ObjectId Insert(mob::Mob mob, mob::MobAppearType appear,
                  const UserPool& users,
                  std::unique_ptr<mob::MobBehavior> carried);
  void CountAlive(int32_t template_id, int32_t delta);
  void AdjustSummonerCount(ObjectId summoner, int32_t delta);
  void NoteControllerChange(const mob::Mob& mob, uint32_t old_controller);
  void TransferControl(mob::Mob& mob, const user::User& controller,
                       const UserPool& users, FieldClock::time_point now);

  ObjectSlots<mob::Mob> mobs_;
  std::vector<FieldClock::time_point> deadlines_;
  FieldClock::time_point min_deadline_ = FieldClock::time_point::max();
  std::vector<std::pair<ObjectId, uint32_t>> summoner_counts_;
  size_t active_zone_mob_count_ = 0;
  int32_t field_id_ = 0;
  bool buffed_ = false;
  std::vector<MobGen> gens_;
  std::vector<wz::FieldLife> extra_mobs_;
  std::vector<uint32_t> timed_gens_;
  FieldClock::time_point next_due_regen_ = FieldClock::time_point::max();
  std::vector<uint32_t> refill_candidates_;
  std::vector<AliveRequirement> alive_requirements_;
  std::vector<MobBehaviorEvent> behavior_events_;
  mob::SeperateSoulLinks seperate_souls_;
  MobCapacity capacity_;
  std::chrono::milliseconds create_interval_{};
  FieldClock::time_point next_create_;
  bool started_ = false;
  bool report_all_spawns_ = false;
  bool respawn_ = true;
  bool (*single_spawn_)(int32_t template_id) = nullptr;
  mob::ChangeableMobScaler* mob_scaler_ = nullptr;
  std::span<const MobImageOverride> ref_image_mobs_;
  std::array<int32_t, constants::kMaxRespawnTemplates> respawn_templates_{};
  size_t respawn_template_count_ = 0;
  std::array<SpawnRect, constants::kMaxDisabledSpawnRects> disabled_rects_{};
  size_t disabled_rect_count_ = 0;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_POOL_MOB_POOL_H_
