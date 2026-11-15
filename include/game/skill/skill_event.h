#ifndef LONEMS_GAME_SKILL_SKILL_EVENT_H_
#define LONEMS_GAME_SKILL_SKILL_EVENT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::combat {
struct AttackRequest;
struct AttackResult;
struct NonTargetForceAtomPlan;
enum class PageGuard : uint8_t;
}  // namespace lonems::game::combat

namespace lonems::game::summoned {
class Summoned;
enum class SummonedLeaveType : uint8_t;
}  // namespace lonems::game::summoned

namespace lonems::game::skill {

// What a skill reacts to. Each fires where the client runs its own code
enum class SkillEvent : uint8_t {
  // LP 44 after ValidateStat 0x1710907, SetField with CharacterData 0xCF6E3C
  kStatChanged,
  // An accepted attack after its damage and kills, before its attack handler
  kAttackResolved,
  // A mob hit before its damage applies
  kHit,
  // The temporary stats of one reason ended, after their LP 46
  kTemporaryStatEnded,
  // After an LP 45 and ValidateStat
  kTemporaryStatSet,
  // The end of Field::AddUser, after every enter packet
  kEnterField,
  // HP fell to 0, after the death EXP loss
  kDeath,
  // A summon left the pool, after its LP 748
  kSummonedRemoved,
  // Every field tick, before the user's temporary stats expire
  kFieldTick,
  // A CP 111 hit that named a reflect or countered, after its HP loss
  kMobHitReflected,
  // A CP 111 hit by a mob that took no HP, before its relay
  kMobHitMissed,
  // The server's ASR roll kept a mob disease off the user
  kDiseaseResisted,
  // A CP 504 hit on a summon, after its HP loss and LP 755
  kSummonedHit,
  // An accepted teleport skill's CP 229, before its LP 44
  kTeleported,
  // A mob disease past the ASR roll, before it applies
  kDiseaseIncoming,
  // A CP 111 mob hit on the owner or a party member in a summon's range
  kSummonedAllyHit,
  // An accepted skill paid a forceCon from the gauge or an Aran combo cost
  kSkillCostPaid,
  // CP 382 / 383, or a CP 230 of the skill, before any answer
  kComboRequest,
  // An accepted attack with its bounded targets, before the first damage
  kAttackDamaging,
  // CP 293 caught atoms of the skill's ForceAtomRewards, one per packet
  kForceAtomArrived,
  // RecalcStats changed BasicStat::mhp, or CP 385 asked for the HP base
  kMaxHpChanged,
  // CP 521 from CFoxMan::TryDoingActionSet 0x8B5DC0, before its LP 509
  kFoxManActionSet,
  // CP 474 from TryDoingRepeatSkill 0x15565A0, on the open repeat's skill
  kRepeatSkillState,
  // An inventory change moved a worn equip, after its LP 42 and stats
  kEquipChanged,
  // CP 309 from CUserZeroSub::Tag 0x1586010, after the client's own swap
  kTag,
  // CP 310 from CWvsContext::SendZeroShareCashEquipPart 0x16D7850
  kZeroShareCashPart,
  // CP 311 from CUserLocal::UpdateZeroTagCoolTimeOut 0x1493700
  kZeroLastAssist,
  // CP 655 from CMob::SendExplosionStart 0xAB7F50, on its skill's hooks
  kMobExplosionStart,
  // CP 617 from CUserLocal::DoActiveSkill_FlameOrb 0x153A1A0, before its cost
  kFlameOrbRequest,
  kTemporaryStatExpiring,
  kSkillPrepared,
  // CP 509 after the client handled an LP 759, on the summon skill's hooks
  kSummonedAssistAttackDone,
  // A burn of the user's took mob HP, after its damage
  kMobBurnTick,
  kCount,
};

inline constexpr size_t kSkillEventCount =
    static_cast<size_t>(SkillEvent::kCount);
// The most entries of one reason a kTemporaryStatEnded event carries
inline constexpr size_t kMaxEndedTemporaryStats = 8;
// Hook copies up to this size stay on the stack
inline constexpr size_t kInlineSkillEventHooks = 32;
// The most skills one user keeps SkillValues for
inline constexpr size_t kMaxSkillValueSkills = 12;
// The values SkillValues keeps per skill
inline constexpr size_t kSkillValueCount = 3;

// CP 382 u8 of CUserLocal::RequestIncCombo 0x149ADB0, then the server's kinds
enum class ComboRequestKind : uint8_t {
  // CMob::OnHit 0xAEBCF8 for one damage line above 0
  kHit = 0,
  // CUserLocal::Update 0x152A5BC sends it in place of the decay
  kBossReverseTick = 1,
  // CP 383 from DecCombo 0x14BB400
  kDecay = 2,
  // CP 230 from ClearCombo 0x148EE20, the client's combo reached 0
  kClear = 3,
};

enum class TemporaryStatEndReason : uint8_t {
  // CP 230 or a server reset by reason
  kCancelled,
  // The field tick found the expiry passed
  kExpired,
};

struct SkillEventData {
  struct StatChanged {
    // The CS_* mask LP 44 carried, 0 for SetField
    uint64_t flags = 0;
    bool set_field = false;
  };
  struct AttackResolved {
    const combat::AttackResult* result = nullptr;
    int32_t skill_id = 0;
    const combat::AttackRequest* request = nullptr;
    // A shot whose jablin LP 622 granted: no stars and no MP were spent
    bool ex_jablin = false;
  };
  struct Hit {
    int32_t damage = 0;
    int32_t damage_before_guard = 0;
    bool lethal = false;
    // Set by a hook that kept the user alive: no damage, no later hooks
    bool prevented = false;
    // The part of the hit the PowerTransferGauge share took (MobHitLoss)
    int32_t power_transfer = 0;
    // The replay took the 5120011 share (MobHitLoss::viper_revenge)
    bool viper_revenge = false;
    // The CP 111 mob, 0 for a hit no mob made
    uint32_t mob_id = 0;
  };
  struct TemporaryStatEnded {
    // A copy of every entry of the reason that ended
    std::span<const stat::TemporaryStatEntry> entries;
    TemporaryStatEndReason reason = TemporaryStatEndReason::kCancelled;
  };
  struct TemporaryStatSet {
    // The stats the LP 45 carried
    stat::CharacterTemporaryStatFlag flag;
  };
  struct SummonedRemoved {
    // Already gone from the pool
    const summoned::Summoned* summoned = nullptr;
    summoned::SummonedLeaveType leave{};
  };
  struct MobHitReflected {
    uint32_t mob_id = 0;
    int32_t skill_id = 0;
    int32_t damage = 0;
    // The HP before the hit, which caps get_mob_damage_by_powerguard's share
    int32_t hp_before_hit = 0;
    // The CP 111 damage within the mob attack's bound, min(damage, HP) reads it
    int32_t hit_damage = 0;
    // The replay's counter guard roll passed, or the hit was not replayed
    bool countered = false;
  };
  struct MobHitMissed {
    uint32_t mob_id = 0;
    // 0 for a guard or a block, -1 for an evasion
    int32_t damage = 0;
    combat::PageGuard page_guard{};
    // The Parashock member guard of CheckMissByGuardSkill 0x1498740
    uint8_t guard = 0;
    // The hit replay matched the hit and rolled that guard itself
    bool guard_replayed = false;
    // The CP 111 update time, the client clock the hit was sent at
    uint32_t update_time = 0;
    // CP 111's last u32, what GetAddEvasionBySkill 0xD081C0 wrote
    int32_t evasion_skill_id = 0;
    // CheckMissByAddEvasionSkill 0x1498630 rolled that skill's evasion
    bool add_evasion_rolled = false;
  };
  struct DiseaseResisted {
    int32_t mob_skill_id = 0;
    int32_t mob_skill_level = 0;
  };
  struct SummonedHit {
    const summoned::Summoned* summoned = nullptr;
    // The mob CP 504 names, 0 when the packet names none
    uint32_t mob_id = 0;
    // The HP the hit took, after the clamp to what the summon had
    int32_t damage = 0;
  };
  struct Teleported {
    int32_t skill_id = 0;
    // The server position at the CP 229. The move path brings the end
    int16_t from_x = 0;
    int16_t from_y = 0;
  };
  struct DiseaseIncoming {
    int32_t mob_skill_id = 0;
    int32_t mob_skill_level = 0;
    // The CTS the disease would set
    stat::CharacterTemporaryStat stat{};
    // Set by a hook that blocked it: no stat, no later hooks
    bool prevented = false;
  };
  struct SummonedAllyHit {
    uint32_t summoned_id = 0;
    // The user the mob hit, the owner or a member of its party
    uint32_t character_id = 0;
    uint32_t mob_id = 0;
    // The HP the hit took
    int32_t damage = 0;
  };
  struct SkillCostPaid {
    int32_t skill_id = 0;
    // ActiveSkillConsume::force, 0 when only combo was paid
    int32_t force = 0;
    // ActiveSkillConsume::combo, 0 when only force was paid
    int32_t combo = 0;
    // Paid by the CP 105 / 106 / 107 attack whose kAttackResolved follows
    bool attack = false;
  };

