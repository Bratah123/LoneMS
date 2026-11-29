#ifndef LONEMS_GAME_MOB_MOB_H_
#define LONEMS_GAME_MOB_MOB_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/mob/mob_buff_stage.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/mob_fwd.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "game/mob/mob_stat_layout.h"
#include "net/packet.h"
#include "util/fixed_vector.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

// CMobPool::OnMobChangeController 0xAF66E0 controller level (+2552)
enum class MobControllerLevel : uint8_t {
  kNone = 0,
  kControl = 1,
  kControlAggro = 2,
};

// CMob::Init 0xAE3090 sends the Carnival team. 0xFF outside a carnival
inline constexpr uint8_t kNoCarnivalTeam = 0xFF;

// CMobTemplate::RegisterMob 0xB0625A sets CMobTemplate +272 for this mob
inline constexpr int32_t kForcedBossMobId = 8610009;

// CMobTemplate +272: Mob.wz boss, or the mob RegisterMob forces
[[nodiscard]] bool IsBossTemplate(const wz::MobTemplate& mob_template);
// CMobTemplate::IsMinion 0xA93250
[[nodiscard]] bool IsMinionTemplate(int32_t template_id);
[[nodiscard]] bool IsBanbanBossMob(int32_t template_id);
// Its controller sends CP 659 to end it once an afterDead attack plays
[[nodiscard]] bool HasAfterDeadAttack(const wz::MobTemplate& mob_template);
[[nodiscard]] bool ShouldSelfDestructAt(const wz::MobTemplate& mob_template,
                                        int64_t hp);
// DamageModificationList::FindRuleForJob 0x580B70: first rule for the job
[[nodiscard]] const wz::MobDamageModification* FindDamageModification(
    const wz::MobTemplate& mob_template, int32_t job);
[[nodiscard]] const wz::MobDamageModification* FindDamageModification(
    std::span<const wz::MobDamageModification> rules, int32_t job);
// CMob::SetAfterAttack runs only for an after-attack above -1
inline constexpr int32_t kNoAfterAttack = -1;

// One attacker in a mob's damage log, for the EXP share
struct DamageLogEntry {
  uint32_t character_id = 0;
  int64_t damage = 0;
};

// What Mob::Damage did. killed is true for exactly one call per mob
struct DamageResult {
  int64_t dealt = 0;
  bool killed = false;
  int64_t hp_after = 0;
  // The lethal hit of a seal_on_death mob, which stays in the field
  bool sealed = false;
};

// One status of MobStat::DecodeTemporary 0xD29020: n, r, t, then its trailer
struct MobTemporaryStatEntry {
  MobStatFlag stat = MobStatFlag::kPAD;
  // n and r, which the stats from layout::kFirstTrailerOnly on never send
  int32_t value = 0;
  int32_t reason = 0;
  MobStatClock::time_point expire;
  // The stat's trailer reads in the client's order (layout::kTrailerSteps)
  std::array<int32_t, layout::kMaxMobStatExtras> extra{};
  // Never sent: the percent a kill adds to its EXP and drops while it holds
  int32_t reward_bonus_r = 0;
  // Never sent: the percent a kill adds to its EXP only
  int32_t exp_bonus_r = 0;
};

// The attack's target byte keeps 7 bits of CMob +2124
inline constexpr uint8_t kCalcDamageStatIndexMask = 0x7F;

// One status an advance of CMob +2124 changed, and the entry it replaced
struct MobStatChange {
  std::optional<MobTemporaryStatEntry> before;
  MobStatClock::time_point at;
  MobStatFlag stat = MobStatFlag::kPAD;
  uint8_t index_before = 0;
};
// The newest status changes a mob keeps for attacks sent before their LP 768
inline constexpr size_t kMaxMobStatChanges = 4;

// DecodeTemporary 0xD2A274 -> MobStat +612, whose attacks take the rate
inline constexpr size_t kAddDamPartyOwnerExtra = 0;
// DecodeTemporary 0xD2A281 -> MobStat +604, whose party takes it too
inline constexpr size_t kAddDamPartyPartyExtra = 1;
// DecodeTemporary 0xD29020 bit 71 -> MobStat +764 + 4n, KMST nTrueSight_ on
inline constexpr size_t kTrueSightValueExtra = 0;
inline constexpr size_t kTrueSightReasonExtra = 1;
inline constexpr size_t kTrueSightTimeExtra = 2;
inline constexpr size_t kTrueSightOwnerExtra = 3;
inline constexpr size_t kTrueSightPartyExtra = 4;
inline constexpr size_t kTrueSightPartyRateExtra = 5;
inline constexpr size_t kTrueSightModeExtra = 6;
// DecodeTemporary 0xD29020 bit 70 -> MobStat +948 .. +964, KMST n, r, t, w, u
inline constexpr size_t kEmberValueExtra = 0;
inline constexpr size_t kEmberReasonExtra = 1;
inline constexpr size_t kEmberTimeExtra = 2;
inline constexpr size_t kEmberOwnerExtra = 3;
inline constexpr size_t kEmberUnknownExtra = 4;
// DecodeTemporary bit 67 -> CMob+1408 / +1412 / +1416, KMST n / r / w
inline constexpr size_t kSoulExplosionArmedExtra = 0;
inline constexpr size_t kSoulExplosionReasonExtra = 1;
inline constexpr size_t kSoulExplosionCasterExtra = 2;
// DecodeTemporary bit 37 -> MobStat +664 owner, +652 cap, +660 party, +656
inline constexpr size_t kFatalityOwnerExtra = 0;
inline constexpr size_t kFatalityCapExtra = 1;
inline constexpr size_t kFatalityPartyExtra = 2;
inline constexpr size_t kFatalityPartyValueExtra = 3;
// DecodeTemporary bit 61's u32 trailer, no client owner test: the caster
inline constexpr size_t kExplosionOwnerExtra = 0;
// DecodeTemporary 0xD2A099 -> MobStat +728, whose party takes the rate
inline constexpr size_t kDeadlyChargePartyExtra = 0;
// DecodeTemporary 0xD2A0A4 -> MobStat +732, whose attacks take the rate
inline constexpr size_t kDeadlyChargeOwnerExtra = 1;

