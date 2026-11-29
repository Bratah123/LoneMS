#ifndef LONEMS_GAME_FIELD_FIELD_H_
#define LONEMS_GAME_FIELD_FIELD_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/mob/mob_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/pool/user_pool.h"
#include "game/item/item_fwd.h"
#include "game/mob/mob_fwd.h"
#include "user/user_fwd.h"
#include "util/fixed_vector.h"
#include "util/scope_exit.h"

namespace lonems::net::packets::field {
struct ObtacleAtomInfo;
}  // namespace lonems::net::packets::field

namespace lonems::net::packets::gather {
enum class GatherResult : int32_t;
}  // namespace lonems::net::packets::gather

namespace lonems::net::packets::mob_pool {
struct MobEscortStopSayInfo;
}  // namespace lonems::net::packets::mob_pool

namespace lonems::net::packets::stage {
struct FieldNotifier;
}  // namespace lonems::net::packets::stage

namespace lonems::net::packets::wvs_context {
class InventoryPickupBatch;
}  // namespace lonems::net::packets::wvs_context

namespace lonems::script {
class ScriptEngine;
}  // namespace lonems::script

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::world {
class Channel;
}  // namespace lonems::world

namespace lonems::wz {
class FieldTemplate;
class MobTemplate;
class SkillLevelData;
struct MobSkillInfo;
struct MobSkillLevelData;
struct Portal;
}  // namespace lonems::wz

namespace lonems::game::combat {
struct AttackDraws;
struct AttackReplayInput;
struct AttackRequest;
struct AttackResult;
struct CounterMob;
struct HitRequest;
struct MobHitLoss;
}  // namespace lonems::game::combat

namespace lonems::game::mob {
struct MobCastingFollowUp;
struct MobSkillSlot;
}  // namespace lonems::game::mob

namespace lonems::game::familiar {
struct FamiliarAttackRequest;
struct FamiliarSingleTargetAttackRequest;
}  // namespace lonems::game::familiar

namespace lonems::game::mini_room {
class MiniRoomPool;
}  // namespace lonems::game::mini_room

namespace lonems::game::pet {
struct PetDropPickUpRequest;
}  // namespace lonems::game::pet

namespace lonems::game::reward {
class RewardInfo;
struct ExpSharer;
struct FieldRewardModifiers;
struct RewardRates;
}  // namespace lonems::game::reward

namespace lonems::game::stat {
enum class CharacterTemporaryStat : uint16_t;
}  // namespace lonems::game::stat

namespace lonems::game::field {

using FieldClock = std::chrono::steady_clock;

struct AffectedArea;
class AffectedAreaPool;
class CookState;
class DebuffObjPool;
class DecomposerPool;
class DefenseGame;
class MultiStageState;
class DropPool;
class EmployeePool;
class Encounter;
struct EncounterMobArea;
class FallingCatcherPool;
class FieldAttackObjPool;
class FieldDataInfo;
class FieldInstance;
class FieldManager;
class FpsModeState;
class SideScrollFlyShooting;
class MobAttackGuard;
class MobPool;
class MovePath;
class NpcPool;
class ObtacleAtomPool;
class OpenGatePool;
class ReactorPool;
class RuneStonePool;
class SummonedPool;
class TaggedObjectPool;
class TownPortalPool;
struct AffectedAreaRect;
struct Ar01AreaPad;
struct DebuffObjRequest;
struct Drop;
struct DropPickUpRequest;
struct FallingCatcherCatch;
struct FallingCatcherHit;
struct FallingCatcherPoint;
struct FieldData;
struct InstanceReactorChanged;
struct NpcReloadCount;
struct ReactorHitRequest;
enum class FollowCharacterFailure : int32_t;
enum class MobApplyControlResult : uint8_t;
namespace star_planet {
class ScreenBoard;
}  // namespace star_planet

// What every field of one channel shares, owned by its FieldManager
struct FieldChannel {
  uint8_t channel_id = 0;
  const net::packets::stage::FieldNotifier* notifier = nullptr;
  script::ScriptEngine* script_engine = nullptr;
  // Swapped by !reload rewards. A kill keeps the snapshot it started with
  std::shared_ptr<const reward::RewardInfo> rewards;
  // Swapped by !reload fields, then every loaded field reloads its NPCs
  std::shared_ptr<const FieldDataInfo> field_data;
  util::Rng* rng = nullptr;
  BroadcastQueue* broadcast_queue = nullptr;
  // The channel's LP 317 world map notices of live elite bosses
  mob::EliteBossBoard* elite_boss_board = nullptr;
  const FieldManager* manager = nullptr;
  // Counts the users of Star Planet fields. Null outside a ChannelServer
  const world::Channel* world_channel = nullptr;
};

// A CP 641 MobMove request, decoded by the handler
struct MobMoveRequest {
  ObjectId object_id = 0;
  uint16_t ctrl_sn = 0;
  uint8_t flags = 0;
  uint8_t action = 0;
  uint32_t target_info = 0;
  std::span<const std::pair<int16_t, int16_t>> multi_target;
  std::span<const int16_t> rand_times;
  const MovePath* path = nullptr;
};

struct MobAreaAttackReport {
  ObjectId mob_id = 0;
  int32_t attack_index = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t delay_ms = 0;
};

// A CP 664 NpcMove request (CNpc::GenerateMovePath 0xB584C0)
struct NpcMoveRequest {
  ObjectId object_id = 0;
  int8_t action = 0;
  int8_t chat = 0;
  uint32_t duration = 0;
  const MovePath* path = nullptr;
};

// A CP 245 request (CUserLocal::TryRegisterTeleport 0x14D0C40)
struct PortalTeleportRequest {
  uint8_t field_key = 0;
  std::string_view portal_name;
  FieldPoint position;
  FieldPoint target_position;
};

// A CP 85 request from a portal (CField::SendTransferFieldRequest 0x79CAB0)
struct TransferFieldRequest {
  uint8_t field_key = 0;
  std::string_view portal_name;
  FieldPoint position;
};

// A CP 421 request (CUserLocal::SendMobZoneStateChangeRequest 0x149CA90)
struct MobZoneStateRequest {
  ObjectId mob_id = 0;
  int32_t x = 0;
  int32_t y = 0;
};

// One damage on a mob, from any source
struct MobDamageRequest {
  uint32_t attacker = 0;
  int64_t amount = 0;
  mob::MobDamageSource source = mob::MobDamageSource::kAttack;
  // Gets LP 776 for the mob, before its death. Null for nobody
  const user::User* show_hp_to = nullptr;
  // The attack's ATTACKINFO tDelay: the attacker's client shows the hit then
  std::chrono::milliseconds hit_delay{};
  bool reward = true;
  bool area_dot_tick = false;
};

// CMob::SetDamagedByMob 0xAE1410 and CMinion::DoAttackHostileMinion 0xA94860
struct MobAttackMobRequest {
  ObjectId attacker = 0;
  ObjectId target = 0;
  bool minion = false;
  int8_t attack = 0;
  int32_t damage = 0;
  bool left = false;
};

enum class MobHealNumber : uint8_t {
  kShown,
  kDrawnByAttacker,
};

struct MobDamageOutcome {
  // False when no live mob had the id
  bool applied = false;
  // The mob's behavior turned the whole amount away
  bool gated = false;
  int64_t dealt = 0;
  bool killed = false;
};

// A warp a mob skill or behavior asked for, run after the entry point returns
struct PendingFieldWarp {
  uint32_t character_id = 0;
  TransferTarget target;
};

// A reactor a user's item drop destroyed, whose script the manager runs
struct PendingReactorScript {
  uint32_t character_id = 0;
  ReactorHitResult hit;
};

struct PendingMobScript {
  uint32_t character_id = 0;
  int32_t template_id = 0;
};

inline constexpr size_t kMaxPendingPetVacuumUsers = 64;

inline constexpr size_t kMaxPendingMobScreenDamages = 8;

struct PendingMobScreenDamage {
  ObjectId caster_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  FieldClock::time_point due;
};

struct PendingMobAreaAttack {
  ObjectId mob_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  FieldPoint at;
  bool facing_left = false;
  FieldClock::time_point due;
};

inline constexpr size_t kMaxFieldWeatherText = 256;

struct FieldWeather {
  int32_t item_id = 0;
  std::array<char, kMaxFieldWeatherText> text{};
  size_t text_size = 0;
  std::optional<FieldClock::time_point> until;