  // Nonzero runs only that skill's hooks: the reason that ended, the summon
  int32_t subject_skill_id = 0;
  StatChanged stat_changed;
  AttackResolved attack_resolved;
  Hit hit;
  TemporaryStatEnded temporary_stat_ended;
  TemporaryStatSet temporary_stat_set;
  SummonedRemoved summoned_removed;
  MobHitReflected mob_hit_reflected;
  MobHitMissed mob_hit_missed;
  DiseaseResisted disease_resisted;
  SummonedHit summoned_hit;
  Teleported teleported;
  DiseaseIncoming disease_incoming;
  SummonedAllyHit summoned_ally_hit;
  SkillCostPaid skill_cost_paid;
  struct ComboRequest {
    ComboRequestKind kind = ComboRequestKind::kHit;
    // CP 382's skill, 0 for the Boss Reverse tick, the CP 230 skill for kClear
    int32_t skill_id = 0;
  };
  ComboRequest combo_request;
  struct AttackDamagingTarget {
    uint32_t mob_id = 0;
    // The damage the attack will deal the mob, after the replay's bounds
    int64_t damage = 0;
    // The mob's HP before the attack
    int64_t hp = 0;
    bool boss = false;
  };
  struct AttackDamaging {
    int32_t skill_id = 0;
    const combat::AttackRequest* request = nullptr;
    // The live targets in reach, in the order the attack damages them
    std::span<const AttackDamagingTarget> targets;
  };
  AttackDamaging attack_damaging;
  struct ForceAtomArrivedEntry {
    uint32_t key = 0;
    // The reward the server stored for the key
    int32_t value = 0;
    uint32_t target = 0;
    // Update 0x8AF140 writes it for 31221014 and a live 14000029 entry
    uint32_t next_target = 0;
    // 0x8AFBCE: where a live 14000029 atom hit, 0 for every other skill
    int32_t point_x = 0;
    int32_t point_y = 0;
  };
  struct ForceAtomArrived {
    // The sum of the rewards of every atom of the skill the packet caught
    int32_t value = 0;
    uint32_t count = 0;
    // Each caught atom of the skill, in packet order
    std::span<const ForceAtomArrivedEntry> entries;
  };
  ForceAtomArrived force_atom_arrived;
  struct MaxHpChanged {
    int32_t old_max_hp = 0;
    int32_t new_max_hp = 0;
  };
  MaxHpChanged max_hp_changed;
  struct FoxManActionSet {
    uint32_t update_time = 0;
    uint32_t action_set = 0;
    uint8_t upgraded = 0;
    uint8_t skill_level = 0;
    // Set by the hook that applied the action set
    bool accepted = false;
  };
  FoxManActionSet fox_man_action_set;
  struct RepeatSkillState {
    int32_t skill_id = 0;
    uint8_t level = 0;
    uint8_t state = 0;
    // Set by the hook that took the state, so it is relayed
    bool accepted = false;
  };
  RepeatSkillState repeat_skill_state;
  struct EquipChanged {
    // The worn positions the change touched, negative like the inventory's
    std::span<const int16_t> positions;
  };
  EquipChanged equip_changed;
  struct Tag {
    // The new main's TF, then the old main's, as the client swapped them
    int32_t mp = 0;
    int32_t sub_mp = 0;
  };
  Tag tag;
  struct ZeroShareCashPart {
    // A body part get_zeropart_from_bodypart 0x6A0450 maps to a zero part
    uint32_t body_part = 0;
    bool link = false;
  };
  ZeroShareCashPart zero_share_cash_part;
  struct MobExplosionStart {
    // A live mob of the user's field
    uint32_t mob_id = 0;
    int32_t skill_id = 0;
    // Set by the hook that answered with LP 619
    bool accepted = false;
  };
  MobExplosionStart mob_explosion_start;
  struct FlameOrbRequest {
    // 0 left, 1 right, 2 up, 3 down
    uint16_t direction = 0;
    // The hook that took the cast fills it and sets accepted
    combat::NonTargetForceAtomPlan* plan = nullptr;
    bool accepted = false;
  };
  FlameOrbRequest flame_orb_request;
  struct MobBurnTick {
    uint32_t mob_id = 0;
    // The burn's skill, the hook keys on it
    int32_t skill_id = 0;
    int64_t dealt = 0;
  };
  MobBurnTick mob_burn_tick;
};

// The learned level, 0 for a buff or value held without the skill
using SkillEventHook = void (*)(user::User& user, const wz::SkillEntry& skill,
                                int32_t level, SkillEventData& event);

// Per-user hook values the client keeps in CWvsContext and no packet sends
class SkillValues {
 public:
  [[nodiscard]] int64_t Get(int32_t skill_id, size_t index) const;
  [[nodiscard]] bool Has(int32_t skill_id) const;
  // False when kMaxSkillValueSkills other skills hold values
  bool Set(int32_t skill_id, size_t index, int64_t value);
  void Clear(int32_t skill_id);
  [[nodiscard]] size_t size() const { return count_; }
  template <typename Visit>
  void ForEachSkill(const Visit& visit) const {
    for (size_t i = 0; i < count_; ++i) {
      visit(entries_[i].skill_id);
    }
  }