// MobStat::BURNED_INFO::Decode 0xD074E0: one damage over time on the mob
struct BurnedInfo {
  uint32_t character_id = 0;
  int32_t skill_id = 0;
  int32_t damage = 0;
  // tInterval, the milliseconds between two ticks
  int32_t interval = 0;
  // tEnd, sent as the milliseconds left (no client code reads it)
  MobStatClock::time_point end;
  int32_t dot_animation = 0;
  int32_t dot_count = 0;
  // nSuperPos, the stack count LP 769 compares
  int32_t super_pos = 0;
  int32_t attack_delay = 0;
  // BURNED_INFO +0x2C, which no client code reads
  int32_t unknown_burned_44 = 0;
  // When the next tick lands, Field::SetMobBurned sets it
  MobStatClock::time_point next_tick = MobStatClock::time_point::min();
  // Above 0, a repeat of a running burn stacks super_pos up to it
  int32_t max_super_pos = 0;
  // Its ticks never take the mob below 1 HP
  bool keep_one_hp = false;
};

// One tick of a burn that came due
struct BurnTick {
  uint32_t character_id = 0;
  int32_t skill_id = 0;
  int32_t damage = 0;
  bool keep_one_hp = false;
};
// What Steal 4201004 took from a mob, once each for the mob's life
enum class StealKind : uint8_t {
  kItem = 1U << 0U,
  kPotion = 1U << 1U,
};

// At most this many burns on one mob, LP 768 sends the count as a u8
inline constexpr size_t kMaxBurnedInfos = 16;

// Every bit 0-72 but the ones whose trailer the server does not write
[[nodiscard]] bool IsSupportedMobTemporaryStat(MobStatFlag stat);

// MobStat::IsMovementAffectingStat 0xD05860: LP 768 / 769 carry a move byte
inline constexpr std::array kMovementAffectingMobStats{
    MobStatFlag::kSpeed,           MobStatFlag::kStun,
    MobStatFlag::kFreeze,          MobStatFlag::kRiseByToss,
    MobStatFlag::kLifting,         MobStatFlag::kSmite,
    MobStatFlag::kTempMoveAbility, MobStatFlag::kStatResetSkill,
};

[[nodiscard]] bool HasMovementAffectingMobStat(const MobStatFlags& flags);

inline constexpr size_t kMobLaserStepExtra = 0;
inline constexpr size_t kMobLaserSkillExtra = 1;
inline constexpr size_t kMobLaserUnreadExtra = 2;
inline constexpr size_t kMobLaserDirectionExtra = 3;
inline constexpr size_t kMobLaserAngleExtra = 4;

struct MobLaserState {
  int32_t skill = 0;
  int32_t level = 0;
  int32_t step = 0;
  bool increasing = true;
  int32_t angle_at_change = 0;
  MobStatClock::time_point started_at;
  MobStatClock::time_point changed_at;

  [[nodiscard]] int32_t AngleAt(MobStatClock::time_point now) const;
  [[nodiscard]] std::array<int32_t, layout::kMaxMobStatExtras> StatExtras(
      MobStatClock::time_point now) const;
};

// At most this many statuses on one mob at a time
inline constexpr size_t kMaxMobTemporaryStats = 16;
inline constexpr MobStatClock::time_point kIndefiniteMobStatExpiry =
    MobStatClock::time_point::max();
inline constexpr int32_t kExchangeAttackSleeping = 1;
// At most this many skills one mob resists for a while (LP 791)
inline constexpr size_t kMaxMobTimeResists = 4;
// At most this many characters' acked mob MP kept per mob
inline constexpr size_t kMaxMobClientMps = 8;

// CMob::OnMove 0xAE8840 runs DoAttack on move actions 13 to 29
inline constexpr uint8_t kFirstMobAttackMoveAction = 13;
inline constexpr uint8_t kLastMobAttackMoveAction = 29;

// CMobTemplate::GetAttackInfo index of an attack move action, else nullopt
[[nodiscard]] std::optional<int32_t> GetMobAttackIndex(uint8_t move_action);