  [[nodiscard]] std::string_view text_view() const {
    return {text.data(), text_size};
  }
};

struct RefusedMobAttackLog {
  ObjectId mob_id = 0;
  int32_t attack_index = mob::kNoMobAttackIndex;
  FieldClock::time_point quiet_until;
};

struct RecentLtrbDamageSkill {
  ObjectId mob_id = 0;
  int32_t skill = 0;
  int32_t level = 0;
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
  FieldClock::time_point sent_at;
  util::FixedVector<uint32_t, kMaxLtrbDamageHitUsers> hit_users;
};

struct RecentSelfDestruct {
  ObjectId mob_id = 0;
  int32_t template_id = 0;
  int32_t x = 0;
  int32_t y = 0;
  FieldClock::time_point at;
  util::FixedVector<uint32_t, kMaxLtrbDamageHitUsers> hit_users;
};

struct LaserHitStamp {
  uint32_t character_id = 0;
  FieldClock::time_point at;
};

enum class SkillObjectHitVerdict : uint8_t {
  kUnclaimed,
  kRefused,
  kAccepted,
};

struct SkillObjectHitCheck {
  SkillObjectHitVerdict verdict = SkillObjectHitVerdict::kUnclaimed;
  int32_t damage_percent = 0;
  std::string_view source;
  std::string_view refusal;
};

struct PendingMobCallSkill {
  ObjectId mob_id = 0;
  int16_t skill = 0;
  uint8_t level = 0;
  bool left = false;
  FieldClock::time_point due;
};

// A killed mob after it left the pool, for the kill counts and rewards
struct DeadMob {
  const wz::MobTemplate* mob_template = nullptr;
  ObjectId object_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  std::chrono::milliseconds hit_delay{};
  // Mob::GetRewardBonusRate at the death, added to its EXP and drop chances
  int32_t reward_bonus_r = 0;
  // Keeps an owned mob_template alive past the mob's removal
  std::shared_ptr<const wz::MobTemplate> owned_template;
  uint32_t gen_index = kNoMobGen;
  int16_t foothold = 0;
  int32_t elite_grade = mob::kNotElite;
  mob::EliteType elite_type = mob::EliteType::kNone;
};

struct VampDeathBinding {
  uint32_t character_id = 0;
  ObjectId chalice = 0;
  ObjectId caster = 0;
  int32_t level = 0;
  int64_t heal = 0;
  FieldClock::time_point deadline;
};

// is_event_vehicle_skill 0xC77BE0: the Skill.wz 8000 / 8001 vehicleID mounts
[[nodiscard]] bool IsEventVehicleSkill(int32_t skill_id);

struct FieldMobProfile {
  const wz::MobTemplate* mob_template = nullptr;
  int64_t max_hp = 0;
  int32_t maple_points = 0;
  bool buffed = false;
};

enum class ReactorDropKind : uint8_t {
  kPlain,
  kBossBox,
  // A quest item, sent only to its owner like a mob's quest drop
  kOwnerOnly,
};

// Client CField
class Field {
 public:
  // A null instance is the shared field
  Field(const wz::FieldTemplate& field_template, const FieldChannel& channel,
        FieldInstance* instance, FieldClock::time_point now);
  ~Field();
  Field(const Field&) = delete;
  Field& operator=(const Field&) = delete;
  Field(Field&&) = delete;
  Field& operator=(Field&&) = delete;

  [[nodiscard]] int32_t field_id() const { return field_id_; }
  [[nodiscard]] uint8_t channel_id() const { return channel_->channel_id; }
  [[nodiscard]] FieldInstance* instance() const { return instance_; }
  [[nodiscard]] FieldKey key() const {
    return {.field_id = field_id_, .instance = instance_id_};
  }
  [[nodiscard]] const wz::FieldTemplate& field_template() const {
    return *field_template_;
  }
  [[nodiscard]] const FieldStageState& stage_state() const {
    return stage_state_;
  }
  void set_field_custom(FieldCustom custom) {
    stage_state_.custom = std::move(custom);
  }

  // The only entry into a field: sends SetField and the field contents
  void AddUser(user::User& user, TransferTarget target,
               FieldClock::time_point now);
  // The only exit: clears every reference the field has to the user
  void RemoveUser(user::User& user, FieldClock::time_point now);
  void RequestFollowCharacter(user::User& passenger, uint32_t driver_id,
                              FieldClock::time_point now) const;
  void OnSetPassenserResult(user::User& driver, uint32_t passenger_id,
                            std::optional<FollowCharacterFailure> failure,
                            FieldClock::time_point now) const;
  void StopFollowing(user::User& participant) const;
  void PrepareFollowPortal(user::User& user, const Field& destination,
                           TransferTarget& target,
                           FieldClock::time_point now) const;
  // LP 628 to the party members in range when the vehicle has passenger seats
  void OnRideVehicleSet(user::User& user, FieldClock::time_point now) const;
  void OnRideVehicleReset(user::User& user) const;
  void OnMultiRideInviteResult(user::User& passenger, uint32_t driver_id,
                               bool accepted, FieldClock::time_point now) const;
  // LP 627 for every seat the user holds or gives
  void ReleaseMultiRide(user::User& user) const;

  // The sn of the start point portal nearest to position, else fallback
  [[nodiscard]] int32_t NearestStartPoint(const user::FieldPosition& position,
                                          int32_t fallback) const;

  // This field's file in the channel's snapshot, or null when it has none
  [[nodiscard]] const FieldData* field_data() const;
  // After a field data swap: NpcLeaveField / NpcEnterField for the changes
  NpcReloadCount ReloadFieldData();

  [[nodiscard]] bool empty() const { return user_pool_.empty(); }
  // A field with a Hired Merchant stays loaded and runs its time
  [[nodiscard]] bool has_entrusted_shops() const;
  // An empty field with a door still runs its door's time, and stays loaded
  [[nodiscard]] bool has_town_portals() const;
  void UpdateTownPortals(FieldClock::time_point now);
  // A live elite boss or a bonus stage keeps an empty field loaded
  [[nodiscard]] bool has_elite_activity() const;
  // The boss deadline and the bonus stage end, for an empty field
  void UpdateEliteWhileEmpty(FieldClock::time_point now);
  [[nodiscard]] const mob::FieldEliteState& elite_state() const;
  // !elite: an elite of the template at the floor under (x, y), next tick
  [[nodiscard]] bool QueueElite(int32_t template_id, int32_t x, int32_t y,
                                std::optional<int32_t> grade,
                                FieldClock::time_point now);
  // !elite: the boss as the next elite kill of the template would queue it
  [[nodiscard]] bool QueueEliteBoss(int32_t base_template_id, int32_t x,
                                    int32_t y);
  void SetEliteKills(int32_t kills);
  // !elite bonus: stage 3 now, whatever the stage was
  void StartEliteBonusStage(FieldClock::time_point now);
  // Stage 0: the boss and the falling items leave
  void EndEliteStage(FieldClock::time_point now);
  [[nodiscard]] FieldClock::time_point empty_since() const {
    return empty_since_;
  }

  // Client CField::Update
  void Update(FieldClock::time_point now);

  void OnUserMove(user::User& user, std::span<const uint8_t> raw_path,
                  const MovePath& path) const;
  // CP 524: stores the position and relays LP 514. Refused with no reply
  void OnFamiliarMove(user::User& user, uint8_t slot, uint32_t familiar_id,
                      std::span<const uint8_t> raw_path,
                      const MovePath& path) const;
  // CP 512: stores the companion's position and relays LP 500
  void OnDragonMove(user::User& user, std::span<const uint8_t> raw_path,
                    const MovePath& path) const;
  // CP 516: stores the android's position and relays LP 503
  void OnAndroidMove(user::User& user, std::span<const uint8_t> raw_path,
                     const MovePath& path) const;
  // CP 520: stores the FoxMan's position in the companion, relays LP 508
  void OnFoxManMove(user::User& user, std::span<const uint8_t> raw_path,
                    const MovePath& path) const;
  // CP 495: stores the skill pet's position and relays LP 521
  void OnSkillPetMove(user::User& user, uint32_t key, uint8_t field_key,
                      std::span<const uint8_t> raw_path,
                      const MovePath& path) const;
  // CP 496: relays LP 522, capped in rate and chat length
  void OnSkillPetAction(user::User& user, uint32_t key, uint8_t type,
                        uint8_t action, std::string_view chat,
                        std::chrono::steady_clock::time_point now) const;
  // CP 497: relays LP 523 only for the state the server holds
  void OnSkillPetState(const user::User& user, uint32_t key,
                       uint8_t state) const;
  // The user's per-job objects to everyone here, the user included
  void BroadcastRemoteView(const user::User& user) const;
  // CP 525 / 526: clamps to the exact bound, relays, deals, adds fatigue
  void OnFamiliarSingleTargetAttack(
      user::User& user,
      const familiar::FamiliarSingleTargetAttackRequest& request,
      FieldClock::time_point now);
  void OnFamiliarAttack(user::User& user,
                        const familiar::FamiliarAttackRequest& request,
                        FieldClock::time_point now);
  // Accepts a commanded cast, picks the next command and answers LP 766
  void OnMobMove(const user::User& controller, const MobMoveRequest& request,
                 bool next_attack_possible, FieldClock::time_point now);
  // CP 642. The reported priority is only logged, the server's own decides
  MobApplyControlResult OnMobApplyControl(const user::User& user,
                                          ObjectId mob_id,
                                          int32_t reported_priority,
                                          FieldClock::time_point now);
  // Relays LP 820 to every user who sees the NPC, the controller included
  void OnNpcMove(const user::User& controller, const NpcMoveRequest& request);
  // LP 539 to every other user of the field
  void OnUserEmotion(const user::User& user, int32_t emotion, int32_t duration,
                     bool by_item_option) const;
  // CP 245: moves the user to the target portal. False when refused
  [[nodiscard]] bool OnUserPortalTeleport(
      user::User& user, const PortalTeleportRequest& request) const;
  // CP 85 through a portal: where the portal leads, or nullopt when refused
  [[nodiscard]] std::optional<TransferTarget> OnUserTransferFieldRequest(
      const user::User& user, const TransferFieldRequest& request) const;
  // A portal to a missing field whose tn is here: a teleport or a refusal
  bool TakeInFieldLinkPortal(user::User& user,
                             const TransferFieldRequest& request) const;
  // LP 579 and the server position, with the foothold under the point
  void TeleportUserInField(user::User& user, int16_t x, int16_t y,
                           bool excl_request_reset) const;