 private:
  struct Entry {
    int32_t skill_id = 0;
    std::array<int64_t, kSkillValueCount> values{};
  };

  std::array<Entry, kMaxSkillValueSkills> entries_{};
  size_t count_ = 0;
};

// The most CP 255 acknowledgements the server waits for at once
inline constexpr size_t kMaxPendingCalcDamageValues = 8;

// CWvsContext nDragonFury +0x705C, which CheckDragonFury 0x16D5BB0 keeps
inline constexpr SkillId kDragonFurySkill = SkillId::kEvan8DragonFury;
inline constexpr size_t kDragonFuryValue = 0;
[[nodiscard]] int32_t GetDragonFury(const SkillValues& values);

// CUserLocal+0xD2CC m_nCombo, kept for job 2000's 20000017 too
inline constexpr SkillId kAranComboSkill = SkillId::kAranComboAbility;
inline constexpr size_t kAranComboValue = 0;
[[nodiscard]] int32_t GetAranCombo(const SkillValues& values);

// A passive whose first SkillValues slot draws a lasting effect while nonzero
struct PassiveEffect {
  SkillId skill;
  uint8_t flag;
};
// CUserRemote::CheckDelayedEffect 0x1567870 flag bits, 0x01 is layer 22
inline constexpr std::array<PassiveEffect, 2> kPassiveEffects = {{
    {.skill = SkillId::kDarkKnightFinalPact16, .flag = 0x01},
    {.skill = kDragonFurySkill, .flag = 0x02},
}};
[[nodiscard]] uint8_t GetPassiveEffectFlags(const SkillValues& values);

// CWvsContext::GetBeastTamerAnimalMode 0x1710B90: CWvsContext+0x483C, no writer
inline constexpr SkillId kBeastTamerModeSkill =
    SkillId::kBeastTamerJrModeCancel;
inline constexpr size_t kBeastTamerModeValue = 0;
[[nodiscard]] int32_t GetBeastTamerMode(const SkillValues& values);

// The SkillValues a client packet handler recomputes itself and announces
// with an empty CP 255 (CheckDragonFury 0x16D5BB0, CheckReincarnation
// 0x16D56E0), so an attack sent before that CP 255 used the old set. Every
// other CP 255 the client sends is queued as a marker, so each CP 255
// acknowledges the set it was sent for
class ClientCalcDamageValues {
 public:
  using Values = std::array<int64_t, kSkillValueCount>;

