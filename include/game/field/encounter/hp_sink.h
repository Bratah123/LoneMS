#ifndef LONEMS_GAME_FIELD_ENCOUNTER_HP_SINK_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_HP_SINK_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/field/encounter/encounter.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

enum class HpSinkPolicy : uint8_t {
  kForwardDealt,
  kSyncFromParts,
};

enum class HpSinkMember : uint8_t {
  kNone,
  kPart,
  kStage,
  kLastStage,
};

struct HpSinkPart {
  int32_t template_id = 0;
  int32_t shell = 0;
  int64_t max_hp = 0;
  ObjectId mob_id = 0;
  bool spawned = false;
  bool alive = false;
};

struct HpSinkStage {
  int32_t template_id = 0;
  int64_t max_hp = 0;
};

inline constexpr size_t kMaxHpSinkParts = 16;
inline constexpr size_t kMaxHpSinkStages = 8;

class HpSink {
 public:
  explicit HpSink(HpSinkPolicy policy) : policy_(policy) {}

  [[nodiscard]] HpSinkPolicy policy() const { return policy_; }
  [[nodiscard]] int32_t field_id() const { return field_id_; }
  void set_field_id(int32_t field_id) { field_id_ = field_id; }
  [[nodiscard]] size_t part_count() const { return part_count_; }
  [[nodiscard]] size_t stage_count() const { return stage_count_; }
  [[nodiscard]] std::span<const HpSinkPart> parts() const {
    return std::span(parts_).first(part_count_);
  }
  [[nodiscard]] uint32_t last_attacker() const { return last_attacker_; }

  bool AddPart(int32_t template_id, int32_t shell, int64_t max_hp);
  bool AddStage(int32_t template_id, int64_t max_hp);

  HpSinkMember OnSpawn(const mob::Mob& mob, int32_t field_id);
  [[nodiscard]] int64_t AdjustSinkDamage(const mob::Mob& mob, int32_t field_id,
                                         int64_t amount,
                                         mob::MobDamageSource source) const;
  [[nodiscard]] bool OnDamaged(EncounterContext& context, const mob::Mob& mob,
                               int32_t field_id,
                               const mob::MobDamagedEvent& event) const;
  [[nodiscard]] bool OnHealed(const mob::Mob& mob, int32_t field_id,
                              int64_t healed) const;
  HpSinkMember OnDie(EncounterContext& context, const mob::Mob& mob,
                     int32_t field_id, const mob::MobDeathEvent& event);
  [[nodiscard]] bool AllowShellRevive(const EncounterContext& context,
                                      const mob::Mob& dead, int32_t field_id,
                                      int32_t revive_template_id) const;
  [[nodiscard]] bool Sync(EncounterContext& context, uint32_t attacker);
  [[nodiscard]] std::optional<uint32_t> TakePendingSync();
  [[nodiscard]] std::optional<ObjectId> FindLiveStage(
      const EncounterContext& context) const;
  [[nodiscard]] int64_t RemainingPartHp(const EncounterContext& context) const;

 private:
  void ForwardToStage(EncounterContext& context, int64_t dealt,
                      uint32_t attacker) const;
  [[nodiscard]] int64_t StageTarget(int64_t parts_remaining) const;
  [[nodiscard]] const HpSinkPart* FindPartByTemplate(int32_t template_id) const;
  [[nodiscard]] HpSinkPart* FindPartByTemplate(int32_t template_id);
  [[nodiscard]] HpSinkPart* FindPartByMob(ObjectId mob_id);
  [[nodiscard]] const HpSinkPart* FindPartByMob(ObjectId mob_id) const;
  [[nodiscard]] std::optional<size_t> FindStageIndex(int32_t template_id) const;

  HpSinkPolicy policy_;
  int32_t field_id_ = 0;
  std::array<HpSinkPart, kMaxHpSinkParts> parts_{};
  size_t part_count_ = 0;
  std::array<HpSinkStage, kMaxHpSinkStages> stages_{};
  size_t stage_count_ = 0;
  size_t live_stage_ = 0;
  std::optional<EncounterMobRef> forward_stage_;
  bool sync_pending_ = false;
  uint32_t pending_attacker_ = 0;
  uint32_t last_attacker_ = 0;
};

}

#endif