  // Checks the targets, clamps lines to the bound, deals it. nullopt: refused
  std::optional<combat::AttackResult> OnUserAttack(
      user::User& user, const combat::AttackRequest& request,
      const wz::SkillLevelData& skill, const combat::AttackDraws& draws,
      const combat::AttackReplayInput& input, FieldClock::time_point now,
      bool direct_attack = true);
  // The only way a mob loses HP: its behavior's gate, Mob::Damage, LP 776,
  // then its death or its damage hooks
  MobDamageOutcome DamageMob(ObjectId mob_id, const MobDamageRequest& request,
                             FieldClock::time_point now);
  bool SetMobHp(ObjectId mob_id, int64_t hp, uint32_t attacker, bool reward,
                FieldClock::time_point now);
  // State only: the field class that shows a seal sends its own packet
  bool SealMob(ObjectId mob_id);
  // hp <= 0 keeps the mob's HP, or gives max HP to one sealed at 0
  bool UnsealMob(ObjectId mob_id, int64_t hp);
  // Revives, MobLeaveField, EXP by damage share, kill counts and drops
  void OnMobDie(ObjectId mob_id, uint32_t last_hitter,
                FieldClock::time_point now);
  // The WZ effect of a cast CP 641 reported, with its packets
  mob::MobSkillEffectResult OnMobSkill(ObjectId mob_id,
                                       const mob::MobSkillCast& cast,
                                       FieldClock::time_point now);
  // Sets statuses on a live mob and sends LP 768. False: no such mob or none
  bool SetMobTemporaryStat(ObjectId mob_id,
                           std::span<const mob::MobTemporaryStatEntry> entries,
                           FieldClock::time_point now);
  [[nodiscard]] auto CaptureMobStatuses(user::User& user) {
    return util::ScopedValue(mob_status_observer_, &user);
  }
  // Clears the statuses a live mob has of flags. False: no such mob
  bool ResetMobTemporaryStat(ObjectId mob_id, const mob::MobStatFlags& flags,
                             FieldClock::time_point now);
  void OnPlayerHitMob(user::User& user, ObjectId mob_id, int32_t skill_id,
                      int64_t dealt, FieldClock::time_point now);
  // Adds a burn to a live mob and sends LP 768 Burned. False: no such mob
  // or a full list
  void TickMobBurns(ObjectId mob_id, FieldClock::time_point now);
  bool SetMobBurned(ObjectId mob_id, const mob::BurnedInfo& burn,
                    FieldClock::time_point now);
  // Drops one character's burn of a skill. False: no such mob or burn
  bool RemoveMobBurned(ObjectId mob_id, uint32_t character_id, int32_t skill_id,
                       FieldClock::time_point now);
  // CP 421: whether the user stands in the mob's zone. The caller sends LP 655
  void OnUserRequestChangeMobZoneState(user::User& user,
                                       const MobZoneStateRequest& request);
  // LP 407: the zone a zone mob shows, 0 for none. False when refused
  bool SetMobZone(ObjectId mob_id, int32_t zone);
  bool ResetMobSuspend(ObjectId mob_id);
  // Kills a live mob outright (an instant KO), credited to the user
  bool KillMob(user::User& user, ObjectId mob_id, FieldClock::time_point now);
  // A dummy sharing the body's HP enters. False: not splittable or no room
  bool SeperateMobSoul(ObjectId body, const mob::SeperateSoulSplit& split,
                       FieldClock::time_point now);
  // A mob no MobGen respawns, on the floor at or below (x, y). Its object id
  [[nodiscard]] std::optional<ObjectId> SpawnMob(
      int32_t template_id, int32_t x, int32_t y,
      mob::MobAppearType appear = mob::MobAppearType::kRegen);
  // max_hp 0 keeps the template's. The traits go out with its enter packets
  [[nodiscard]] std::optional<ObjectId> SpawnMobWithMaxHp(
      int32_t template_id, int32_t x, int32_t y, mob::MobAppearType appear,
      int64_t max_hp);
  [[nodiscard]] std::optional<ObjectId> SpawnMobWithMaxHp(
      int32_t template_id, int32_t x, int32_t y, mob::MobAppearType appear,
      int64_t max_hp, const mob::MobSpawnTraits& traits);
  [[nodiscard]] std::optional<ObjectId> SpawnMobWithAppearOption(
      int32_t template_id, int32_t x, int32_t y, mob::MobAppearType appear,
      int64_t max_hp, int32_t appear_option);
  [[nodiscard]] std::optional<ObjectId> SpawnMobWithAppearOption(
      int32_t template_id, int32_t x, int32_t y, mob::MobAppearType appear,
      int64_t max_hp, int32_t appear_option, const mob::MobSpawnTraits& traits,
      int64_t carried_hp = 0);
  bool SetMobAttackBlock(ObjectId mob_id, uint32_t attack_mask,
                         FieldClock::time_point now);
  // LP 402 switched these footholds. Moves over an inactive one are refused
  void SetFootholdsActive(std::span<const int32_t> serial_numbers, bool active);
  [[nodiscard]] bool IsFootholdActive(int32_t serial_number) const;
  bool SetTaggedObjectVisible(std::string_view tag, bool visible, bool smooth);
  bool SetFootholdOff(int32_t serial_number, bool off);
  [[nodiscard]] std::optional<ObjectId> SpawnMobAtLevel(
      int32_t template_id, int32_t x, int32_t y, mob::MobAppearType appear,
      int64_t max_hp, int32_t level);
  // The cast's CP 111 hits are refused from now on
  void VoidMobAttack(ObjectId mob_id, int32_t slot);
  // Live mobs of one template, or of every template when it is 0
  [[nodiscard]] size_t CountMobs(int32_t template_id) const;
  // Removes every live mob with no drop and no EXP. How many left
  size_t RemoveMobs(FieldClock::time_point now);
  // Every live mob of a template (0: every mob), no drop, EXP or revive
  size_t RemoveMobs(int32_t template_id, mob::MobLeaveType leave,
                    FieldClock::time_point now);
  // One mob, no drop, EXP or revive. False when no mob had the id
  bool RemoveMob(ObjectId mob_id, mob::MobLeaveType leave,
                 FieldClock::time_point now);
  // A behavior action on a mob of this field, applied before this returns
  void RunMobAction(const mob::MobAction& action, FieldClock::time_point now);
  // LP 389: a countdown every user gets, newcomers the time left
  void SetClock(int32_t seconds, FieldClock::time_point now);
  // LP 396
  void ClearClock();
  // LP 389 with the instance's time left, unless the field runs its own clock
  void ShowInstanceClock(FieldClock::time_point now);
  void ShowInstanceClockArrow(bool slow, FieldClock::time_point now);
  // LP 396, unless the field shows its own clock
  void HideInstanceClock();
  [[nodiscard]] const FieldManager& manager() const {
    return *channel_->manager;
  }
  [[nodiscard]] script::ScriptEngine& script_engine() const {
    return *channel_->script_engine;
  }
  // LP 395 to everyone, and LP 382 to each later enterer. False when full
  bool SetObjectState(std::string_view name, int32_t state);
  // LP 383: every named obj back to state 0
  void ResetObjectStates();
  void ForgetObjectStates() { object_states_.clear(); }
  // CP 646: a self destruction mob leaves with type 2, no reward
  bool OnMobSelfDestruct(const user::User& user, ObjectId mob_id,
                         FieldClock::time_point now);
  // Two near mobs of different collision groups both leave, with no reward
  bool OnMobSelfDestructCollisionGroup(ObjectId mob_id, ObjectId other_mob_id,
                                       FieldClock::time_point now);
  // CP 659: the controller's mob ended its afterDead attack and dies
  bool OnMobAfterDead(const user::User& controller, ObjectId mob_id,
                      FieldClock::time_point now);
  // CP 660: LP 794 answers the sender, LP 795 the others inside on a change
  bool OnMobDamageShareInfo(const user::User& user, ObjectId mob_id,
                            bool inside, FieldClock::time_point now);
  // CP 645: the server rolls the damage and sends LP 772 to the field
  bool OnMobHitByMob(ObjectId attacker_id, ObjectId target_id,
                     FieldClock::time_point now);
  void OnMobCreateFireWalk(const user::User& user, ObjectId mob_id,
                           int32_t skill, int32_t level, int16_t x, int16_t y,
                           FieldClock::time_point now);
  // CP 648: LP 810 to whoever did not draw the hit, LP 772 for the HP
  bool OnMobAttackMob(const user::User& user,
                      const MobAttackMobRequest& request,
                      FieldClock::time_point now);
  // CP 655: the sender's skill hooks answer a live mob's explosion start
  bool OnMobExplosionStart(user::User& user, ObjectId mob_id,
                           uint32_t character_id, int32_t skill_id);
  // Bounds CP 111's damage by the mob, then UserCombat::OnHit and LP 538
  void OnUserHitByMob(user::User& user, const combat::HitRequest& hit,
                      FieldClock::time_point now);
  // CP 85 target 0 from a dead user: the return field, at a start point
  [[nodiscard]] TransferTarget DeathReturnTarget(const user::User& user) const;
  bool SetNpcEnabled(int32_t template_id, bool enabled);
  bool CancelUserDisease(uint32_t character_id, int32_t skill,
                         FieldClock::time_point now);
  bool SetMobController(ObjectId mob_id, uint32_t character_id,
                        FieldClock::time_point pin_until,
                        FieldClock::time_point now);
  int64_t HealMob(ObjectId mob_id, int64_t amount, int32_t skill, int32_t level,
                  FieldClock::time_point now,
                  MobHealNumber number = MobHealNumber::kShown);
  [[nodiscard]] mob::MobTeleportBounds MobTeleportBoundsOfField() const;
  // Routes an escort mob over nodeInfo. Its node count, 0 when refused
  size_t StartEscort(ObjectId mob_id, const mob::EscortStart& start,
                     FieldClock::time_point now);
  bool OnMobRequestEscortInfo(const user::User& user, ObjectId mob_id,
                              FieldClock::time_point now);
  // A refused node puts the controller's mob back on the server's index
  bool OnMobEscortCollision(const user::User& user, ObjectId mob_id,
                            uint32_t dest_index, FieldClock::time_point now);
  // Refused until the stop's time is over
  bool OnMobEscortStopEndRequest(const user::User& user, ObjectId mob_id,
                                 FieldClock::time_point now);
  // The mob stands on node dest_index - 1 and walks on to dest_index
  bool ReturnEscort(ObjectId mob_id, int32_t dest_index,
                    FieldClock::time_point now);
  // The node walked to counts as reached, its stop skipped. The last arrives
  bool AdvanceEscort(ObjectId mob_id, FieldClock::time_point now);
  bool FinishEscort(ObjectId mob_id, FieldClock::time_point now);
  // Every user of the field sees the line, escort or not
  bool EscortSay(ObjectId mob_id,
                 const net::packets::mob_pool::MobEscortStopSayInfo& line);
  [[nodiscard]] const mob::Escort* FindEscort(ObjectId mob_id) const;
  [[nodiscard]] std::optional<ObjectId> FirstEscortMob() const;
  void OnUserDied(user::User& user);
  void ForceUserDeath(user::User& user, uint8_t effect,
                      FieldClock::time_point now);
  size_t ForceUserDeaths(uint8_t effect, FieldClock::time_point now);
  bool OpenTimerGauge(int32_t total_ms, FieldClock::time_point now);
  void CloseTimerGauge();
  void OnTimerGaugeTimeout(const user::User& user, FieldClock::time_point now);
  void BreakDownTimeZoneTimeOut(ObjectId mob_id);
  void SendEncounterPacket(uint32_t character_id,
                           std::span<const uint8_t> bytes);
  bool CreateEncounterMobArea(const EncounterMobArea& area,
                              FieldClock::time_point now);
  size_t RemoveEncounterMobArea(ObjectId mob_id, int32_t skill);
  size_t ReviveDeadUsersInPlace(FieldClock::time_point now);
  bool StartMobLaser(ObjectId mob_id, int32_t skill, int32_t level,
                     int32_t step, bool increasing, int32_t angle,
                     FieldClock::time_point now);
  bool SetMobLaserMotion(ObjectId mob_id, int32_t angle, int32_t step,
                         bool increasing, FieldClock::time_point now);
  bool SetMobBanbanCasting(ObjectId mob_id, bool casting);
  bool OnReturnTeleportDone(user::User& user, FieldClock::time_point now);
  size_t SetQuestRecordOfUsers(uint32_t character_id, uint16_t quest,
                               std::string_view value);
  size_t CreditQuestMobKillOfUsers(int32_t template_id);
  void BlowWeather(int32_t item_id, std::string_view text,
                   std::chrono::milliseconds duration = {});
  void SetKeptBgm(const std::string_view path) { kept_bgm_ = path; }
  [[nodiscard]] std::string_view kept_bgm() const { return kept_bgm_; }
  // CP 172 weather: LP 384 until it ends, and its stateChangeItem buff
  void StartCashWeather(int32_t item_id, std::string_view speaker,
                        std::string_view message, FieldClock::time_point now);
  // False while a weather blows or a boss encounter owns the field's weather
  [[nodiscard]] bool CanStartCashWeather() const;
  bool ForceMobAttack(ObjectId mob_id, int32_t attack_index,
                      FieldClock::time_point now);
  // The client casts CMob::DoForcedSkill by itself, so its report is no cast
  void ExpectMobForcedSkill(ObjectId mob_id, FieldClock::time_point now);
  bool StartMobCastingBar(ObjectId mob_id, uint8_t slot,
                          FieldClock::time_point now);
  bool EndMobCastingBar(ObjectId mob_id, bool success,
                        const mob::MobCastingFollowUp& follow_up,
                        FieldClock::time_point now);
  bool PlayMobForcedAction(ObjectId mob_id) const;
  // Plays one of the mob's Mob.wz skill animations, with no effect
  bool PlayMobSkillAction(ObjectId mob_id, int32_t skill, int32_t level) const;
  void SendSmartMobNotice(std::string_view text) const;
  void OnMobAreaAttackDisease(const user::User& user,
                              const MobAreaAttackReport& report,
                              FieldClock::time_point now);
  void ExplodeUserBomb(uint32_t bearer_id, FieldClock::time_point now);
  void QueueDeathReturn(const user::User& user);
  void QueueSideScrollFlyShootingExit(uint32_t character_id);
  // A Respawn Token revive: this field and copy, the nearest start point
  [[nodiscard]] TransferTarget UpgradeTombReviveTarget(
      const user::User& user) const;
  bool ApplyMobDisease(user::User& user, int32_t skill, int32_t level,
                       FieldClock::time_point now, bool ignore_resist = false,
                       ObjectId caster = 0);
  // False for a target no restraint holds, which clients keep reporting
  bool OnUserAttackAffectedUser(const user::User& attacker, uint32_t target_id,
                                FieldClock::time_point now);
  [[nodiscard]] std::span<const VampDeathBinding> vamp_death_bindings() const {
    return vamp_death_bindings_.span();
  }
  size_t ReleaseVampDeathBindings(FieldClock::time_point now);
  // CP 127: queues the warp the touched mob's Mob.wz ban gives, false for none
  bool OnUserBanMapByMob(const user::User& user, int32_t template_id);
  [[nodiscard]] const FootholdIndex& foothold_index() const {
    return foothold_index_;
  }
  void RefreshMobDeadline(ObjectId mob_id);
  [[nodiscard]] bool has_pending_warps() const {
    return !pending_warps_.empty();
  }
  [[nodiscard]] bool has_pending_mob_scripts() const {
    return !pending_mob_scripts_.empty();
  }
  [[nodiscard]] bool has_pending_pet_vacuum() const {
    return !pending_pet_vacuum_.empty();
  }
  [[nodiscard]] bool has_pending_reactor_scripts() const {
    return has_pending_reactor_scripts_;
  }
  [[nodiscard]] bool has_pending_scripts() const {
    return !pending_mob_scripts_.empty() || !pending_pet_vacuum_.empty() ||
           has_pending_reactor_scripts_;
  }
  [[nodiscard]] bool active_in_manager() const { return active_in_manager_; }
  void set_active_in_manager(bool active) { active_in_manager_ = active; }
  [[nodiscard]] bool warp_queued_in_manager() const {
    return warp_queued_in_manager_;
  }
  void set_warp_queued_in_manager(bool queued) {
    warp_queued_in_manager_ = queued;
  }
  // The warps mob skills and behaviors queued, which the manager runs
  size_t TakePendingWarps(
      std::span<PendingFieldWarp, constants::kMaxPendingFieldWarps> out);
  // The reactor scripts item drops queued, which the manager runs
  size_t TakePendingReactorScripts(
      std::span<PendingReactorScript, kMaxPendingReactorScripts> out);
  size_t TakePendingMobScripts(
      std::span<PendingMobScript, kMaxPendingMobScripts> out);
  auto TakePendingPetVacuumUsers() { return pending_pet_vacuum_.Take(); }