// What LP 794 answers a CP 660 with, and whether LP 795 goes to the others
struct DamageShareReport {
  bool accepted = false;
  // CMob::OnDamageShareInfoToLocal 0xAAEA60 -> +24 and +28
  bool inside = false;
  uint8_t count = 0;
  bool count_changed = false;
};

// The +28 counts LP 794 / 795 last sent a user, 0 when it got none
struct DamageShareCounts {
  int32_t count = 0;
  // The count before it, which a hit already on its way may divide by
  int32_t previous_count = 0;
};

// CMob::DamageSharingInfo at CMob+3036: the users splitting one attack
class DamageSharingInfo {
 public:
  struct Share {
    uint32_t character_id = 0;
    // The server's +24: the user's last accepted CP 660 inside flag
    bool inside = false;
    // The +28 count last sent, kept after the user steps out
    uint8_t count = 0;
    uint8_t previous_count = 0;
    MobStatClock::time_point reported_at;
  };

  // DamageSharingInfo::Init 0xAA7960: ends duration after now, no one inside
  void Init(int32_t attack_index, MobStatClock::time_point end);
  [[nodiscard]] int32_t attack_index() const { return attack_index_; }
  [[nodiscard]] MobStatClock::time_point end() const { return end_; }
  [[nodiscard]] uint8_t inside_count() const { return inside_count_; }
  [[nodiscard]] std::span<const Share> shares() const { return shares_.span(); }
  [[nodiscard]] const Share* Find(uint32_t character_id) const;
  // Refused when too soon after the user's last one or every share is inside
  DamageShareReport Report(uint32_t character_id, bool inside,
                           MobStatClock::time_point now);
  // A user who left the field. True when the count inside changed
  bool Remove(uint32_t character_id);

 private:
  void RecordNewCount();

  util::FixedVector<Share, constants::kMaxDamageSharingUsers> shares_;
  uint8_t inside_count_ = 0;
  int32_t attack_index_ = 0;
  MobStatClock::time_point end_;
};

struct MobAttackWindow {
  int32_t attack_index = kNoMobAttackIndex;
  MobStatClock::time_point opened_at;
  MobStatClock::time_point until;
  int32_t reports = 0;
};

[[nodiscard]] std::chrono::milliseconds MobAttackShowLength(
    const wz::MobAttackInfo& attack);

inline constexpr int32_t kNoMobChainStep = -1;

struct MobAttackChain {
  int32_t queued = kNoMobChainStep;
  MobStatClock::time_point queued_at;
};

struct MobSpawn {
  int16_t x = 0;
  int16_t y = 0;
  int16_t foothold = 0;
  bool flip = false;
};

// kAnchored attacks from its spawn point
enum class MobMoveControl : uint8_t {
  kController,
  kAnchored,
};

inline constexpr int32_t kMaxBlockedMobAttacks = 32;

struct MobSpawnTraits {
  uint32_t blocked_attacks = 0;
  MobMoveControl move_control = MobMoveControl::kController;
  bool wander_left = false;
  // Lethal damage seals the mob (CMob m_bSealedInsteadDead) instead of a death
  bool seal_on_death = false;
  // Enters sealed, so LP 761 carries the flag from the first packet
  bool sealed = false;
  bool flip = false;

  friend bool operator==(const MobSpawnTraits&,
                         const MobSpawnTraits&) = default;
};

struct MobGeometry;

class Mob {
 public:
  Mob(const wz::MobTemplate& mob_template, const MobSpawn& spawn,
      uint32_t gen_index);
  ~Mob();
  Mob(const Mob&) = delete;
  Mob& operator=(const Mob&) = delete;
  Mob(Mob&& other) noexcept;
  Mob& operator=(Mob&& other) noexcept;

  [[nodiscard]] uint32_t object_id() const { return object_id_; }
  void set_object_id(uint32_t object_id) { object_id_ = object_id; }
  [[nodiscard]] int32_t template_id() const;
  [[nodiscard]] bool IsRefImgMobId(int32_t id) const;
  [[nodiscard]] int32_t ref_image_mob_id() const { return ref_image_mob_id_; }
  void set_ref_image_mob_id(int32_t id) { ref_image_mob_id_ = id; }
  [[nodiscard]] const wz::MobTemplate& mob_template() const {
    return *template_;
  }
  void ApplyForcedStat(const wz::MobTemplate& mob_template);
  [[nodiscard]] bool has_forced_stat() const { return has_forced_stat_; }
  void SetCarriedSpawnHp(int64_t hp);
  [[nodiscard]] Mob MakeSeperateSoulDummy(uint32_t gen_index) const;
  // A template only this mob and its split dummy use, sent as forced stats
  void SetOwnedTemplate(std::shared_ptr<const wz::MobTemplate> owned);
  // Null while the mob reads a shared WZ or channel template
  [[nodiscard]] const std::shared_ptr<const wz::MobTemplate>& owned_template()
      const {
    return owned_template_;
  }
  [[nodiscard]] int32_t maple_point_reward() const {
    return maple_point_reward_;
  }
  void set_maple_point_reward(const int32_t reward) {
    maple_point_reward_ = reward;
  }
  [[nodiscard]] uint32_t gen_index() const { return gen_index_; }
  // The u32 CMob::Init reads after appear type -3 (the dead mob's id) or >= 0
  void set_appear_option(int32_t option) { appear_option_ = option; }
  [[nodiscard]] MobAppearType enter_appear_type() const {
    return enter_appear_type_;
  }
  void set_enter_appear_type(const MobAppearType type) {
    enter_appear_type_ = type;
  }
  [[nodiscard]] bool banban_casting() const { return banban_casting_; }
  void set_banban_casting(const bool casting) { banban_casting_ = casting; }
  [[nodiscard]] bool IsBlackMob() const {
    return enter_appear_type_ == MobAppearType::kBlackMob;
  }

