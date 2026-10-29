#ifndef LONEMS_GAME_MOB_MOB_BEHAVIOR_H_
#define LONEMS_GAME_MOB_MOB_BEHAVIOR_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

#include "game/constants/mob_skill_constants.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "util/rng.h"
#include "wz/mob_info.h"

namespace lonems::game::field {
class Field;
}  // namespace lonems::game::field

namespace lonems::game::mob {

class MobBehaviorContext;

// What the WZ effect of a cast does once a behavior has seen it
enum class MobSkillEffectMode : uint8_t {
  kWz,
  kSkipWzEffect,
};

// What happens to one Mob.wz revive when its mob dies
enum class MobReviveChoice : uint8_t {
  kSpawn,
  kCarry,
  kSuppress,
};

// Where a mob's damage came from
enum class MobDamageSource : uint8_t {
  kAttack,
  kSummonAttack,
  kInstantKill,
  kBehavior,
};

struct MobDamagedEvent {
  uint32_t attacker = 0;
  int64_t dealt = 0;
  MobDamageSource source = MobDamageSource::kAttack;
  uint8_t hp_percent_before = 0;
  uint8_t hp_percent_after = 0;
};

struct MobDeathEvent {
  uint32_t last_hitter = 0;
  MobDamageSource source = MobDamageSource::kAttack;
  // What the killing blow took
  int64_t dealt = 0;
};

struct MobSkillEffectResult {
  MobSkillCast cast;
  MobSkillFamily family = MobSkillFamily::kUnsupported;
  // False when the behavior skipped the WZ effect
  bool applied = false;
  uint8_t mobs_affected = 0;
  uint8_t users_affected = 0;
  int64_t hp_healed = 0;
};

// A copy of another mob's state, safe to keep past the call
struct MobView {
  uint32_t object_id = 0;
  int32_t template_id = 0;
  int64_t hp = 0;
  int64_t max_hp = 0;
  uint8_t hp_percent = 0;
  int16_t x = 0;
  int16_t y = 0;
  uint32_t controller = 0;
  bool alive = false;
};

struct CommandSkillAction {
  uint8_t slot = 0;
};

struct SetMobStatsAction {
  uint32_t target = 0;
  std::array<MobTemporaryStatEntry, constants::kMaxMobActionStats> entries{};
  uint8_t count = 0;
};

struct ResetMobStatsAction {
  uint32_t target = 0;
  MobStatFlags flags;
};

struct HealMobAction {
  uint32_t target = 0;
  int64_t amount = 0;
};

struct SetZoneAction {
  int32_t zone = 0;
};

struct SignalMobAction {
  uint32_t target = 0;
  int32_t signal = 0;
  int64_t value = 0;
};

struct SignalEncounterAction {
  int32_t signal = 0;
  int64_t value = 0;
};

using MobActionBody =
    std::variant<CommandSkillAction, SetMobStatsAction, ResetMobStatsAction,
                 HealMobAction, SetZoneAction, SignalMobAction,
                 SignalEncounterAction>;

// One request of a behavior, applied by its own field after the hook returns
struct MobAction {
  uint32_t source = 0;
  std::string_view behavior;
  MobActionBody body;
};

// One per Field, never shared. A drain empties it before the entry returns
class MobActionQueue {
 public:
  // False when the queue is full
  bool Push(const MobAction& action);
  // nullopt when the queue is empty
  std::optional<MobAction> Pop();
  [[nodiscard]] size_t size() const { return size_; }
  [[nodiscard]] bool empty() const { return size_ == 0; }
  // Drops every queued action. How many were dropped
  size_t Clear();

  // Field entry points nest. Only the outermost one drains
  void Enter() { ++depth_; }
  void Leave() { --depth_; }
  [[nodiscard]] int32_t depth() const { return depth_; }

  // Actions refused because the queue was full, since the last take
  void NoteRefused(std::string_view behavior);
  [[nodiscard]] size_t TakeRefused(std::string_view& behavior);

 private:
  std::array<MobAction, constants::kMaxQueuedMobActions> actions_{};
  size_t head_ = 0;
  size_t size_ = 0;
  int32_t depth_ = 0;
  size_t refused_ = 0;
  std::string_view refused_by_;
};

// Server-only mob AI. A null behavior is the WZ default, with no object
class MobBehavior {
 public:
  explicit MobBehavior(const wz::MobTemplate& mob_template);
  virtual ~MobBehavior();
  MobBehavior(const MobBehavior&) = delete;
  MobBehavior& operator=(const MobBehavior&) = delete;
  MobBehavior(MobBehavior&&) = delete;
  MobBehavior& operator=(MobBehavior&&) = delete;