  // A kill: quest kill counts for the killers, then the mob's rewards
  void OnMobDead(const DeadMob& mob, std::span<const uint32_t> killers,
                 FieldClock::time_point now);
  // Rolls a mob's rewards from a point for the first killer, shown after delay
  size_t DropRewards(const wz::MobTemplate& mob, int16_t x, int16_t y,
                     uint32_t source_id, std::span<const uint32_t> killers,
                     std::chrono::milliseconds delay,
                     FieldClock::time_point now, int32_t mob_drop_r = 0);
  // What a character threw out at (x, y), free for anyone to pick up
  std::optional<ObjectId> DropFromCharacter(std::optional<item::ItemSlot> item,
                                            int32_t meso, uint32_t character_id,
                                            int16_t x, int16_t y,
                                            FieldClock::time_point now,
                                            int64_t inventory_sn = 0);
  // A skill's item at (x, y) that only its owner sees and nobody picks up
  std::optional<ObjectId> SpawnSkillDrop(const user::User& owner,
                                         int32_t item_id, int32_t skill_id,
                                         int16_t x, int16_t y,
                                         std::chrono::milliseconds lifetime,
                                         FieldClock::time_point now);
  // LP 842 kExplode after the delay, for the owner's skill drop
  bool ExplodeSkillDrop(const user::User& owner, ObjectId drop_id,
                        std::chrono::milliseconds delay);
  // LP 842 kByTimeOut, for a skill drop its owner holds too many of
  void RemoveSkillDrop(ObjectId drop_id);
  std::optional<ObjectId> DropReactorItem(
      int32_t item_id, int32_t count, int16_t x, int16_t y, uint32_t reactor_id,
      uint32_t owner_id, FieldClock::time_point now,
      std::optional<int32_t> target_x = std::nullopt,
      ReactorDropKind kind = ReactorDropKind::kPlain);
  bool DropReactorReward(ObjectId reactor_id, uint32_t owner,
                         FieldClock::time_point now);
  bool ShowMobHpTag(ObjectId mob_id) const;
  // A Pickpocket meso at a live mob, owned by the user
  std::optional<ObjectId> DropMesoFromMob(const user::User& user,
                                          ObjectId mob_id, int32_t meso,
                                          FieldClock::time_point now);
  // One of a live mob's reward items at the mob, owned by the user
  std::optional<ObjectId> DropStolenItem(const user::User& user,
                                         ObjectId mob_id,
                                         FieldClock::time_point now);
  // An item at a live mob, owned by the user, rolled as a kill's drop is
  std::optional<ObjectId> DropItemFromMob(const user::User& user,
                                          ObjectId mob_id, int32_t item_id,
                                          int32_t count, int32_t period_minutes,
                                          FieldClock::time_point now);
  // Up to limit of the user's mesos in the rect, nearest first, LP 842 Explode
  size_t TakeMesoDrops(const user::User& user, const AffectedAreaRect& rect,
                       size_t limit, FieldClock::time_point now);
  // The same mesos move dx along the floor under a new id pets skip
  size_t PushMesoDrops(const user::User& user, const AffectedAreaRect& rect,
                       size_t limit, int32_t dx, FieldClock::time_point now);
  // CP 672 / 673. The caller runs the reactor's script when it is destroyed
  std::optional<ReactorHitResult> OnReactorHit(const user::User& user,
                                               const ReactorHitRequest& request,
                                               FieldClock::time_point now);
  // Claims a gather reactor. The caller sends the LP 635 result
  [[nodiscard]] net::packets::gather::GatherResult StartGather(
      user::User& user, ObjectId reactor_object_id, FieldClock::time_point now);
  // CP 672 on a gather reactor. False for any other reactor
  bool OnGatherHit(const user::User& user, const ReactorHitRequest& request,
                   FieldClock::time_point now);
  // The reward when the claim's hits and time add up, else a reset
  void EndGather(user::User& user, ObjectId reactor_object_id,
                 FieldClock::time_point now);
  // Ends the user's claim with LP 557 0 to the field
  void ReleaseGather(user::User& user, FieldClock::time_point now);
  // Releases stale gather claims, then spawns a due rare gather reactor
  void UpdateGathering(FieldClock::time_point now);
  // A refusal resends the unchanged state, the click's held items go on 1
  std::optional<ReactorHitResult> OnReactorClick(user::User& user,
                                                 ObjectId object_id,
                                                 FieldClock::time_point now);
  // LP 856 to one user, a click the caller refused
  void ResyncReactorClick(const user::User& user, ObjectId object_id,
                          FieldClock::time_point now) const;
  // A party quest run takes every reactor change here instead of its script
  [[nodiscard]] bool runs_party_quest() const;
  // A script's change of the first Map.wz reactor with the name, no hooks
  bool SetReactorStateByName(std::string_view name, int32_t state);
  // Map.wz reactorShuffle, only the reactorShuffleName placements when set
  void ShuffleReactors(util::Rng& rng);
  // A script's item, free for all, that reactors waiting for it can take
  std::optional<ObjectId> DropItemAt(int32_t item_id, int32_t count, int16_t x,
                                     int16_t y, FieldClock::time_point now);
  // A script's mesos, free for all, from (x, y) to the floor
  std::optional<ObjectId> DropMesoAt(int32_t meso, int16_t x, int16_t y,
                                     FieldClock::time_point now);
  // The server position is within the portal's reach, as CP 85 checks
  [[nodiscard]] static bool IsUserAtPortal(const user::User& user,
                                           const wz::Portal& portal);
  bool TeleportUserToPortal(user::User& user, const wz::Portal& portal) const;