  [[nodiscard]] int16_t x() const { return x_; }
  [[nodiscard]] int16_t y() const { return y_; }
  [[nodiscard]] int16_t foothold() const { return foothold_; }
  [[nodiscard]] int32_t mp() const { return mp_; }
  [[nodiscard]] int64_t hp() const { return hp_; }
  // The real max HP: Mob.wz finalmaxHP when set, else maxHP
  [[nodiscard]] int64_t max_hp() const;
  // CMob::GetMaxHP 0xAA8850, the 32-bit maxHP the client scales HP against
  [[nodiscard]] int32_t client_max_hp() const;
  // The HP scaled to client_max_hp, the 32-bit HP the client holds
  [[nodiscard]] int32_t client_hp() const;
  [[nodiscard]] bool dead() const { return dead_; }
  // CMob::OnHPIndicator 0xAE90E0 reads the remaining HP as a percent
  [[nodiscard]] uint8_t hp_percent() const;
  // The only way HP goes down. Clamps, logs the attacker and kills once
  DamageResult Damage(uint32_t attacker, int64_t amount);
  [[nodiscard]] std::span<const DamageLogEntry> damage_log() const {
    return damage_log_.span();
  }
  // Damage past the log's capacity, which earns no EXP
  [[nodiscard]] int64_t unlogged_damage() const { return unlogged_damage_; }
  [[nodiscard]] MobStatClock::time_point last_hit_by_mob() const {
    return last_hit_by_mob_;
  }
  void set_last_hit_by_mob(const MobStatClock::time_point at) {
    last_hit_by_mob_ = at;
  }
  // Any MobStat temporary status, each of which takes its own CalcDamage path
  [[nodiscard]] bool has_temporary_stat() const {
    return !temporary_flags_.IsEmpty();
  }
  [[nodiscard]] const MobStatFlags& temporary_flags() const {
    return temporary_flags_;
  }
  [[nodiscard]] std::span<const MobTemporaryStatEntry> temporary_stats() const {
    return temporary_stats_.span();
  }
  [[nodiscard]] const MobTemporaryStatEntry* GetTemporaryStat(
      MobStatFlag stat) const;
  [[nodiscard]] bool RefusesTemporaryStat(
      const MobTemporaryStatEntry& entry) const;
  MobStatFlags SetTemporaryStat(std::span<const MobTemporaryStatEntry> entries);
  MobStatFlags ResetExpiredTemporaryStats(MobStatClock::time_point now);
  MobStatFlags ClearAddBuffStat();
  [[nodiscard]] const std::optional<MobLaserState>& laser() const {
    return laser_;
  }
  MobStatFlags StartLaser(int32_t skill, int32_t level, int32_t step,
                          bool increasing, int32_t angle,
                          MobStatClock::time_point now);
  void SetLaserMotion(int32_t angle, int32_t step, bool increasing,
                      MobStatClock::time_point now);
  [[nodiscard]] const MobBuffStageState& buff_stage() const {
    return buff_stage_;
  }
  [[nodiscard]] MobBuffStageState& mutable_buff_stage() { return buff_stage_; }
  [[nodiscard]] std::span<const uint32_t> exchange_summons() const {
    return exchange_summons_.span();
  }
  size_t AddExchangeSummons(std::span<const uint32_t> summons);
  bool ForgetExchangeSummon(uint32_t summon);
  // CMob +2124, which every status change advances
  [[nodiscard]] uint8_t calc_damage_stat_index() const {
    return calc_damage_stat_index_;
  }
  // Advances of the index since a status value last changed, not a refresh
  [[nodiscard]] uint8_t calc_damage_stat_refreshes() const {
    return calc_damage_stat_refreshes_;
  }
  // The changes since the target byte sent, nullopt when some were dropped
  [[nodiscard]] std::optional<std::span<const MobStatChange>> StatChangesSince(
      uint8_t sent) const;
  // MobStat +692 nTotalDotCount, the last Burned count LP 768 / 769 sent
  [[nodiscard]] int32_t total_dot_count() const { return total_dot_count_; }
  // MobStat +1144, the burns LP 768 sends for Burned
  [[nodiscard]] std::span<const BurnedInfo> burned_infos() const {
    return burned_infos_.span();
  }
  // Adds the burn or replaces its character's burn of that skill, and keeps
  // Burned until the last one ends. Empty flags when the list is full
  MobStatFlags SetBurned(const BurnedInfo& burn);
  // The character's running burn of the skill, null for none
  [[nodiscard]] const BurnedInfo* FindBurn(uint32_t character_id,
                                           int32_t skill_id,
                                           MobStatClock::time_point now) const;
  // Drops the burn and keeps Burned for the rest. The flags it changed
  MobStatFlags RemoveBurn(uint32_t character_id, int32_t skill_id);
  // The percent a kill adds to its EXP and drop chances (4121017's n)
  [[nodiscard]] int32_t GetRewardBonusRate() const;
  // The highest EXP-only bonus percent of its statuses
  [[nodiscard]] int32_t GetExpBonusRate() const;
  // When the mob stops resisting the skill, min() when it does not
  [[nodiscard]] MobStatClock::time_point GetTimeResistEnd(
      int32_t skill_id) const;
  // Replaces the skill's resist, else the one that ends first when full
  void SetTimeResist(int32_t skill_id, MobStatClock::time_point end);
  // False when that kind was already stolen from this mob
  bool TrySetStolen(StealKind kind);
  // The next tick due at now, moved one interval on. nullopt for none
  [[nodiscard]] std::optional<BurnTick> TakeDueBurnTick(
      MobStatClock::time_point now);
  // MobStat ElementDarkness n for a burn the mark multiplies, else 1
  [[nodiscard]] int64_t GetBurnDarknessMultiplier(int32_t skill_id) const;
  // MobStat +0x2EC, the string LP 768 sends for LinkTeam
  [[nodiscard]] std::string_view link_team() const { return link_team_; }
  // Set before the LinkTeam status. Its reset clears it
  void set_link_team(std::string_view team) { link_team_ = team; }
  // MobStat +464 nCounterProb_, sent once for either counter status
  [[nodiscard]] int32_t counter_prob() const { return counter_prob_; }
  // MobStat +468 nAggroRank_. GetCounterDamageForClient returns 0 when nonzero
  [[nodiscard]] int32_t aggro_rank() const { return aggro_rank_; }
  // CMob +0xB00, the Mob.wz mobZone index the mob shows (0 none)
  [[nodiscard]] int32_t current_zone_data_type() const {
    return current_zone_data_type_;
  }
  // Only Field::SetMobZone, which checks the zone and sends LP 407
  void set_current_zone_data_type(const int32_t zone) {
    current_zone_data_type_ = zone;
  }
  [[nodiscard]] int32_t elite_grade() const { return elite_grade_; }
  [[nodiscard]] EliteType elite_type() const { return elite_type_; }
  [[nodiscard]] std::span<const int32_t> elite_skills() const {
    return elite_skills_;
  }
  // The elite block CMob::Init reads. Call before the mob enters the field
  void SetElite(int32_t grade, std::span<const int32_t> skills, EliteType type);
  // CMob::IsBossMob 0x4DB9C0, the boss argument every CalcDamage sender passes
  [[nodiscard]] bool IsBossMob() const;
  void OnMove(int16_t x, int16_t y, uint8_t move_action, int16_t foothold);