  // What the client acknowledged or an attack proved, read by the replay
  [[nodiscard]] const SkillValues& applied() const { return applied_; }
  // A new set for one skill, one CP 255 expected for it
  void Push(int32_t skill_id, const Values& values);
  // One CP 255 that changes no value: an LP 45 or LP 46 IsCalcDamageStat flag
  void ExpectAcknowledgement();
  // The same, with the entries as they were before that LP 45 or LP 46
  void ExpectAcknowledgement(const stat::TemporaryStatChanges& before,
                             std::chrono::steady_clock::time_point now);
  // SetField with CharacterData: the client applies before any attack. A
  // set that differs from the old one costs a CP 255, which the marker eats
  void ApplyAtSetField(int32_t skill_id, const Values& values, bool changed);
  // SetField with CharacterData: every set sent before it is applied, and
  // the CP 255s the client sent for them still come
  void ClearPending();
  // CP 255: the oldest set or marker reaches the client
  void Acknowledge();

  // The entries the client may still be computing with, newest last
  [[nodiscard]] size_t pending_count() const { return count_; }
  // Every CP 255 the server still expects, markers included
  [[nodiscard]] size_t pending_acknowledgements() const;
  // The entry at index holds a set no attack proved yet
  [[nodiscard]] bool HoldsValuesAt(size_t index) const;
  // An LP 45 or LP 46 queued at or after since with its earlier entries
  [[nodiscard]] bool HoldsBeforeAt(
      size_t index, std::chrono::steady_clock::time_point since) const;
  [[nodiscard]] const stat::TemporaryStatChanges& BeforeAt(size_t index) const {
    return before_[(head_ + index) % before_.size()];
  }
  // The entry at index is an LP 45 or LP 46 that is not HoldsBeforeAt
  [[nodiscard]] bool IsBareMarkerAt(
      size_t index, std::chrono::steady_clock::time_point since) const;
  // Drops the earlier entries of every pending change of stat
  void ForgetBefore(stat::CharacterTemporaryStat stat);
  // applied() with the first depth sets that no attack proved on top
  void AppliedAt(size_t depth, SkillValues& out) const;
  // An attack matched the client with the first depth sets applied
  void Prove(size_t depth);
  // The acknowledged sets no attack proved yet, applied() without them
  [[nodiscard]] bool HasUnprovenStep() const { return step_count_ != 0; }
  void BeforeUnprovenSteps(SkillValues& out) const;
  // An attack matched the client without them: a CP 255 came for something
  // else, so they go back in front of the queue
  void StepBack();
  // An attack matched applied() and not the step back
  void ProveSteps() { step_count_ = 0; }