  // CP 488, no answer to a refusal. A runOnPickup item for the caller to run
  std::optional<int32_t> OnPetDropPickUp(
      user::User& user, const pet::PetDropPickUpRequest& request,
      FieldClock::time_point now);
  void CollectPetVacuum(
      user::User& user, FieldClock::time_point now,
      const std::function<void(user::User&, int32_t)>& on_script);
  // CP 485
  void OnPetMove(user::User& user, uint32_t pet_index,
                 std::span<const uint8_t> raw_path, const MovePath& path);
  // CP 669. Every answer unlocks the client. As OnPetDropPickUp returns
  std::optional<int32_t> OnDropPickUp(user::User& user,
                                      const DropPickUpRequest& request,
                                      FieldClock::time_point now);

  [[nodiscard]] const DropPool& drop_pool() const;
  [[nodiscard]] const UserPool& user_pool() const { return user_pool_; }
  [[nodiscard]] const NpcPool& npc_pool() const;
  [[nodiscard]] NpcPool& npc_pool();
  // NPC 1540000's Electronic Display, null in a field without it
  [[nodiscard]] star_planet::ScreenBoard* screen_board() {
    return screen_board_.get();
  }
  [[nodiscard]] MobPool& mob_pool() { return *mob_pool_; }
  void set_reward_modifiers(const reward::FieldRewardModifiers& modifiers) {
    reward_modifiers_ = &modifiers;
  }
  [[nodiscard]] const reward::RewardInfo* rewards() const {
    return channel_->rewards.get();
  }
  [[nodiscard]] const reward::FieldRewardModifiers* reward_modifiers() const {
    return reward_modifiers_;
  }
  [[nodiscard]] reward::RewardRates UserRewardRates(
      user::User* user, int32_t mob_drop_r = 0) const;
  [[nodiscard]] size_t CollectMobTemplates(std::span<int32_t> out) const;
  [[nodiscard]] FieldMobProfile ResolveMobProfile(int32_t template_id) const;
  [[nodiscard]] const MobPool& mob_pool() const { return *mob_pool_; }
  [[nodiscard]] const ReactorPool& reactor_pool() const;
  [[nodiscard]] ReactorPool& reactor_pool();
  // A script's reactor, shown to the field, never respawned. 0 when refused
  ObjectId SpawnScriptedReactor(int32_t template_id, int16_t x, int16_t y,
                                bool flip);
  size_t CreateObstacleAtoms(
      std::span<const net::packets::field::ObtacleAtomInfo> atoms,
      FieldClock::time_point now);
  void ClearObstacleAtoms();
  void OnObtacleAtomEnded(uint32_t character_id, uint32_t key);
  size_t DebuffObjOn(std::span<const DebuffObjRequest> requests,
                     FieldClock::time_point now);
  void DebuffObjOff();
  [[nodiscard]] uint32_t NextDebuffObjKey();
  void OnDebuffObjCollision(user::User& user, uint32_t key, uint32_t data_type,
                            FieldClock::time_point now);
  uint32_t CreateFallingCatchers(std::string_view effect,
                                 std::span<const FallingCatcherPoint> points,
                                 FallingCatcherHit hit,
                                 FieldClock::time_point now);
  [[nodiscard]] FallingCatcherCatch TakeFallingCatcherHit(
      const user::User& user, uint32_t key, FieldClock::time_point now);
  void OnCatchDebuffCollision(user::User& user, uint32_t key,
                              FieldClock::time_point now);
  void UpdateFallingCatchers(FieldClock::time_point now);
  [[nodiscard]] const FallingCatcherPool& falling_catcher_pool() const;
  bool OnUserDazzleHit(const user::User& user, int32_t template_id,
                       FieldClock::time_point now);
  // A refused warning is only logged. False: the mob has no MobGeometry
  [[nodiscard]] bool OnMobAreaAttackDisease(const user::User& controller,
                                            ObjectId mob_id, int32_t slot,
                                            int32_t x, int32_t y,
                                            int32_t delay_ms) const;
  // False in an instance whose event set fieldScripts off
  [[nodiscard]] bool runs_field_scripts() const;
  [[nodiscard]] const ObtacleAtomPool& obtacle_atom_pool() const;
  [[nodiscard]] const DebuffObjPool& debuff_obj_pool() const;
  [[nodiscard]] const SummonedPool& summoned_pool() const;
  [[nodiscard]] SummonedPool& summoned_pool();
  [[nodiscard]] const FieldAttackObjPool& field_attack_obj_pool() const;
  [[nodiscard]] FieldAttackObjPool& field_attack_obj_pool();
  [[nodiscard]] const AffectedAreaPool& affected_area_pool() const;
  [[nodiscard]] AffectedAreaPool& affected_area_pool();
  // CUserLocal_GetBlossomBarrierDamageReduce: top x of party 42111004 areas
  [[nodiscard]] int32_t GetDamageReduceAreaX(const user::User& user) const;
  // SetTrueDamaged GetAffectAreaByPoint: top 4221006 y over the user, slack
  [[nodiscard]] int32_t GetSmokescreenY(const user::User& user) const;
  // GetAr01AreaPAD 0x4BBD80 at the user's server position, party and team
  [[nodiscard]] Ar01AreaPad GetAr01AreaPad(const user::User& user,
                                           FieldClock::time_point now) const;
  [[nodiscard]] const OpenGatePool& open_gate_pool() const;
  [[nodiscard]] OpenGatePool& open_gate_pool();
  [[nodiscard]] const TownPortalPool& town_portal_pool() const;
  [[nodiscard]] TownPortalPool& town_portal_pool();
  [[nodiscard]] const RuneStonePool& rune_stone_pool() const;
  [[nodiscard]] RuneStonePool& rune_stone_pool();
  [[nodiscard]] mini_room::MiniRoomPool& mini_room_pool();
  [[nodiscard]] const mini_room::MiniRoomPool& mini_room_pool() const;
  [[nodiscard]] DecomposerPool& decomposer_pool();
  [[nodiscard]] const DecomposerPool& decomposer_pool() const;
  [[nodiscard]] EmployeePool& employee_pool();
  [[nodiscard]] const EmployeePool& employee_pool() const;
  // The channel's generator, or null when the channel has none
  [[nodiscard]] util::Rng* rng() const { return channel_->rng; }
  // The fieldType 38 game of an instanced copy, null elsewhere
  [[nodiscard]] DefenseGame* defense() const { return defense_.get(); }
  void OnReactorRectInMob(const user::User& user, ObjectId reactor_id,
                          ObjectId mob_id, FieldClock::time_point now);
  void OnDefenseBuy(user::User& user, int32_t item_id,
                    FieldClock::time_point now);
  // The CField_FPSMode shooting state, null in other field types
  [[nodiscard]] FpsModeState* fps_mode() const { return fps_mode_.get(); }
  [[nodiscard]] SideScrollFlyShooting* side_scroll_fly_shooting() const {
    return side_scroll_fly_shooting_.get();
  }
  // The CField_Cook windows of an instanced copy, null elsewhere
  [[nodiscard]] CookState* cook() const { return cook_.get(); }
  // The CField_MultiStage stage and gauge of an instanced copy, null elsewhere
  [[nodiscard]] MultiStageState* multi_stage() const {
    return multi_stage_.get();
  }
  [[nodiscard]] const TaggedObjectPool& tagged_object_pool() const;
  // LP 789 type 3 to Map.wz mobTeleport/<point>, a random one when negative
  bool TeleportMobToMapPoint(ObjectId mob_id, int32_t point);
  // MobBehavior::OnSignal on each live mob of the template with a behavior
  size_t SignalMobs(int32_t template_id, int32_t signal, int64_t value,
                    FieldClock::time_point now);
  // LP 882 to everyone, and to each later enterer
  void SetWitchtowerScore(uint8_t score);
  // CField::IsSkillForbidden 0x790350: the noSkill and novice skill parts
  [[nodiscard]] bool IsSkillForbidden(int32_t skill_id) const;
  // CField::IsMoveSkillOnly 0x7826C0: refused unless a move or vehicle skill
  [[nodiscard]] bool IsMoveSkillOnly(int32_t skill_id) const;
  // CField::IsOnlyUseSkill 0x783C60: StarPlanet dances, then the list
  [[nodiscard]] bool IsOnlyUseSkill(int32_t skill_id) const;
  // CField::IsUsableQuarterViewRiding 0x7826F0
  [[nodiscard]] bool IsUsableQuarterViewRiding(int32_t skill_id) const;
  [[nodiscard]] bool IsUsableQuarterViewAction(int32_t skill_id) const;

