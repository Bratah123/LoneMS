#ifndef LONEMS_GAME_FIELD_ENCOUNTER_LOTUS_LOTUS_H_
#define LONEMS_GAME_FIELD_ENCOUNTER_LOTUS_LOTUS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/boss/lotus_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/fsm_skill_driver.h"
#include "game/field/encounter/obtacle_atom_rain.h"
#include "game/field/object_slots.h"
#include "net/packets/field/mob_pool_packet.h"

namespace lonems::wz {
struct MobSkillLevelData;
class MobTemplate;
}

namespace lonems::game::field {

inline constexpr FieldClock::time_point kLotusNever =
    FieldClock::time_point::max();

enum class LotusStep : uint8_t {
  kFighting,
  kPhaseDelay,
  kAwaitingRoom,
  kFinalDeath,
  kWhiteOut,
};

enum class LotusLaserChange : uint8_t {
  kNone,
  kReverse,
  kFaster,
  kSlower,
};

enum class LotusEffectKind : uint8_t {
  kBeamWarning,
  kBeamStrike,
  kSlabWarning,
  kSlabDrop,
  kFloor,
  kSphere,
  kUltimateWarning,
  kUltimateStrike,
  kPull,
  kPlate,
};

enum class LotusBallKind : uint8_t {
  kSlab,
  kSphere,
};

struct LotusDebrisKind {
  uint32_t type = 0;
  int32_t stun_seconds = 0;
};

struct LotusRoom {
  int32_t field_id = 0;
  int32_t body_template = 0;
  int64_t max_hp = 0;
  uint8_t entry_portal = 0;
  ObtacleAtomRain rain;
  bool rain_on = false;
  bool spawn_queued = false;
  int32_t spawn_attempts = 0;
  FieldClock::time_point spawn_retry_at = kLotusNever;
  ObjectId body_id = 0;
  FieldClock::time_point body_spawned_at;
  FsmSkillDriver driver;
};

struct LotusPendingEffect {
  LotusEffectKind kind = LotusEffectKind::kBeamWarning;
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  FieldClock::time_point due;
  uint8_t index = 0;
};

struct LotusDelayCast {
  ObjectId mob_id = 0;
  int32_t field_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  std::array<net::packets::mob_pool::MobSkillDelayRect,
             constants::kMaxLotusDelayRects>
      rects{};
  size_t rect_count = 0;
  bool steps_left = false;
  FieldClock::time_point busy_until = FieldClock::time_point::min();
};

struct LotusBall {
  uint32_t id = 0;
  LotusBallKind kind = LotusBallKind::kSlab;
  int32_t field_id = 0;
  ObjectId mob_id = 0;
  int32_t level = 0;
  int32_t left = 0;
  int32_t right = 0;
  int32_t vx = 0;
  int32_t vy = 0;
  FieldClock::time_point sent_at;
  FieldClock::time_point hittable_until;
  FieldClock::time_point expires;
  bool spent = false;
};

struct LotusSphereHit {
  uint32_t ball_id = 0;
  uint32_t character_id = 0;
  FieldClock::time_point at;
};

struct LotusLaserPattern {
  int32_t skill = 0;
  int32_t level = 0;
  int32_t base_step = 0;
  int32_t step = 0;
  bool increasing = true;
  bool started = false;
  std::chrono::milliseconds roll_period{};
  FieldClock::time_point fallback_at = kLotusNever;
  FieldClock::time_point next_roll = kLotusNever;
  LotusLaserChange pending = LotusLaserChange::kNone;
  int32_t pending_level = 0;
  FieldClock::time_point apply_by = kLotusNever;
  FieldClock::time_point resume_at = kLotusNever;
};

struct LotusPacing {
  std::chrono::milliseconds notice{};
  std::chrono::milliseconds laser_fallback{};
  int32_t laser_change = 0;
  int32_t laser_reverse = 0;
  int32_t laser_faster = 0;
  std::chrono::milliseconds laser_hold{};
  int32_t laser_max_step = 0;
  int32_t laser_reverse_level = 0;
  int32_t laser_step_low_level = 0;
  int32_t laser_step_high_level = 0;
  std::chrono::milliseconds bot_interval{};
  int32_t bot_limit = 0;
  std::chrono::milliseconds bot_first{};
  int32_t debris_stun_level = 0;
  int32_t beam_count = 0;
  std::chrono::milliseconds slab_fall{};
  std::chrono::milliseconds floor_delay{};
  std::chrono::milliseconds sphere_rehit{};
  std::chrono::milliseconds ultimate_first{};
  std::chrono::milliseconds skill_gap{};
  std::chrono::milliseconds strike_grace{};
  std::chrono::seconds wipe{};
  std::chrono::milliseconds white_out{};
};

class LotusEncounter final : public Encounter {
 public:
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
  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                int32_t field_id, const mob::MobDeathEvent& event) override;
  void OnMobSkillUsed(EncounterContext& context, const mob::Mob& mob,
                      int32_t field_id, int32_t skill, int32_t level) override;
  bool OnSignal(EncounterContext& context, ObjectId mob_id, int32_t field_id,
                int32_t signal, int64_t value) override;
  EncounterSkillObjectHitResult OnUserHitBySkillObject(
      EncounterContext& context, const EncounterSkillObjectHit& hit) override;
  void OnObtacleAtomHit(EncounterContext& context, uint32_t character_id,
                        int32_t field_id, uint32_t atom_type) override;
  void OnEnd(EncounterContext& context, FieldInstanceEndReason reason) override;