 private:
  struct PendingValues {
    int32_t skill_id = 0;
    Values values{};
    // An attack already showed the client had it, so applied() holds it
    bool proven = false;
    // The CP 255s it takes and changes nothing with, 0 for a set
    uint32_t markers = 0;
    // before_ holds this marker's earlier entries, so it never joins another
    bool has_before = false;
    std::chrono::steady_clock::time_point before_at;
  };
  struct Step {
    PendingValues pending;
    Values previous{};
  };

  [[nodiscard]] PendingValues& At(size_t index) {
    return pending_[(head_ + index) % pending_.size()];
  }
  [[nodiscard]] const PendingValues& At(size_t index) const {
    return pending_[(head_ + index) % pending_.size()];
  }
  [[nodiscard]] static Values Read(const SkillValues& values, int32_t skill_id);
  static void Write(SkillValues& values, int32_t skill_id, const Values& set);
  void PushPending(const PendingValues& pending);
  // Joins the markers at the back, so a burst of buffs takes one entry
  void PushMarkers(uint64_t count);
  void PopFront();

  SkillValues applied_;
  std::array<PendingValues, kMaxPendingCalcDamageValues> pending_{};
  // By pending_ slot, read only while its has_before is set
  std::array<stat::TemporaryStatChanges, kMaxPendingCalcDamageValues> before_{};
  size_t head_ = 0;
  size_t count_ = 0;
  std::array<Step, kMaxSkillValueSkills> steps_{};
  size_t step_count_ = 0;
};

// False makes PassiveSkillData::Update skip the skill's level data
using PassiveSkillGate = bool (*)(const SkillValues* values);

// Hooks run while the skill is learned, a buff reason or in SkillValues
class SkillEventSubscriptions {
 public:
  void Rebuild(const character::CharacterData& character,
               const stat::TemporaryStats& temporary,
               const SkillValues& values);
  // Indexes into the frozen hook table, in the order they run
  [[nodiscard]] std::span<const uint16_t> Get(SkillEvent event) const;
  [[nodiscard]] bool empty() const { return hooks_.empty(); }
  [[nodiscard]] size_t size() const { return hooks_.size(); }