 private:
  // The field's own clock, else a shown instance time limit
  [[nodiscard]] std::optional<FieldClock::time_point> ClockEnd() const;
  // Takes a checked drop for the user or a pet. A runOnPickup item comes back
  std::optional<int32_t> CollectDrop(
      user::User& user, const Drop& drop, std::optional<uint8_t> pet_slot,
      net::packets::wvs_context::InventoryPickupBatch* pickup_batch = nullptr);
  // The mesos TakeMesoDrops may take, nearest the user first. How many
  size_t FindMesoDrops(const user::User& user, const AffectedAreaRect& rect,
                       FieldClock::time_point now,
                       std::span<ObjectId> out) const;
  std::optional<ObjectId> SpawnMobDrop(const user::User& user, ObjectId mob_id,
                                       Drop drop, FieldClock::time_point now);
  void SharePartyQuestDrop(const user::User& picker, const item::ItemSlot& item,
                           std::span<const uint32_t> viewers) const;
  // Splits the mesos evenly with the user's party members in this field
  [[nodiscard]] bool PickUpPartyMoney(user::User& user, int32_t meso,
                                      bool by_user);
  // A shared hunting field of plain mobs, no town and no instance
  void InitEliteState();
  // The elite roll of an ordinary kill, the tally of an elite, the boss end
  void OnEliteMobDead(const DeadMob& mob, FieldClock::time_point now);
  void QueueMobScripts(int32_t template_id, std::span<const uint32_t> killers);
  // Pending elites and boss, the boss deadline and the bonus stage waves
  void UpdateElite(FieldClock::time_point now);
  void SpawnPendingElites();
  void SpawnPendingEliteBoss(FieldClock::time_point now);
  void UpdateEliteBonusStage(FieldClock::time_point now);
  void SpawnSkyDrop(FieldClock::time_point now);
  [[nodiscard]] size_t CountLiveElites() const;
  // LP 433 to the field, the popup played
  void BroadcastEliteStage() const;
  // LP 433 to one user entering mid stage, the popup skipped
  void SendEliteStage(const user::User& user) const;
  // A touch on a flowing drop: the sway envelope instead of the landing point
  [[nodiscard]] const char* CheckFlowingPickUp(
      const user::User& user, const Drop& drop,
      const DropPickUpRequest& request, FieldClock::time_point now) const;
  // LP 840 then LP 842 type 2: the kill's soul orb flies to its killer
  void AbsorbSoulOrb(const user::User& killer, const DeadMob& mob,
                     FieldClock::time_point now);
  // Holds the channel's action queue while an entry point runs
  class MobActionScope;