 private:
  [[nodiscard]] bool Prepare(EncounterContext& context);
  [[nodiscard]] bool ReadRooms(EncounterContext& context);
  [[nodiscard]] bool ReadBodies(EncounterContext& context);
  [[nodiscard]] bool ReadPacing(EncounterContext& context);
  [[nodiscard]] bool ReadLaserPacing(EncounterContext& context);
  [[nodiscard]] bool ReadSkillPacing(EncounterContext& context);
  [[nodiscard]] bool PrepareRains(EncounterContext& context);
  [[nodiscard]] bool ReadDebrisKinds(EncounterContext& context,
                                     ObtacleAtomRainPlan& plan);
  [[nodiscard]] bool ReadDebrisMotion(EncounterContext& context,
                                      ObtacleAtomRainPlan& plan);
  [[nodiscard]] bool PrepareDrivers(EncounterContext& context);

  [[nodiscard]] std::optional<size_t> RoomIndexOf(int32_t field_id) const;
  [[nodiscard]] bool IsBody(const mob::Mob& mob, size_t room) const;
  [[nodiscard]] LotusRoom& current_room() { return rooms_[room_index_]; }
  [[nodiscard]] const LotusRoom& current_room() const {
    return rooms_[room_index_];
  }
  void QueueBodySpawn(EncounterContext& context, size_t room);
  void BindBody(EncounterContext& context, const mob::Mob& mob, size_t room);
  void OnBodyDied(EncounterContext& context, const mob::Mob& mob, size_t room);
  void StopRoom(EncounterContext& context, size_t room);
  void StepFlow(EncounterContext& context, FieldClock::time_point now);
  void WarpToNextRoom(EncounterContext& context);
  void StartWhiteOut(EncounterContext& context, FieldClock::time_point now);
  void FinishCleared(EncounterContext& context);
  void CheckWipe(EncounterContext& context);
  static void LockMembersForWeek(EncounterContext& context);
  void SkipBody(EncounterContext& context, uint32_t character_id);
  void RearmWake(FieldClock::time_point now);
  void QueueBodyAction(EncounterContext& context, size_t room,
                       const mob::MobActionBody& body) const;

  [[nodiscard]] bool PrepareCore(EncounterContext& context);
  void OnCoreBound(EncounterContext& context, FieldClock::time_point now);
  void UpdateCore(EncounterContext& context, FieldClock::time_point now);
  void WatchLaser(EncounterContext& context, FieldClock::time_point now);
  void RollLaser(EncounterContext& context, FieldClock::time_point now);
  [[nodiscard]] LotusLaserChange PickLaserChange(
      const EncounterContext& context) const;
  [[nodiscard]] LotusLaserChange UsableLaserChange(
      LotusLaserChange change) const;
  [[nodiscard]] int32_t LaserCarrierLevel(LotusLaserChange change) const;
  void BeginLaserChange(EncounterContext& context, LotusLaserChange change,
                        FieldClock::time_point now);
  void ApplyLaserChange(EncounterContext& context, FieldClock::time_point now);
  void ResumeLaser(EncounterContext& context, FieldClock::time_point now);
  void OnLaserControlCast(EncounterContext& context, int32_t level,
                          FieldClock::time_point now);
  void ForceLaserChange(EncounterContext& context, LotusLaserChange change);
  void CastBots(EncounterContext& context, FieldClock::time_point now);
  [[nodiscard]] std::optional<int32_t> LaserAngleNow(
      const EncounterContext& context, FieldClock::time_point now) const;
  [[nodiscard]] FieldClock::time_point next_core_due() const;