 private:
  std::vector<uint16_t> hooks_;
  std::vector<int32_t> skills_;
  std::array<size_t, kSkillEventCount + 1> begin_{};
};

// A copy of hooks that outlives a Rebuild, on the heap only past the inline
class SkillEventHookCopy {
 public:
  explicit SkillEventHookCopy(std::span<const uint16_t> hooks);
  [[nodiscard]] std::span<const uint16_t> hooks() const;

 private:
  std::array<uint16_t, kInlineSkillEventHooks> inline_{};
  std::vector<uint16_t> spilled_;
  size_t count_ = 0;
};

[[nodiscard]] std::string_view SkillEventName(SkillEvent event);

// Static init only, before FreezeSkillEvents
void RegisterSkillEvent(int32_t skill_id, SkillEvent event,
                        SkillEventHook hook);
void RegisterPassiveSkillGate(int32_t skill_id, PassiveSkillGate gate);
// Static init only: the skill's SkillValues ride a channel or shop move
void RegisterMigratedSkillValues(int32_t skill_id);
// The values of the registered skills among all, for the migration ticket
[[nodiscard]] SkillValues CopyMigratedSkillValues(const SkillValues& all);
// Sorts the tables. False on a duplicate or an id Skill.wz lacks
[[nodiscard]] bool FreezeSkillEvents();
// nullptr when the skill's level data always applies
[[nodiscard]] PassiveSkillGate FindPassiveSkillGate(int32_t skill_id);
// Whether a frozen hook exists for the skill and event
[[nodiscard]] bool HasSkillEvent(int32_t skill_id, SkillEvent event);
// The skill id and event of one frozen hook, for logs and commands
[[nodiscard]] int32_t SkillEventHookSkill(uint16_t hook);
[[nodiscard]] SkillEvent SkillEventHookEvent(uint16_t hook);
// Runs the user's subscribed hooks of the event in ascending skill id order
void RunSkillEvents(user::User& user, SkillEvent event, SkillEventData& data);
// The same over hooks copied before a change that may unsubscribe them
void RunSkillEvents(user::User& user, SkillEvent event, SkillEventData& data,
                    std::span<const uint16_t> hooks);

// Taken before a reset, so a reason's kTemporaryStatEnded hooks still run
class TemporaryStatEndWatch {
 public:
  TemporaryStatEndWatch(const SkillEventSubscriptions& subscriptions,
                        const stat::TemporaryStats& temporary);
  // One kTemporaryStatEnded per reason whose entries the user no longer holds
  void Fire(user::User& user, TemporaryStatEndReason reason) const;