  [[nodiscard]] user::FieldPosition ResolveSpawn(
      const TransferTarget& target) const;
  // Revives, then EXP and drops only when reward is set
  void HandleMobDeath(ObjectId mob_id, const mob::MobDeathEvent& death,
                      FieldClock::time_point now, bool reward = true,
                      std::chrono::milliseconds hit_delay = {});
  // kSummonedAllyHit for each summon whose range holds the hit user
  void RunSummonedAllyHits(const user::User& user, ObjectId mob_id,
                           int32_t damage);
  // The attackers, then their party members alive in this field
  size_t CollectKillSharers(std::span<const mob::DamageLogEntry> attackers,
                            std::span<reward::ExpSharer> out) const;
  void GiveMobMaplePoints(int32_t average,
                          std::span<const reward::ExpSharer> sharers);
  void GiveMobExp(const wz::MobTemplate& mob_template,
                  std::span<const reward::ExpSharer> sharers, int64_t max_hp,
                  uint32_t last_hitter, int32_t reward_bonus_r);
  // The instance's encounter while it runs, else null
  [[nodiscard]] Encounter* running_encounter() const;
  size_t SpawnSummons(ObjectId caster, const mob::MobSkillPlan& plan,
                      std::span<ObjectId> spawned_ids = {});
  void RemoveMobFromPool(ObjectId mob_id, mob::MobLeaveType leave,
                         FieldClock::time_point now);
  void SleepForExchangeSummons(ObjectId caster,
                               std::span<const ObjectId> summons,
                               FieldClock::time_point now);
  void ReleaseExchangeSummon(const mob::Mob& summon,
                             FieldClock::time_point now);
  void WakeStaleExchangeSleepers(FieldClock::time_point now);
  void CountMobBuffStageDeath(FieldClock::time_point now);
  void RefreshMobBuffStage(ObjectId mob_id, FieldClock::time_point now);
  void RefreshMobHpBandBuffStage(const mob::Mob& mob,
                                 FieldClock::time_point now);
  [[nodiscard]] bool MobDiseaseLands(user::User& user, int32_t skill,
                                     int32_t level,
                                     const wz::MobSkillLevelData& data,
                                     stat::CharacterTemporaryStat stat,
                                     bool ignore_resist = false);
  bool ApplyMobVampDeath(user::User& user, ObjectId caster, int32_t level,
                         const wz::MobSkillLevelData& data,
                         FieldClock::time_point now);
  bool ApplyMobMagnet(user::User& user, const mob::MobSkillCast& cast,
                      const wz::MobSkillLevelData& data,
                      FieldClock::time_point now);
  [[nodiscard]] const VampDeathBinding* FindVampDeathBinding(
      uint32_t character_id) const;
  bool EraseVampDeathBinding(uint32_t character_id);
  void FreeVampDeathUser(const VampDeathBinding& binding);
  void ReleaseVampDeath(uint32_t character_id, FieldClock::time_point now);
  void FreeVampDeathByChalice(ObjectId chalice);
  void UpdateVampDeathBindings(FieldClock::time_point now);
  void QueueMobScreenDamage(const mob::Mob& caster,
                            const mob::MobSkillCast& cast,
                            FieldClock::time_point now);
  void UpdatePendingMobScreenDamages(FieldClock::time_point now);
  void ForgetMobScreenDamages(ObjectId caster_id);
  void ApplyMobScreenDamage(const PendingMobScreenDamage& pending,
                            FieldClock::time_point now);
  void FlushMobScreenDamages(FieldClock::time_point now);
  size_t HitUsersByMobScreenDamage(const mob::Mob& caster,
                                   const PendingMobScreenDamage& pending,
                                   const wz::MobSkillLevelData& data,
                                   FieldClock::time_point now);
  void OnUserHitByOnekill(user::User& user, const combat::HitRequest& hit,
                          FieldClock::time_point now);
  static void KillUserByMobSkill(user::User& user);
  void UpdateOnekillDeadlines(FieldClock::time_point now);
  void UpdateVenomSnakes(FieldClock::time_point now);
  void TickVenomSnake(uint32_t carrier_id, FieldClock::time_point now);
  void UpdateUserBombs(FieldClock::time_point now);
  struct UserRestraint {
    uint32_t character_id = 0;
    // The mob the level summoned on the user, 0 for none
    ObjectId mob_id = 0;
    int32_t hits_left = 0;
    FieldClock::time_point expire;
    uint32_t last_attacker = 0;
    FieldClock::time_point last_hit;
  };
  // MobSkill 160: the disease level its x and y name, and that level's mob
  bool ApplyMobUserSkillCall(user::User& user, ObjectId caster,
                             const wz::MobSkillLevelData& call,
                             FieldClock::time_point now);
  void UpdateUserRestraints(FieldClock::time_point now);
  void UpdateWeather(FieldClock::time_point now);
  void UpdatePendingMobAreaAttacks(FieldClock::time_point now);
  void ForgetMobAreaAttacks(ObjectId mob_id);
  void CreateReportedMobArea(const PendingMobAreaAttack& pending,
                             FieldClock::time_point now);
  void NoteMobAreaAttackRefusal(ObjectId mob_id, std::string_view reason);
  [[nodiscard]] bool IgnoresRefusedMobAttack(const user::User& user,
                                             const combat::HitRequest& hit,
                                             FieldClock::time_point now);
  [[nodiscard]] bool CheckDarkTornadoTickHit(user::User& user,
                                             const combat::HitRequest& hit,
                                             FieldClock::time_point now) const;
  [[nodiscard]] std::optional<int64_t> FindFireBombTickCap(
      const user::User& user) const;
  [[nodiscard]] std::optional<int32_t> TakeFireBombTickDamage(
      user::User& user, const combat::HitRequest& hit,
      FieldClock::time_point now);
  void DouseFireBomb(user::User& user, int32_t disease, int32_t level,
                     FieldClock::time_point now) const;
  void OnUserHitByObtacleAtom(user::User& user, const combat::HitRequest& hit,
                              FieldClock::time_point now);
  void OnUserHitBySkillObject(user::User& user, const combat::HitRequest& hit,
                              FieldClock::time_point now);
  [[nodiscard]] SkillObjectHitCheck CheckLaserHit(
      const user::User& user, const combat::HitRequest& hit,
      FieldClock::time_point now);
  [[nodiscard]] SkillObjectHitCheck CheckLtrbDamageHit(
      const user::User& user, const combat::HitRequest& hit,
      FieldClock::time_point now);
  [[nodiscard]] SkillObjectHitCheck CheckEncounterSkillObjectHit(
      const user::User& user, const combat::HitRequest& hit,
      FieldClock::time_point now);
  void ApplySkillObjectHit(user::User& user, const combat::HitRequest& hit,
                           int32_t damage_percent, std::string_view source,
                           FieldClock::time_point now);
  void RefuseUnsourcedHit(user::User& user, const combat::HitRequest& hit,
                          std::string_view reason, FieldClock::time_point now);
  void OnUserInDebuffArea(user::User& user, const combat::HitRequest& hit,
                          FieldClock::time_point now);
  void ApplyDebuffAreaDiseases(user::User& user, const AffectedArea& area,
                               const wz::MobSkillLevelData& data,
                               FieldClock::time_point now);
  void RecordLtrbDamageSkill(const mob::Mob& caster,
                             const PendingMobScreenDamage& pending,
                             const wz::MobSkillLevelData& data,
                             FieldClock::time_point now);
  void RecordSelfDestruct(const mob::Mob& mob, FieldClock::time_point now);
  void ApplyDepartedSelfDestructDisease(user::User& user,
                                        const combat::HitRequest& hit,
                                        FieldClock::time_point now);
  bool StartMobLaserFromCast(ObjectId mob_id, const mob::MobSkillCast& cast,
                             const wz::MobSkillLevelData& data,
                             FieldClock::time_point now);
  [[nodiscard]] bool TakeHazardRefusalLog(FieldClock::time_point now);
  bool ApplyFallingCatcherHit(user::User& user, uint32_t key,
                              FieldClock::time_point now);
  [[nodiscard]] MobAttackGuard& MobAttackGuardOf();
  void ApplyAfterDeadSkills(ObjectId mob_id, FieldClock::time_point now);
  // removeAfter or selfDestruction/removeAfter came due
  void ExpireMob(ObjectId mob_id, FieldClock::time_point now);
  // The dummy leaves and the body's SeperateSoulP resets
  void EndSeperateSoul(ObjectId body, mob::MobLeaveType dummy_leave,
                       FieldClock::time_point now);
  // Ends the splits that expired, lost a mob or lost their owner
  void UpdateSeperateSouls(FieldClock::time_point now);
  // A split body's dummy takes its HP, with LP 776 to the attacker
  void MirrorSeperateSoulHp(const mob::Mob& body, const user::User* show_hp_to);
  // LP 795 to every user inside the mob's zone but the one who reported
  void SendDamageShareCount(const mob::Mob& mob, uint32_t reporter) const;
  void BroadcastMobHpTag(const mob::Mob& mob) const;
  void QueueMobHpTagOnEnter(const mob::Mob& mob, FieldClock::time_point now);
  void QueueNewMobHpTags(size_t first_new_mob, FieldClock::time_point now);
  void UpdatePendingMobHpTag(FieldClock::time_point now);
  void SendNewestMobHpTag(const user::User& user,
                          FieldClock::time_point now) const;
  void QueueMobTeleport(const mob::Mob& caster, const mob::MobSkillCast& cast,
                        FieldClock::time_point now);
  void UpdatePendingMobTeleports(FieldClock::time_point now);
  struct FieldEscort {
    ObjectId mob_id = 0;
    bool weather_shown = false;
  };
  [[nodiscard]] mob::Escort* FindMutableEscort(ObjectId mob_id);
  [[nodiscard]] FieldEscort* FindFieldEscort(ObjectId mob_id);
  void UpdateEscorts(FieldClock::time_point now);
  void RefreshEscortDeadline();
  void SendEscortPath(const mob::Mob& mob, FieldClock::time_point now) const;
  void SayEscortStopLine(ObjectId mob_id, FieldClock::time_point now);
  void EndEscortStop(ObjectId mob_id);
  void ClearEscortWeather(FieldEscort& escort);
  // FieldInstanceOwner::OnEscortNode, last: its script may change the pool
  void NotifyEscortNode(ObjectId mob_id, int32_t index, bool arrived);
  void ApplyMobTeleport(const mob::PendingMobTeleport& pending);
  [[nodiscard]] bool EncounterPlacesMobTeleports() const;
  [[nodiscard]] std::optional<FieldPoint> SnapMobTeleportPoint(
      FieldPoint point, const mob::MobTeleportBounds& bounds) const;
  FieldPoint PlaceEncounterMobTeleport(const mob::Mob& mob,
                                       const mob::PendingMobTeleport& pending,
                                       const mob::MobTeleportBounds& bounds);
  [[nodiscard]] bool HealsPierrotHit(const mob::Mob& mob,
                                     const MobDamageRequest& request) const;
  struct StalkingChase {
    ObjectId mob_id = 0;
    uint32_t target = 0;
    FieldClock::time_point pin_until;
  };
  void NoteStalkingMobSpawned(const mob::Mob& mob);
  void UpdateStalkingChases(FieldClock::time_point now);
  void ChaseStalkingTarget(StalkingChase& chase, FieldClock::time_point now);
  void PinStalkingTarget(StalkingChase& chase, const user::User& target,
                         FieldClock::time_point now);
  [[nodiscard]] const user::User* PickStalkingTarget();
  void SendStalkingMarkersTo(const user::User& user) const;
  void EndStalkingChase(ObjectId mob_id);
  void ApplyMobConsume(ObjectId caster_id, const mob::MobSkillCast& cast,
                       const wz::MobSkillLevelData& data,
                       FieldClock::time_point now,
                       mob::MobSkillEffectResult& result);
  bool CreateMobAreaPoison(const mob::Mob& caster,
                           const mob::MobSkillCast& cast,
                           const wz::MobSkillLevelData& data,
                           FieldClock::time_point now);
  bool CreateMobAreaForce(const mob::Mob& caster, const mob::MobSkillCast& cast,
                          const wz::MobSkillLevelData& data,
                          FieldClock::time_point now);
  [[nodiscard]] const user::User* PickMobAreaForceTarget(
      uint32_t commanded_target);
  bool CreateMobTimeZone(const mob::Mob& caster, const mob::MobSkillCast& cast,
                         const wz::MobSkillLevelData& data,
                         FieldClock::time_point now);
  void ApplyMobReturnTeleports(const mob::MobSkillPlan& plan,
                               const mob::MobSkillCast& cast,
                               const wz::MobSkillLevelData& data,
                               FieldClock::time_point now,
                               mob::MobSkillEffectResult& result);
  void SendTimerGaugeTo(user::User& user, FieldClock::time_point now) const;
  [[nodiscard]] AffectedAreaRect FieldViewRect() const;
  [[nodiscard]] bool AcceptsMobAttackStep(const user::User& controller,
                                          mob::Mob& mob, int32_t attack_index,
                                          FieldClock::time_point now);
  [[nodiscard]] bool IsMobAttackCooling(const user::User& controller,
                                        const mob::Mob& mob,
                                        int32_t attack_index,
                                        FieldClock::time_point now);
  static void StartMobAttackCooltime(mob::Mob& mob, int32_t attack_index,
                                     FieldClock::time_point now);
  static void ChainMobAttack(const user::User& controller, mob::Mob& mob,
                             int32_t attack_index, bool attack_left,
                             FieldClock::time_point now);
  static void ChainMobSkill(const user::User& controller, mob::Mob& mob,
                            const wz::MobSkillInfo& entry, bool skill_left,
                            FieldClock::time_point now);
  static void SendMobAfterAttack(const user::User& controller, mob::Mob& mob,
                                 int32_t next_attack, uint32_t trigger_action,
                                 bool step_left, FieldClock::time_point now);
  void QueueMobCallSkills(mob::Mob& mob, int32_t attack_index, bool attack_left,
                          FieldClock::time_point now);
  void UpdatePendingMobCallSkills(FieldClock::time_point now);
  void ApplyMobCallSkill(const PendingMobCallSkill& pending,
                         FieldClock::time_point now);
  void ForgetMobCallSkills(ObjectId mob_id);
  [[nodiscard]] bool TakeMobChainLog(FieldClock::time_point now);
  [[nodiscard]] static std::string_view RefusedMobHitReason(
      const mob::Mob& mob, int32_t attack_index, FieldClock::time_point now);
  [[nodiscard]] mob::MobBehaviorContext MakeMobContext(
      const mob::Mob& mob, FieldClock::time_point now);
  // Every mob within the cast's rect, the caster first
  [[nodiscard]] mob::MobSkillTargets FindMobSkillTargets(
      const mob::Mob& caster, const mob::MobSkillCast& cast,
      const wz::MobSkillLevelData& data) const;
  void StartReviveWait(ObjectId revive_id, const wz::MobTemplate& dead,
                       FieldClock::time_point now);
  void ApplyDeathBuff(const wz::MobTemplate& dead, FieldClock::time_point now);
  // OnStatusChanged after a set or reset of one mob's statuses
  void NotifyMobStatus(ObjectId mob_id, const mob::MobStatFlags& set,
                       const mob::MobStatFlags& reset,
                       FieldClock::time_point now);
  // A due expiry, MP regen, command expiry or behavior wake of one mob. True
  // when its removal came due, which the caller runs after its walk
  bool UpdateMob(ObjectId mob_id, FieldClock::time_point now);
  void ApplyMobAction(const mob::MobAction& action, FieldClock::time_point now);
  void DispatchMobBehaviorEvents(FieldClock::time_point now);
  void DrainMobActions(FieldClock::time_point now);
  // The users of a behavior's selector, relative to its mob when it needs one
  size_t SelectUsers(
      const mob::Mob* source, const mob::MobUserSelector& selector,
      std::array<uint32_t, constants::kMaxMobSkillUserTargets>& out) const;
  // Into the instance's warps, else this field's until the manager runs them
  void QueueUserWarp(uint32_t character_id, const TransferTarget& target);
  // Due user drops against the item drop reactors. A match takes the drop
  void RunFindItemChecks(FieldClock::time_point now);
  // Hands the change to the party quest run. False outside a run
  bool ReportReactorChange(const ReactorHitResult& hit, uint32_t character_id);
  [[nodiscard]] InstanceReactorChanged MakeInstanceReactorChanged(
      const ReactorHitResult& hit, uint32_t character_id) const;
  [[nodiscard]] std::shared_ptr<const wz::MobTemplate> ScaleInheritedRevive(
      const DeadMob& dead, const wz::MobTemplate& revive) const;
  void UpdateTimedReactors(FieldClock::time_point now);
  bool NoteMissingPortalWarning(std::string_view portal_name) const;
  [[nodiscard]] bool RespawnsInRoom(const user::User& user) const;
  // A Mob.wz ban map, else this field's returnMap, at its portal
  [[nodiscard]] std::optional<TransferTarget> MobBanTarget(
      const wz::MobTemplate& mob_template) const;
  // Mob skill 127: every buff a player skill gave the user ends
  void ApplyMobDispel(user::User& user, int32_t skill, int32_t level) const;
  // Mob skill 129: the BanMap icon, then the warp once the entry returns
  bool ApplyMobBan(user::User& user, const mob::Mob& caster, int32_t skill,
                   int32_t level, FieldClock::time_point now);
  [[nodiscard]] bool CheckClientTickHit(user::User& user,
                                        const combat::HitRequest& hit,
                                        FieldClock::time_point now);
  [[nodiscard]] bool CheckMobAreaTickHit(const user::User& user,
                                         const combat::HitRequest& hit,
                                         FieldClock::time_point now);
  [[nodiscard]] combat::MobHitLoss ClientTickLoss(
      const user::User& user, const combat::HitRequest& hit) const;
  // The counters an accepted attack's targets dealt the attacker, and LP 474
  void ApplyCounterDamage(user::User& user,
                          const combat::AttackRequest& request,
                          std::span<const combat::CounterMob> mobs, bool clone);
  // Map.wz decHP every decInterval, unless the user has the protectItem
  void UpdateFieldDecHp(FieldClock::time_point now);
  void UpdateBuffZones(FieldClock::time_point now);
  void BreakMobCastingBarOnHit(ObjectId mob_id, int32_t skill_id,
                               FieldClock::time_point now);
  bool StartWzMobCastingBar(ObjectId mob_id, const mob::MobSkillSlot& slot,
                            FieldClock::time_point now);
  void FinishWzMobCastingBar(ObjectId mob_id, bool success,
                             FieldClock::time_point now);
  void UpdateMobCastingBar(ObjectId mob_id, FieldClock::time_point now);
  bool ApplyMobCastingBarAction(const mob::MobAction& action,
                                FieldClock::time_point now);
  void BanUserOnMobHit(user::User& user, ObjectId mob_id, int64_t dealt,
                       FieldClock::time_point now);
  // CP 111 -2 / -3: the disease of an obstacle this field places
  void ApplyObstacleDisease(user::User& user, const combat::HitRequest& hit,
                            FieldClock::time_point now);