  // The registered type name, for logs and !mobai
  [[nodiscard]] std::string_view name() const { return name_; }
  // False when a RequireSkillSlot missed or the thresholds are bad
  [[nodiscard]] bool valid() const;
  [[nodiscard]] std::span<const uint8_t> hp_thresholds() const {
    return std::span(hp_thresholds_).first(hp_threshold_count_);
  }
  // time_point::max() when the behavior asked for no wake
  [[nodiscard]] MobStatClock::time_point wake_at() const { return wake_at_; }
  // Every live behavior object, for leak checks
  [[nodiscard]] static size_t LiveCount();
  // Field::Update once the wake is due: clears it, then runs OnUpdate
  void Wake(const Mob& self, MobBehaviorContext& context);

  virtual void OnSpawn(const Mob& self, MobBehaviorContext& context);
  virtual void OnUpdate(const Mob& self, MobBehaviorContext& context);
  // The amount to deal. 0 gates the damage
  virtual int64_t AdjustDamage(const Mob& self, MobBehaviorContext& context,
                               uint32_t attacker, int64_t amount);
  virtual void OnDamaged(const Mob& self, MobBehaviorContext& context,
                         const MobDamagedEvent& event);
  virtual void OnHpThreshold(const Mob& self, MobBehaviorContext& context,
                             uint8_t threshold);
  virtual std::optional<MobSkillCommand> PickNextSkill(
      const Mob& self, MobBehaviorContext& context,
      const MobSkillPickContext& pick);
  virtual MobSkillEffectMode OnSkillCast(const Mob& self,
                                         MobBehaviorContext& context,
                                         const MobSkillCast& cast);
  virtual void OnSkillEffect(const Mob& self, MobBehaviorContext& context,
                             const MobSkillEffectResult& result);
  virtual void OnStatusChanged(const Mob& self, MobBehaviorContext& context,
                               const MobStatFlags& set,
                               const MobStatFlags& reset);
  virtual void OnControllerChange(const Mob& self, MobBehaviorContext& context,
                                  uint32_t old_controller);
  virtual void OnUserEnter(const Mob& self, MobBehaviorContext& context,
                           uint32_t character_id);
  virtual void OnUserLeave(const Mob& self, MobBehaviorContext& context,
                           uint32_t character_id);
  virtual void OnSignal(const Mob& self, MobBehaviorContext& context,
                        int32_t signal, int64_t value);
  virtual void OnDeath(const Mob& self, MobBehaviorContext& context,
                       const MobDeathEvent& event);
  virtual MobReviveChoice ChooseRevive(const Mob& self,
                                       MobBehaviorContext& context,
                                       int32_t revive_template_id);

 protected:
  // Constructor only: the slot of (skill, level) in Mob.wz info/skill
  std::optional<uint8_t> RequireSkillSlot(MobSkillId skill, uint8_t level);
  // Constructor only: strictly descending, each 1-99
  void SetHpThresholds(std::initializer_list<uint8_t> thresholds);
  // OnUpdate runs once the earliest requested time passes
  void WakeAt(MobStatClock::time_point when);
  void ClearWake();

 private:
  friend std::unique_ptr<MobBehavior> CreateMobBehavior(
      const wz::MobTemplate& mob_template);
  friend bool FreezeMobBehaviors();

  const wz::MobTemplate* template_;
  std::string_view name_;
  std::array<uint8_t, constants::kMaxMobHpThresholds> hp_thresholds_{};
  size_t hp_threshold_count_ = 0;
  MobStatClock::time_point wake_at_ = MobStatClock::time_point::max();
  bool slots_valid_ = true;
  bool thresholds_valid_ = true;
  int32_t missing_skill_ = 0;
  int32_t missing_level_ = 0;
};

// The rest of the field, as a behavior hook sees it. Built per hook call
class MobBehaviorContext {
 public:
  MobBehaviorContext(field::Field& field, MobActionQueue* queue,
                     uint32_t mob_id, MobStatClock::time_point now,
                     std::string_view behavior);

  [[nodiscard]] MobStatClock::time_point now() const { return now_; }
  [[nodiscard]] uint32_t mob_id() const { return mob_id_; }
  // The behavior's registered name, or WZ for the default
  [[nodiscard]] std::string_view behavior() const { return behavior_; }
  // The field's generator, null when the channel has none
  [[nodiscard]] util::Rng* rng() const;
  [[nodiscard]] int32_t field_id() const;
  [[nodiscard]] bool in_instance() const;
  [[nodiscard]] size_t user_count() const;
  // Character ids in a rect relative to this mob, mirrored by its facing
  [[nodiscard]] size_t UsersInRect(const MobRect& relative,
                                   std::span<uint32_t> out) const;
  [[nodiscard]] std::optional<uint32_t> NearestUser() const;
  [[nodiscard]] std::optional<uint32_t> RandomUser() const;
  [[nodiscard]] size_t CountMobs(int32_t template_id) const;
  [[nodiscard]] size_t CountMobs(std::span<const int32_t> template_ids) const;
  [[nodiscard]] size_t FindMobs(int32_t template_id,
                                std::span<uint32_t> out) const;
  [[nodiscard]] std::optional<MobView> GetMob(uint32_t object_id) const;