  // A viewer's CMob MP: 0 until an LP 766 (0xAC357C), nullopt when not known
  [[nodiscard]] std::optional<int32_t> GetClientMp(uint32_t character_id) const;
  // Only Field, with the MP of the LP 766 it sends that controller
  void SetClientMp(uint32_t character_id, int32_t mp);
  // Only MobPool, when the character's CMob leaves the field with it
  void ForgetClientMp(uint32_t character_id);

  [[nodiscard]] uint32_t controller() const { return controller_; }
  [[nodiscard]] uint16_t ctrl_sn() const { return ctrl_sn_; }
  [[nodiscard]] std::optional<uint16_t> controller_move_sn() const {
    return controller_move_sn_;
  }
  void NoteControllerMoveSn(const uint16_t move_sn) {
    controller_move_sn_ = move_sn;
  }
  void SetController(uint32_t character_id);
  // When a CP 642 last moved control, so it moves at most once a second
  [[nodiscard]] MobStatClock::time_point control_applied_at() const {
    return control_applied_at_;
  }
  void set_control_applied_at(const MobStatClock::time_point at) {
    control_applied_at_ = at;
  }
  [[nodiscard]] bool ControllerPinned(
      const MobStatClock::time_point now) const {
    return controller_ != 0 && now < controller_pinned_until_;
  }
  void PinController(const MobStatClock::time_point until) {
    controller_pinned_until_ = until;
  }
  void ArmForcedAttack(int32_t attack_index, MobStatClock::time_point until);
  [[nodiscard]] bool HasForcedAttack(int32_t attack_index,
                                     MobStatClock::time_point now) const;
  bool TakeForcedAttack(int32_t attack_index, MobStatClock::time_point now);
  void ArmForcedSkill(const MobStatClock::time_point until) {
    forced_skill_until_ = until;
  }
  [[nodiscard]] bool PlaysForcedSkill(
      const MobStatClock::time_point now) const {
    return now < forced_skill_until_;
  }
  [[nodiscard]] bool AwaitsCastingBarAttack(MobStatClock::time_point now) const;
  [[nodiscard]] uint32_t forced_attacks_taken() const {
    return forced_attacks_taken_;
  }
  void MarkRefusedAttack(int32_t attack_index, MobStatClock::time_point until);
  [[nodiscard]] bool IsAttackRefused(int32_t attack_index,
                                     MobStatClock::time_point now) const;
  void NoteReportedAttack(int32_t attack_index, MobStatClock::time_point now);
  [[nodiscard]] const MobAttackWindow& reported_attack() const {
    return reported_attack_;
  }
  [[nodiscard]] MobStatClock::time_point ReportedAttackShownUntil() const;
  [[nodiscard]] const MobAttackChain& attack_chain() const {
    return attack_chain_;
  }
  void QueueAttackChain(int32_t attack_index, MobStatClock::time_point now);
  bool TakeAttackChainStep(int32_t attack_index,
                           MobStatClock::time_point hits_until);
  void ClearAttackChain() { attack_chain_ = MobAttackChain{}; }
  bool ExpireStaleAttackChain(MobStatClock::time_point now);
  void ForgetParkedAttackChain(uint32_t character_id);
  void OpenAttackStepHits(int32_t attack_index, MobStatClock::time_point until);
  [[nodiscard]] bool IsAttackStepHitOpen(int32_t attack_index,
                                         MobStatClock::time_point now) const;
  [[nodiscard]] MobStatClock::time_point attack_block_set_at() const {
    return attack_block_set_at_;
  }
  bool SetAttackBlock(uint32_t mask, MobStatClock::time_point now);
  [[nodiscard]] bool IsAttackCooling(int32_t attack_index,
                                     MobStatClock::time_point now) const;
  void StartAttackCooltime(int32_t attack_index,
                           MobStatClock::duration cooltime,
                           MobStatClock::time_point now);
  bool TakeAreaAttackReport(int32_t attack_index, int32_t max_reports,
                            MobStatClock::duration window,
                            MobStatClock::time_point now);
  // Move action bit 0, which CMob::Init sets for a mob facing left
  [[nodiscard]] bool facing_left() const { return (move_action_ & 1) != 0; }
  [[nodiscard]] uint8_t move_action() const { return move_action_; }
  // Null unless the template's body and attack rects were loaded
  [[nodiscard]] const MobGeometry* geometry() const { return geometry_; }
  [[nodiscard]] MobMoveControl move_control() const { return move_control_; }
  [[nodiscard]] uint32_t blocked_attacks() const { return blocked_attacks_; }
  [[nodiscard]] bool IsAttackBlocked(const int32_t slot) const {
    return slot >= 0 && slot < kMaxBlockedMobAttacks &&
           (blocked_attacks_ & (uint32_t{1} << slot)) != 0;
  }
  // Only before the mob enters, so its enter packets carry the traits
  void ApplySpawnTraits(const MobSpawnTraits& traits) {
    blocked_attacks_ = traits.blocked_attacks;
    move_control_ = traits.move_control;
    wander_left_ = traits.wander_left;
    seal_on_death_ = traits.seal_on_death;
    sealed_instead_of_dead_ = traits.sealed;
  }
  // A sealed mob stays in the field, takes no damage and is not dead
  [[nodiscard]] bool sealed() const { return sealed_instead_of_dead_; }
  [[nodiscard]] bool seal_on_death() const { return seal_on_death_; }
  // Keeps the HP, so a sealed core reopens with what it had
  void Seal() { sealed_instead_of_dead_ = true; }
  // hp <= 0 keeps the current HP, and a mob sealed at 0 gets max HP
  void Unseal(int64_t hp);