  void OnBodySkillUsed(EncounterContext& context, const mob::Mob& mob,
                       size_t room, int32_t skill, int32_t level);
  void UpdateEffects(EncounterContext& context, FieldClock::time_point now);
  void UpdateBodyFsm(EncounterContext& context, FieldClock::time_point now);
  void RunEffect(EncounterContext& context, const LotusPendingEffect& effect,
                 FieldClock::time_point now);
  bool QueueEffect(EncounterContext& context, const LotusPendingEffect& effect);
  void DropRoomEffects(int32_t field_id);
  [[nodiscard]] bool DelayRunsFor(ObjectId mob_id,
                                  FieldClock::time_point now) const;
  void ExtendDelay(EncounterContext& context, const LotusPendingEffect& effect,
                   FieldClock::time_point busy_until);
  void FinishDelay(const LotusPendingEffect& effect);
  [[nodiscard]] bool ClaimDelay(EncounterContext& context, const mob::Mob& mob,
                                int32_t field_id, int32_t skill, int32_t level,
                                FieldClock::time_point busy_until);
  static void HoldOtherDelaySkills(EncounterContext& context,
                                   const mob::Mob& mob, int32_t field_id,
                                   int32_t skill, int32_t level,
                                   FieldClock::time_point busy_until);
  void SendBeamWarning(EncounterContext& context,
                       const LotusPendingEffect& effect,
                       const wz::MobSkillLevelData& data,
                       FieldClock::time_point now);
  void StrikeBeams(EncounterContext& context, const LotusPendingEffect& effect,
                   const wz::MobSkillLevelData& data);
  void SendSlabWarning(EncounterContext& context,
                       const LotusPendingEffect& effect,
                       const wz::MobSkillLevelData& data,
                       FieldClock::time_point now);
  void DropSlabs(EncounterContext& context, const LotusPendingEffect& effect,
                 const wz::MobSkillLevelData& data, FieldClock::time_point now);
  void LayFloor(EncounterContext& context, const LotusPendingEffect& effect,
                const wz::MobSkillLevelData& data);
  void LaunchSphere(EncounterContext& context, const LotusPendingEffect& effect,
                    const wz::MobSkillLevelData& data,
                    FieldClock::time_point now);
  void SendUltimateWarning(EncounterContext& context,
                           const LotusPendingEffect& effect,
                           const wz::MobSkillLevelData& data,
                           FieldClock::time_point now);
  void StrikeUltimate(EncounterContext& context,
                      const LotusPendingEffect& effect,
                      const wz::MobSkillLevelData& data,
                      FieldClock::time_point now);
  static void LayPull(EncounterContext& context,
                      const LotusPendingEffect& effect,
                      const wz::MobSkillLevelData& data);
  void LayPlate(EncounterContext& context, const LotusPendingEffect& effect,
                const wz::MobSkillLevelData& data);
  static void StrikeUsersIn(
      EncounterContext& context, int32_t field_id,
      std::span<const net::packets::mob_pool::MobSkillDelayRect> rects,
      int32_t percent, std::optional<int32_t> toss_vy, ObjectId mob_id);
  [[nodiscard]] uint32_t NextBallId();
  [[nodiscard]] LotusBall* AddBall(FieldClock::time_point now);
  [[nodiscard]] EncounterSkillObjectHitResult HitBySkillObject(
      EncounterContext& context, const EncounterSkillObjectHit& hit);
  [[nodiscard]] bool TakeSphereHit(uint32_t ball_id, uint32_t character_id,
                                   FieldClock::time_point now);
  void SendLiveSpheres(EncounterContext& context, uint32_t character_id,
                       int32_t field_id, FieldClock::time_point now) const;
  void CastBodySkill(EncounterContext& context, uint32_t character_id,
                     int32_t skill, int32_t level);
  [[nodiscard]] FieldClock::time_point next_effect_due() const;

  bool ready_ = false;
  LotusStep step_ = LotusStep::kFighting;
  size_t room_index_ = 0;
  std::array<LotusRoom, constants::kLotusRoomCount> rooms_{};
  int32_t fallen_body_ = 0;
  LotusPacing pacing_;
  std::array<LotusDebrisKind, constants::kMaxLotusDebrisKinds> debris_{};
  size_t debris_count_ = 0;
  FieldClock::time_point notice_at_ = kLotusNever;
  FieldClock::time_point flow_at_ = kLotusNever;
  bool wiped_ = false;
  bool wipe_check_pending_ = false;
  bool core_commanded_ = false;

  LotusLaserPattern laser_;
  std::array<int32_t, constants::kMaxLotusBots> bot_templates_{};
  size_t bot_count_ = 0;
  int32_t bot_level_ = 0;
  FieldClock::time_point next_bot_check_ = kLotusNever;

  std::array<LotusPendingEffect, constants::kMaxLotusPendingEffects> effects_{};
  size_t effect_count_ = 0;
  LotusDelayCast delay_;
  std::array<LotusBall, constants::kMaxLotusBalls> balls_{};
  std::array<LotusSphereHit, constants::kMaxLotusSphereHits> sphere_hits_{};
  uint32_t next_ball_id_ = 1;
};

}

#endif
