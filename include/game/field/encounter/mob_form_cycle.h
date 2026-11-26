#ifndef LONEMS_GAME_FIELD_ENCOUNTER_MOB_FORM_CYCLE_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_MOB_FORM_CYCLE_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/boss/boss_constants.h"
#include "game/field/object_slots.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_fwd.h"

namespace lonems::util {
class Rng;
}

namespace lonems::game::field {

class EncounterContext;
using FieldClock = std::chrono::steady_clock;

inline constexpr size_t kMaxFormCycleTemplates = 8;

enum class FormStep : uint8_t {
  kNone,
  kTransform,
  kReturn,
};

enum class FormSpawnBind : uint8_t {
  kNotForm,
  kBound,
  kRemoved,
};

struct FormSpawnResult {
  FormSpawnBind bind = FormSpawnBind::kNotForm;
  size_t body = 0;
};

enum class FormRemoval : uint8_t {
  kNotBody,
  kDeparted,
  kLiveLost,
};

struct FormRemovalResult {
  FormRemoval removal = FormRemoval::kNotBody;
  size_t body = 0;
};

struct FormStepResult {
  size_t body = 0;
  int32_t from_template = 0;
  int32_t to_template = 0;
  int64_t hp = 0;
  int64_t max_hp = 0;
  bool partner_stepped = false;
  int32_t partner_from = 0;
  int32_t partner_to = 0;
  size_t hats = 0;
};

struct FormPendingSpawn {
  int32_t template_id = 0;
  mob::MobAppearType appear = mob::MobAppearType::kRegen;
  int64_t hp = 0;
  FieldClock::time_point spawn_at = FieldClock::time_point::max();
  FieldClock::time_point bind_by = FieldClock::time_point::max();
  uint32_t order = 0;
  bool queued = false;
  bool active = false;
};

struct FormBody {
  int32_t field_id = 0;
  int32_t home_template = 0;
  ObjectId live = 0;
  ObjectId leaving = 0;
  ObjectId departed = 0;
  int32_t live_template = 0;
  int64_t hp = 0;
  int64_t max_hp = 0;
  int32_t x = 0;
  int32_t y = 0;
  FieldClock::time_point next_transform = FieldClock::time_point::max();
  FieldClock::time_point return_at = FieldClock::time_point::max();
  FieldClock::time_point active_at = FieldClock::time_point::min();
  FieldClock::time_point retry_at = FieldClock::time_point::min();
  FieldClock::time_point step_deadline = FieldClock::time_point::max();
  FormPendingSpawn pending;
  int32_t partner = -1;
  bool used = false;
  bool transformed = false;
  bool dead = false;
  bool step_forced = false;
};

class MobFormCycle {
 public:
  MobFormCycle() = default;
  explicit MobFormCycle(std::span<const int32_t> forms);

  bool Begin(EncounterContext& context, size_t body, int32_t field_id,
             int32_t home_template, int32_t x, int32_t y,
             mob::MobAppearType appear, int64_t hp,
             FieldClock::time_point next_transform);
  size_t Replace(EncounterContext& context, size_t source,
                 std::span<const int32_t> homes, int64_t hp,
                 mob::MobAppearType appear);
  bool Revive(EncounterContext& context, size_t body, int32_t template_id,
              int64_t hp, FieldClock::time_point next_transform,
              FieldClock::time_point return_at);
  void SetStepForced(size_t body, bool forced);
  void Stop();

  FormSpawnResult OnSpawn(EncounterContext& context, const mob::Mob& mob,
                          int32_t field_id);
  void OnDamaged(const mob::Mob& mob, int32_t field_id);
  void OnHealed(const mob::Mob& mob, int32_t field_id);
  [[nodiscard]] std::optional<size_t> OnDie(const mob::Mob& mob,
                                            int32_t field_id);
  [[nodiscard]] FormRemovalResult OnRemoved(ObjectId mob_id, int32_t field_id);

  void Pump(EncounterContext& context, FieldClock::time_point now);
  [[nodiscard]] FormStep Due(EncounterContext& context, size_t body,
                             FieldClock::time_point now);
  [[nodiscard]] std::optional<FormStepResult> Step(EncounterContext& context,
                                                   size_t body, FormStep step,
                                                   util::Rng* rng);
  static size_t CastHats(EncounterContext& context, int32_t field_id,
                         int32_t home_template);

  [[nodiscard]] bool IsForm(int32_t template_id) const;
  [[nodiscard]] bool IsLeaving(ObjectId mob_id) const;
  [[nodiscard]] bool InGap() const;
  [[nodiscard]] bool AllDead() const;
  [[nodiscard]] std::optional<size_t> FindLive(ObjectId mob_id,
                                               int32_t field_id) const;
  [[nodiscard]] int64_t CurrentHp(const EncounterContext& context,
                                  size_t body) const;
  [[nodiscard]] FieldClock::time_point NextWake() const;
  [[nodiscard]] const FormBody& body(size_t index) const {
    return bodies_[index];
  }
  [[nodiscard]] static constexpr size_t size() {
    return constants::kMaxFormBodies;
  }

 private:
  bool LeaveInto(EncounterContext& context, size_t body, int32_t target,
                 const mob::MobView& view);
  void SetPending(size_t body, int32_t template_id, mob::MobAppearType appear,
                  int64_t hp, FieldClock::time_point spawn_at);
  void QueuePending(EncounterContext& context, size_t body);
  void StartStepTimers(size_t body, FormStep step,
                       FieldClock::time_point now);
  [[nodiscard]] bool PartnerSteps(const EncounterContext& context,
                                  size_t body, int32_t with_mob,
                                  FieldClock::time_point now) const;
  [[nodiscard]] std::optional<int32_t> PickTarget(size_t body, FormStep step,
                                                  util::Rng* rng) const;

  std::array<FormBody, constants::kMaxFormBodies> bodies_;
  std::array<int32_t, kMaxFormCycleTemplates> forms_{};
  size_t form_count_ = 0;
  uint32_t next_order_ = 0;
};

}

#endif