  // The registered AI, or null for the WZ default
  [[nodiscard]] MobBehavior* behavior() const { return behavior_.get(); }
  // Only MobPool, when the mob is inserted
  void set_behavior(std::unique_ptr<MobBehavior> behavior);
  // Only Field::HandleMobDeath, for a revive that carries the behavior on
  [[nodiscard]] std::unique_ptr<MobBehavior> TakeBehavior();

  // The caster's object id for a mob a summon skill spawned, else 0
  [[nodiscard]] uint32_t summoner() const { return summoner_; }
  // A linkHP summon passes the damage it takes to this mob, else 0
  [[nodiscard]] uint32_t link_hp_target() const { return link_hp_target_; }
  // Only MobPool, before the mob enters
  void set_summoner(uint32_t summoner, bool link_hp);
  // Mob.wz removeAfter and selfDestruction/removeAfter count from the spawn
  void StartRemoveTimer(MobStatClock::time_point spawned);
  // When the mob leaves on its own, max() when it never does
  [[nodiscard]] MobStatClock::time_point remove_at() const {
    return remove_at_;
  }
  // kDie for removeAfter (revives follow), kSelfDestruct for selfDestruction
  [[nodiscard]] MobLeaveType remove_leave() const { return remove_leave_; }
  [[nodiscard]] MobStatClock::time_point active_at() const {
    return active_at_;
  }
  void set_active_at(const MobStatClock::time_point at) { active_at_ = at; }
  [[nodiscard]] const MobSkillState& skill_state() const {
    return skill_state_;
  }
  [[nodiscard]] MobSkillState& mutable_skill_state() { return skill_state_; }
  [[nodiscard]] const MobCastingBar& casting_bar() const {
    return casting_bar_;
  }
  [[nodiscard]] MobCastingBar& mutable_casting_bar() { return casting_bar_; }
  // The earliest status expiry, MP regen, command expiry, wake or burn tick
  [[nodiscard]] MobStatClock::time_point next_deadline() const;
  // max() when no burn has a tick left
  [[nodiscard]] MobStatClock::time_point next_burn_tick() const;
  // The only way HP goes up. Capped at the max. How much it healed
  int64_t Heal(int64_t amount);
  // Only a split soul's dummy, which shows its body's HP. Kept from 1 to max
  void MirrorHp(int64_t hp);
  // False and nothing taken when the mob has less MP than the amount
  bool UseMp(int32_t amount, MobStatClock::time_point now);
  // Takes the amount, down to 0
  void DrainMp(int32_t amount, MobStatClock::time_point now);
  // Adds Mob.wz mpRecovery once its interval passed. True when MP rose
  bool RegenMp(MobStatClock::time_point now);
  // Starts the Mob.wz hpRecovery interval below max HP. True when it did
  bool ArmHpRecovery(MobStatClock::time_point now);
  // The hpRecovery due now, 0 when none is. The caller heals the mob
  [[nodiscard]] int64_t TakeHpRecovery(MobStatClock::time_point now);
  // Removes the flagged statuses. The flags it removed
  MobStatFlags ResetTemporaryStat(const MobStatFlags& flags);
  // CMob::DoAttack 0xAE04D0 re-inits the zone for a damageSharingTime attack
  bool StartDamageSharing(int32_t attack_index, MobStatClock::time_point now);
  // Null until the mob's first damage sharing attack
  [[nodiscard]] const DamageSharingInfo* damage_sharing_info() const {
    return damage_sharing_info_.get();
  }
  [[nodiscard]] DamageSharingInfo* mutable_damage_sharing_info() {
    return damage_sharing_info_.get();
  }
  [[nodiscard]] bool IsDamageSharingOpen(MobStatClock::time_point now) const {
    return damage_sharing_info_ != nullptr &&
           now <= damage_sharing_info_->end();
  }
  [[nodiscard]] bool HasQueuedChainStep() const {
    return attack_chain_.queued != kNoMobChainStep;
  }
  // Null until Field::StartEscort gives an escort template a route
  [[nodiscard]] const Escort* escort() const { return escort_.get(); }
  [[nodiscard]] Escort* mutable_escort() { return escort_.get(); }
  void SetEscort(std::unique_ptr<Escort> escort);