  struct Pools;

  const wz::FieldTemplate* field_template_;
  FootholdIndex foothold_index_;
  int32_t field_id_;
  const FieldChannel* channel_;
  FieldInstance* instance_;
  InstanceId instance_id_;
  FieldStageState stage_state_;
  UserPool user_pool_;
  std::unique_ptr<Pools> pools_;
  MobPool* mob_pool_;
  const reward::FieldRewardModifiers* reward_modifiers_ = nullptr;
  std::unique_ptr<DefenseGame> defense_;
  std::unique_ptr<FpsModeState> fps_mode_;
  std::unique_ptr<SideScrollFlyShooting> side_scroll_fly_shooting_;
  std::unique_ptr<CookState> cook_;
  std::unique_ptr<MultiStageState> multi_stage_;
  std::optional<FieldClock::time_point> next_field_dec_hp_;
  std::vector<uint32_t> field_dec_hp_targets_;
  std::array<std::optional<FieldClock::time_point>, wz::kMaxBuffZones>
      next_buff_zone_{};
  std::vector<uint32_t> buff_zone_targets_;
  std::optional<uint8_t> witchtower_score_;
  std::unique_ptr<MobAttackGuard> mob_attack_guard_;
  std::unique_ptr<star_planet::ScreenBoard> screen_board_;
  std::vector<uint64_t> inactive_footholds_;
  size_t inactive_foothold_count_ = 0;
  FieldClock::time_point hazard_refusal_log_after_;
  util::FixedVector<PendingFieldWarp, constants::kMaxPendingFieldWarps>
      pending_warps_;
  util::FixedVector<PendingMobScript, kMaxPendingMobScripts>
      pending_mob_scripts_;
  util::FixedVector<uint32_t, kMaxPendingPetVacuumUsers> pending_pet_vacuum_;
  FieldClock::time_point empty_since_;
  user::User* mob_status_observer_ = nullptr;
  std::optional<FieldClock::time_point> clock_end_;
  struct ObjectState {
    std::string name;
    int32_t state = 0;
  };
  std::vector<ObjectState> object_states_;
  struct BanMapHookCall {
    uint32_t character_id = 0;
    FieldClock::time_point at;
    bool handled = false;
  };
  std::vector<BanMapHookCall> ban_map_hook_calls_;
  [[nodiscard]] bool RunBanMapHook(const user::User& user, int32_t template_id,
                                   FieldClock::time_point now);
  struct OpenTimerGaugeState {
    FieldClock::time_point end;
    int32_t total_ms = 0;
    std::vector<uint32_t> timed_out;
  };
  std::optional<OpenTimerGaugeState> timer_gauge_;
  struct CashWeather {
    int32_t item_id = 0;
    std::string text;
    FieldClock::time_point end;
  };
  std::optional<CashWeather> cash_weather_;
  util::FixedVector<VampDeathBinding, constants::kMaxVampDeathBindings>
      vamp_death_bindings_;
  size_t exchange_sleepers_ = 0;
  util::FixedVector<PendingMobScreenDamage, kMaxPendingMobScreenDamages>
      pending_mob_screen_damages_;
  util::FixedVector<RecentLtrbDamageSkill, kMaxRecentLtrbDamageSkills>
      recent_ltrb_damage_skills_;
  util::FixedVector<RecentSelfDestruct, kMaxRecentSelfDestructs>
      recent_self_destructs_;
  util::FixedVector<LaserHitStamp, kMaxLaserHitStamps> laser_hit_stamps_;
  util::FixedVector<PendingMobAreaAttack, constants::kMaxPendingMobAreaAttacks>
      pending_mob_area_attacks_;
  bool mob_area_attack_refusal_logged_ = false;
  RefusedMobAttackLog refused_mob_attack_log_;
  std::array<PendingMobCallSkill, constants::kMaxQueuedCallSkills>
      pending_mob_call_skills_{};
  size_t pending_mob_call_skill_count_ = 0;
  FieldClock::time_point mob_chain_log_after_;
  FieldWeather weather_;
  std::string_view kept_bgm_;
  struct PendingMobHpTag {
    ObjectId mob_id = 0;
    FieldClock::time_point at;
  };
  PendingMobHpTag pending_mob_hp_tag_;
  ObjectId newest_hp_tag_mob_ = 0;
  mutable std::vector<std::string> warned_missing_portals_;
  FieldClock::time_point next_escort_deadline_ = FieldClock::time_point::max();
  bool has_pending_reactor_scripts_ = false;
  bool active_in_manager_ = false;
  bool warp_queued_in_manager_ = false;
  bool has_active_onekill_ = false;
  bool has_active_venom_snake_ = false;
  bool has_active_user_bomb_ = false;
  util::FixedVector<StalkingChase, constants::kMaxStalkingChases>
      stalking_chases_;
  util::FixedVector<UserRestraint, constants::kMaxUserRestraints>
      user_restraints_;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_H_
