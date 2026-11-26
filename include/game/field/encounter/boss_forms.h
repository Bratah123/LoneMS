#ifndef LONEMS_GAME_FIELD_ENCOUNTER_BOSS_FORMS_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_BOSS_FORMS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>

#include "game/constants/boss/boss_constants.h"
#include "game/field/object_slots.h"
#include "game/mob/mob_fwd.h"

namespace lonems::util {
class Rng;
}

namespace lonems::wz {
struct MobSkillInfo;
struct MobSkillLevelData;
class MobTemplate;
}

namespace lonems::game::mob {
struct MobView;
}

namespace lonems::game::field {

class EncounterContext;
using FieldClock = std::chrono::steady_clock;

[[nodiscard]] bool IsBossFormBusy(const mob::MobView& view);
[[nodiscard]] std::chrono::milliseconds BossFormLongestAction(
    const wz::MobTemplate& mob);
[[nodiscard]] bool BossFormStepReady(const mob::MobView& view,
                                     FieldClock::time_point now,
                                     FieldClock::time_point deadline,
                                     std::chrono::milliseconds defer,
                                     FieldClock::time_point& retry_at);
[[nodiscard]] std::optional<FieldClock::time_point> QueueBossFormSpawn(
    EncounterContext& context, int32_t field_id, int32_t template_id,
    int32_t x, int32_t y, mob::MobAppearType appear, int64_t hp);

struct BossForm {
  int32_t template_id = 0;
  std::array<int32_t, constants::kMaxBossFormLinks> next{};
  size_t next_count = 0;
  mob::MobAppearType appear = mob::MobAppearType::kRegen;
  std::chrono::milliseconds period{};
  std::chrono::milliseconds longest_action{};
  int32_t skill_level = 0;
  bool linked = false;

  [[nodiscard]] std::span<const int32_t> links() const {
    return std::span(next).first(next_count);
  }
};

class BossFormPlan {
 public:
  [[nodiscard]] static std::expected<BossFormPlan, std::string> Build(
      int32_t first_template);

  [[nodiscard]] std::span<const BossForm> forms() const {
    return std::span(forms_).first(count_);
  }
  [[nodiscard]] const BossForm* Find(int32_t template_id) const;
  [[nodiscard]] int32_t first_template() const {
    return count_ > 0 ? forms_[0].template_id : 0;
  }
  [[nodiscard]] int64_t max_hp() const { return max_hp_; }

 private:
  [[nodiscard]] std::expected<void, std::string> Link(
      size_t source, const wz::MobSkillInfo& entry,
      const wz::MobSkillLevelData& data);

  std::array<BossForm, constants::kMaxBossForms> forms_;
  size_t count_ = 0;
  int64_t max_hp_ = 0;
};

enum class BossFormSpawn : uint8_t {
  kNotForm,
  kBound,
  kRemoved,
};

struct BossFormSwap {
  int32_t from_template = 0;
  int32_t to_template = 0;
  int64_t hp = 0;
  int64_t max_hp = 0;
};

class BossForms {
 public:
  BossForms() = default;
  explicit BossForms(const BossFormPlan& plan) : plan_(plan) {}

  bool Start(EncounterContext& context, int32_t field_id, int32_t x,
             int32_t y);
  BossFormSpawn OnSpawn(EncounterContext& context, const mob::Mob& mob,
                        int32_t field_id);
  void OnDamaged(const mob::Mob& mob, int32_t field_id);
  void OnHealed(const mob::Mob& mob, int32_t field_id);
  [[nodiscard]] bool Due(EncounterContext& context,
                         FieldClock::time_point now);
  [[nodiscard]] std::optional<BossFormSwap> Swap(EncounterContext& context,
                                                 util::Rng* rng);
  [[nodiscard]] bool IsLeaving(ObjectId mob_id) const;
  void Heal(EncounterContext& context, int64_t amount);
  [[nodiscard]] bool OnRemovedWithoutDeath(ObjectId mob_id,
                                           int32_t field_id);
  [[nodiscard]] bool OnDie(const mob::Mob& mob, int32_t field_id);

  [[nodiscard]] bool started() const { return started_; }
  [[nodiscard]] ObjectId live() const { return live_; }
  [[nodiscard]] int32_t template_id() const { return template_id_; }
  [[nodiscard]] int64_t hp() const { return hp_; }
  [[nodiscard]] int64_t max_hp() const { return plan_.max_hp(); }
  [[nodiscard]] bool spawn_pending() const { return spawn_pending_; }
  [[nodiscard]] FieldClock::time_point next_wake() const;

 private:
  void CopyLive(const mob::Mob& mob, int32_t field_id);
  void QueueSpawn(EncounterContext& context);

  BossFormPlan plan_;
  int32_t field_id_ = 0;
  ObjectId live_ = 0;
  ObjectId leaving_ = 0;
  int32_t template_id_ = 0;
  int64_t hp_ = 0;
  int32_t x_ = 0;
  int32_t y_ = 0;
  FieldClock::time_point next_swap_ = FieldClock::time_point::max();
  FieldClock::time_point swap_deadline_ = FieldClock::time_point::max();
  FieldClock::time_point retry_at_ = FieldClock::time_point::max();
  FieldClock::time_point bind_by_ = FieldClock::time_point::max();
  bool started_ = false;
  bool spawn_pending_ = false;
  bool killed_ = false;
};

}

#endif
