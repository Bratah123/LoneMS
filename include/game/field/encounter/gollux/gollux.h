#ifndef LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_GOLLUX_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_GOLLUX_GOLLUX_H_

#include <array>
#include <optional>

#include "game/field/encounter/encounter.h"
#include "game/field/encounter/gollux/hazards.h"
#include "game/field/encounter/gollux/reward.h"
#include "game/field/encounter/gollux/rooms.h"
#include "game/field/field_state.h"

namespace lonems::game::field {

[[nodiscard]] bool LoadGiantBoss(const wz::GameData& data);

class GiantBossEncounter final : public Encounter {
 public:
  [[nodiscard]] static GiantBossEncounter* Find(const Field& field);
  [[nodiscard]] static GiantBossEncounter* From(const user::User& user);
  [[nodiscard]] ObjectId ActiveBoss(int32_t field_id) const;
  void BeginViewer(user::User& user);
  void SyncViewer(user::User& user, FieldClock::time_point now);
  void TimerExpired(const user::User& user, FieldClock::time_point now);

  void OnFieldCreated(Field& field) override;
  void OnMemberLeaving(user::User& user) override;
  void OnUserLeaving(EncounterContext& context, user::User& user,
                     int32_t field_id) override;
  void OnMobRemoved(EncounterContext& context, const mob::Mob& mob,
                    int32_t field_id) override;
  void OnMobAttack(EncounterContext& context, const mob::Mob& mob,
                   int32_t field_id, int32_t slot) override;
  void OnReactorRectInMob(EncounterContext& context,
                          const EncounterReactorContact& contact) override;
  void OnCatchDebuffCollision(EncounterContext& context, uint32_t character_id,
                              int32_t field_id, uint32_t key) override;
  void OnUserDazzleHit(EncounterContext& context, uint32_t character_id,
                       int32_t field_id, int32_t template_id) override;
  bool ApplyUserDisease(EncounterContext& context,
                        const EncounterDisease& disease) override;
  bool AllowReactorClick(EncounterContext& context, uint32_t character_id,
                         int32_t field_id,
                         const EncounterReactorView& reactor) override;
  bool AllowPortalTeleport(EncounterContext& context, uint32_t character_id,
                           int32_t field_id, const wz::Portal& portal) override;
  std::optional<EncounterPortalRoute> RoutePortal(
      EncounterContext& context, uint32_t character_id, int32_t field_id,
      const wz::Portal& portal) override;

  void OnStart(EncounterContext& context) override;
  void OnUpdate(EncounterContext& context) override;
  void OnUserEnter(EncounterContext& context, uint32_t character_id,
                   int32_t field_id) override;
  void OnUserLeave(EncounterContext& context, uint32_t character_id,
                   int32_t field_id) override;
  void OnUserDie(EncounterContext& context, uint32_t character_id,
                 int32_t field_id) override;
  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  int32_t field_id) override;
  int64_t AdjustMobDamage(EncounterContext& context, const mob::Mob& mob,
                          int32_t field_id, uint32_t attacker, int64_t amount,
                          mob::MobDamageSource source) override;
  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                int32_t field_id, const mob::MobDeathEvent& event) override;
  void OnMobSkillUsed(EncounterContext& context, const mob::Mob& caster,
                      int32_t field_id, int32_t skill, int32_t level) override;
  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override;
  void OnEnd(EncounterContext& context, FieldInstanceEndReason reason) override;

 private:
  enum class Stage : uint8_t {
    kExplore,
    kJaw,
    kEyes,
    kJewel,
    kClearing,
    kLoot,
    kClosing
  };
  enum class Exchange : uint8_t { kWaiting, kSummoned, kCleared };
  struct Limb {
    ObjectId oid = 0;
    bool queued = false;
    bool end_pending = false;
    Exchange exchange = Exchange::kWaiting;
  };
  [[nodiscard]] bool fighting() const;
  void TrySpawn(EncounterContext& context, int32_t field_id);
  void UpdateLimb(EncounterContext& context, size_t index);
  void BeginCleanup(EncounterContext& context);
  void BeginLoot(EncounterContext& context);
  void SendClock(const user::User& user, FieldClock::time_point now) const;
  void SendClockToMembers(const FieldInstance& instance,
                          FieldClock::time_point now) const;

  Stage stage_ = Stage::kExplore;
  std::array<Limb, 3> limbs_{};
  uint8_t defeated_ = 0;
  uint8_t frozen_ = 0;
  uint8_t rank_ = 0;
  ObjectId head_oid_ = 0;
  bool head_queued_ = false;
  FieldClock::time_point deadline_;
  FieldClock::duration jewel_duration_{};
  GiantBossRooms rooms_;
  GiantBossHazards hazards_;
  GiantBossReward reward_;
};

}  // namespace lonems::game::field

#endif