  // CMobPool::OnMobEnterField 0xAF63D0 from the sealed flag on
  void EncodeEnterData(net::OutPacket& packet) const;
  // CMobPool::OnMobChangeController 0xAF66E0 from the calc damage index on
  void EncodeStatData(net::OutPacket& packet) const;
  // MobStat::DecodeTemporary 0xD29020
  void EncodeTemporary(net::OutPacket& packet) const;
  // MobStat::DecodeTemporary 0xD29020 for the flag's stats only
  void EncodeTemporary(net::OutPacket& packet, const MobStatFlags& flags,
                       MobStatClock::time_point now) const;
  // CMob::Init 0xAE3090
  void EncodeInitData(net::OutPacket& packet, MobAppearType appear) const;
  void EncodeAttackCooltimes(net::OutPacket& packet,
                             MobStatClock::time_point now) const;

 private:
  struct ClientMp {
    uint32_t character_id = 0;
    int32_t mp = 0;
  };
  struct TimeResist {
    int32_t skill_id = 0;
    MobStatClock::time_point end = MobStatClock::time_point::min();
  };

  // What a reset status leaves behind besides its entry
  void ClearTrailerData(MobStatFlag stat);
  MobStatFlags StoreTemporaryStats(
      std::span<const MobTemporaryStatEntry> entries, bool lifetime_allowed);
  void RecordStatChange(MobStatFlag stat, const MobTemporaryStatEntry* before,
                        MobStatClock::time_point now);
  void AdvanceCalcDamageStatIndex(bool refresh_only);