  // A forced pending command on this mob, replacing a live one
  bool CommandSkill(uint8_t slot);
  bool SetMobStats(uint32_t target,
                   std::span<const MobTemporaryStatEntry> entries);
  bool ResetMobStats(uint32_t target, const MobStatFlags& flags);
  bool HealMob(uint32_t target, int64_t amount);
  bool SetZone(int32_t zone);
  bool SignalMob(uint32_t target, int32_t signal, int64_t value);
  bool SignalEncounter(int32_t signal, int64_t value);

 private:
  bool Queue(const MobActionBody& body);

  field::Field* field_;
  MobActionQueue* queue_;
  uint32_t mob_id_;
  MobStatClock::time_point now_;
  std::string_view behavior_;
};

// The hook sites call these, so a mob without a behavior pays no virtual call
[[nodiscard]] inline std::optional<MobSkillCommand> PickNextSkill(
    const Mob& mob, MobBehaviorContext& context,
    const MobSkillPickContext& pick) {
  MobBehavior* behavior = mob.behavior();
  return behavior == nullptr ? WzPickNextSkill(mob, context, pick)
                             : behavior->PickNextSkill(mob, context, pick);
}

[[nodiscard]] inline MobSkillEffectMode OnSkillCast(const Mob& mob,
                                                    MobBehaviorContext& context,
                                                    const MobSkillCast& cast) {
  MobBehavior* behavior = mob.behavior();
  return behavior == nullptr ? MobSkillEffectMode::kWz
                             : behavior->OnSkillCast(mob, context, cast);
}

[[nodiscard]] inline int64_t AdjustDamage(const Mob& mob,
                                          MobBehaviorContext& context,
                                          const uint32_t attacker,
                                          const int64_t amount) {
  MobBehavior* behavior = mob.behavior();
  return behavior == nullptr
             ? amount
             : behavior->AdjustDamage(mob, context, attacker, amount);
}

[[nodiscard]] inline MobReviveChoice ChooseRevive(
    const Mob& mob, MobBehaviorContext& context,
    const int32_t revive_template_id) {
  MobBehavior* behavior = mob.behavior();
  return behavior == nullptr
             ? MobReviveChoice::kSpawn
             : behavior->ChooseRevive(mob, context, revive_template_id);
}

using MobBehaviorFactory =
    std::unique_ptr<MobBehavior> (*)(const wz::MobTemplate& mob_template);

template <class Type>
std::unique_ptr<MobBehavior> MakeMobBehavior(
    const wz::MobTemplate& mob_template) {
  return std::make_unique<Type>(mob_template);
}

// Static init, or an E2E fixture between two freezes
void RegisterMobBehavior(int32_t template_id, MobBehaviorFactory factory,
                         std::string_view name);
// Sorts the table and drops every registration it refuses: a duplicate id,
// an id Mob.wz lacks, or a behavior that is not valid for its template
[[nodiscard]] bool FreezeMobBehaviors();
// nullptr when the template has no registration
[[nodiscard]] MobBehaviorFactory FindMobBehaviorFactory(int32_t template_id);
// The registered behavior of a new mob, or null for the WZ default
[[nodiscard]] std::unique_ptr<MobBehavior> CreateMobBehavior(
    const wz::MobTemplate& mob_template);

}  // namespace lonems::game::mob

#define LONEMS_MOB_BEHAVIOR_CONCAT_INNER(a, b) a##b
#define LONEMS_MOB_BEHAVIOR_CONCAT(a, b) LONEMS_MOB_BEHAVIOR_CONCAT_INNER(a, b)

#define LONEMS_MOB_BEHAVIOR_IMPL(counter, Type, ...)                        \
  [[maybe_unused]] static const bool LONEMS_MOB_BEHAVIOR_CONCAT(            \
      kLoneMSMobBehaviorRegistered, counter) = [] {                         \
    for (const int32_t template_id : {__VA_ARGS__}) {                       \
      ::lonems::game::mob::RegisterMobBehavior(                             \
          template_id, &::lonems::game::mob::MakeMobBehavior<Type>, #Type); \
    }                                                                       \
    return true;                                                            \
  }()

#define LONEMS_MOB_BEHAVIOR(Type, ...) \
  LONEMS_MOB_BEHAVIOR_IMPL(__COUNTER__, Type, __VA_ARGS__)

#endif  // LONEMS_GAME_MOB_MOB_BEHAVIOR_H_