 private:
  SkillEventHookCopy hooks_;
  std::array<stat::TemporaryStatEntry, kMaxEndedTemporaryStats> entries_{};
  size_t entry_count_ = 0;
};

}  // namespace lonems::game::skill

#define LONEMS_SKILL_EVENT_CONCAT_INNER(a, b) a##b
#define LONEMS_SKILL_EVENT_CONCAT(a, b) LONEMS_SKILL_EVENT_CONCAT_INNER(a, b)
#define LONEMS_SKILL_EVENT_IMPL(skill_id, skill_event, counter)           \
  static void LONEMS_SKILL_EVENT_CONCAT(LoneMSSkillEvent, counter)(       \
      ::lonems::user::User & user, const ::lonems::wz::SkillEntry& skill, \
      int32_t level, ::lonems::game::skill::SkillEventData& event);       \
  [[maybe_unused]] static const bool LONEMS_SKILL_EVENT_CONCAT(           \
      kLoneMSSkillEventRegistered, counter) = [] {                        \
    ::lonems::game::skill::RegisterSkillEvent(                            \
        ::lonems::game::skill::SkillIdValue(skill_id), skill_event,       \
        &LONEMS_SKILL_EVENT_CONCAT(LoneMSSkillEvent, counter));           \
    return true;                                                          \
  }();                                                                    \
  static void LONEMS_SKILL_EVENT_CONCAT(LoneMSSkillEvent, counter)(       \
      [[maybe_unused]] ::lonems::user::User & user,                       \
      [[maybe_unused]] const ::lonems::wz::SkillEntry& skill,             \
      [[maybe_unused]] int32_t level,                                     \
      [[maybe_unused]] ::lonems::game::skill::SkillEventData& event)
#define LONEMS_SKILL_EVENT(skill_id, skill_event) \
  LONEMS_SKILL_EVENT_IMPL(skill_id, skill_event, __COUNTER__)

#define LONEMS_MIGRATED_SKILL_VALUES_IMPL(skill_id, counter)    \
  [[maybe_unused]] static const bool LONEMS_SKILL_EVENT_CONCAT( \
      kLoneMSMigratedSkillValuesRegistered, counter) = [] {     \
    ::lonems::game::skill::RegisterMigratedSkillValues(         \
        ::lonems::game::skill::SkillIdValue(skill_id));         \
    return true;                                                \
  }()
#define LONEMS_MIGRATED_SKILL_VALUES(skill_id) \
  LONEMS_MIGRATED_SKILL_VALUES_IMPL(skill_id, __COUNTER__)

#define LONEMS_PASSIVE_SKILL_GATE_IMPL(skill_id, counter)                 \
  static bool LONEMS_SKILL_EVENT_CONCAT(LoneMSPassiveSkillGate, counter)( \
      const ::lonems::game::skill::SkillValues* values);                  \
  [[maybe_unused]] static const bool LONEMS_SKILL_EVENT_CONCAT(           \
      kLoneMSPassiveSkillGateRegistered, counter) = [] {                  \
    ::lonems::game::skill::RegisterPassiveSkillGate(                      \
        ::lonems::game::skill::SkillIdValue(skill_id),                    \
        &LONEMS_SKILL_EVENT_CONCAT(LoneMSPassiveSkillGate, counter));     \
    return true;                                                          \
  }();                                                                    \
  static bool LONEMS_SKILL_EVENT_CONCAT(LoneMSPassiveSkillGate, counter)( \
      [[maybe_unused]] const ::lonems::game::skill::SkillValues* values)
#define LONEMS_PASSIVE_SKILL_GATE(skill_id) \
  LONEMS_PASSIVE_SKILL_GATE_IMPL(skill_id, __COUNTER__)

#endif  // LONEMS_GAME_SKILL_SKILL_EVENT_H_