  const wz::MobTemplate* template_;
  std::shared_ptr<const wz::MobTemplate> owned_template_;
  uint32_t object_id_ = 0;
  uint32_t gen_index_;
  int16_t x_;
  int16_t y_;
  uint8_t move_action_;
  int16_t foothold_;
  int16_t home_foothold_;
  MobMoveControl move_control_ = MobMoveControl::kController;
  uint32_t blocked_attacks_ = 0;
  const MobGeometry* geometry_;
  int64_t hp_;
  int64_t carried_spawn_hp_ = 0;
  int32_t mp_;
  int32_t maple_point_reward_ = 0;
  bool sealed_instead_of_dead_ = false;
  bool seal_on_death_ = false;
  bool has_forced_stat_ = false;
  bool banban_casting_ = false;
  int32_t appear_option_ = 0;
  MobAppearType enter_appear_type_ = MobAppearType::kNormal;
  bool has_life_release_owner_ = false;
  bool has_shooting_mob_stat_ = false;
  uint8_t calc_damage_stat_index_ = 0;
  uint8_t calc_damage_stat_refreshes_ = 0;
  // The oldest index whose changes stat_changes_ still holds whole
  uint8_t stat_changes_from_ = 0;
  util::FixedVector<MobStatChange, kMaxMobStatChanges> stat_changes_;
  MobStatFlags temporary_flags_;
  std::optional<MobLaserState> laser_;
  util::FixedVector<MobTemporaryStatEntry, kMaxMobTemporaryStats>
      temporary_stats_;
  uint8_t carnival_team_ = kNoCarnivalTeam;
  int32_t effect_item_id_ = 0;
  int32_t phase_ = 0;
  int32_t current_zone_data_type_ = 0;
  int32_t ref_image_mob_id_ = 0;
  // CMob::Init 0xAE3090 -> CMob+0xD04, set walks a forward mob left
  bool wander_left_ = false;
  int32_t after_attack_ = kNoAfterAttack;
  int32_t after_attack_action_ = 0;
  uint8_t after_attack_left_ = 0;
  int32_t elite_grade_ = kNotElite;
  std::vector<int32_t> elite_skills_;
  EliteType elite_type_ = EliteType::kNone;
  int32_t total_dot_count_ = 0;
  util::FixedVector<BurnedInfo, kMaxBurnedInfos> burned_infos_;
  std::string link_team_;
  int32_t counter_prob_ = constants::kMobCounterProb;
  int32_t aggro_rank_ = constants::kMobAggroRank;
  int32_t unknown_team_1804_ = 0;
  uint32_t controller_ = 0;
  uint16_t ctrl_sn_ = 0;
  std::optional<uint16_t> controller_move_sn_;
  util::FixedVector<ClientMp, kMaxMobClientMps> client_mps_;
  std::array<TimeResist, kMaxMobTimeResists> time_resists_{};
  // A character went unrecorded, so a missing one may hold an acked MP
  bool client_mp_overflow_ = false;
  MobStatClock::time_point control_applied_at_;
  MobStatClock::time_point controller_pinned_until_;
  MobAttackWindow forced_attack_;
  uint32_t forced_attacks_taken_ = 0;
  MobStatClock::time_point forced_skill_until_;
  MobAttackWindow refused_attack_;
  MobAttackWindow reported_attack_;
  MobAttackWindow area_attack_reports_;
  MobAttackChain attack_chain_;
  MobAttackChain parked_attack_chain_;
  uint32_t parked_attack_chain_controller_ = 0;
  std::array<MobStatClock::time_point, kMaxBlockedMobAttacks>
      attack_step_hits_until_{};
  MobStatClock::time_point attack_block_set_at_;
  std::array<MobStatClock::time_point, kMaxBlockedMobAttacks>
      attack_ready_at_{};
  bool dead_ = false;
  uint8_t steal_flags_ = 0;
  util::FixedVector<DamageLogEntry, constants::kMaxDamageLogEntries>
      damage_log_;
  int64_t unlogged_damage_ = 0;
  MobStatClock::time_point last_hit_by_mob_ = MobStatClock::time_point::min();
  MobSkillState skill_state_;
  MobCastingBar casting_bar_;
  MobStatClock::time_point next_mp_regen_ = MobStatClock::time_point::max();
  MobStatClock::time_point next_hp_recovery_ = MobStatClock::time_point::max();
  uint32_t summoner_ = 0;
  uint32_t link_hp_target_ = 0;
  MobStatClock::time_point remove_at_ = MobStatClock::time_point::max();
  MobLeaveType remove_leave_ = MobLeaveType::kDie;
  MobStatClock::time_point active_at_ = MobStatClock::time_point::min();
  std::unique_ptr<MobBehavior> behavior_;
  std::unique_ptr<DamageSharingInfo> damage_sharing_info_;
  std::unique_ptr<Escort> escort_;
  MobBuffStageState buff_stage_;
  util::FixedVector<uint32_t, constants::kMaxExchangeSummons> exchange_summons_;
};

// A copy of stat whose skills are its own followed by extra, up to the slots
[[nodiscard]] std::shared_ptr<const wz::MobTemplate> MakeOwnedMobTemplate(
    const wz::MobTemplate& stat, std::span<const wz::MobSkillInfo> extra);

// What the user's hits by the mob's attack divide by, 0 for none
[[nodiscard]] DamageShareCounts GetDamageShareCounts(const Mob& mob,
                                                     uint32_t character_id,
                                                     int32_t attack_index);

// CMob::IsInMobZone 0xAA7DE0: zone rect, offset by the mob, holds the point
[[nodiscard]] bool IsInMobZone(const Mob& mob, int32_t x, int32_t y);

// CMob::IsApplyControlRequestMob 0xAAD0E0: mobs ApplyControl sends CP 642 for
[[nodiscard]] bool SendsApplyControl(const Mob& mob);
// CMob::ApplyControl 0xAB69E0 CP 642 priority. Lower is closer
[[nodiscard]] int32_t GetMobControlPriority(const Mob& mob, int32_t user_x,
                                            int32_t user_y, bool user_dead);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_MOB_H_
