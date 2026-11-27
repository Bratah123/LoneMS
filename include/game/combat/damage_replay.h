#ifndef LONEMS_GAME_COMBAT_DAMAGE_REPLAY_H_
#define LONEMS_GAME_COMBAT_DAMAGE_REPLAY_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_mob.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/combat/combat.h"
#include "game/constants/skill/combat_constants.h"
#include "game/mob/mob.h"
#include "game/skill/skill_event.h"
#include "game/stat/temporary_stat.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::stat {
class SecondaryStat;
struct AdditionalItemEffect;
struct AttackItemOption;
struct BasicStat;
struct EquipUpgradeCounts;
struct PassiveSkillData;
}  // namespace lonems::game::stat

namespace lonems::wz {
class MobTemplate;
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::combat {

// The randoms one attack packet drew from CalcDamage +0, a block per target
struct AttackDraws {
  std::array<CalcDamageRandoms, kMaxAttackTargets> randoms{};
  size_t count = 0;
  // The stream and every resync candidate before these draws
  Rand32 before;
  std::array<Rand32, constants::kMaxDamageReplayCandidates> candidates_before{};
  size_t candidate_count = 0;
  // Blocks drawn since the seed before this packet
  uint64_t first_block = 0;

  [[nodiscard]] std::span<const CalcDamageRandoms> blocks() const {
    return std::span(randoms).first(count);
  }
};

struct FreshMobStatus {
  uint32_t mob_id = 0;
  mob::MobStatFlag stat = mob::MobStatFlag::kPAD;
  std::optional<mob::MobTemporaryStatEntry> before = std::nullopt;
  uint8_t stat_index = 0;
  std::chrono::steady_clock::time_point at;
};

// A listed target the field found alive, in reach and of its template
struct ReplayTarget {
  CalcDamageMob previous_mob;
  std::array<CalcDamageMobStatus, mob::kMaxMobTemporaryStats>
      previous_statuses{};
  std::optional<uint8_t> previous_stat_index = std::nullopt;
  int32_t previous_freeze_count = 0;
  bool previous_ember = false;
  // Its place in the packet, which picks its block of randoms
  size_t index = 0;
  CalcDamageMob mob;
  // The mob's statuses, which mob.statuses views
  std::array<CalcDamageMobStatus, mob::kMaxMobTemporaryStats> statuses{};
  // The MDamageInput mob zone members, which differ by mob
  bool has_mob_zone = false;
  int32_t mob_zone_in_rate = 0;
  int32_t mob_zone_out_rate = 0;
  int32_t mob_zone = 0;
  bool in_mob_zone_state = false;
  // ApplyGuidedBulletDamage 0xD08120's GuidedBullet mob is this mob's object id
  bool guided_bullet = false;
  // MobStat +0xA8 mSpeed_, the ice count of the Speed status trailer
  int32_t freeze_count = 0;
  // MobStat +948 nEmber, the first extra of the Ember status
  bool ember = false;
  // CMob +2124, which the attack's target byte must equal
  uint8_t calc_damage_stat_index = 0;
  // How far the target byte may lag: those advances only refreshed a status
  uint8_t calc_damage_stat_refreshes = 0;
  // CMob::_ZtlSecureGet_m_nMP 0x148AC50: the attacking mob's MP if known
  std::optional<int32_t> client_mp;
  const wz::MobTemplate* mob_template = nullptr;
  int32_t mob_job_category = 0;
  int32_t mob_category = 0;
  int32_t hp_tag_color = 0;
  int32_t fixed_damage = 0;
  std::optional<uint8_t> equip_upgrade_group = std::nullopt;
  // Why no attack on this mob is replayed, kExact when one may be
  CalcDamageSupport support = CalcDamageSupport::kExact;

  ReplayTarget() = default;
  ReplayTarget(const ReplayTarget&) = delete;
  ReplayTarget& operator=(const ReplayTarget&) = delete;
  ReplayTarget(ReplayTarget&&) = delete;
  ReplayTarget& operator=(ReplayTarget&&) = delete;
  ~ReplayTarget() = default;
};

// The client sender of one attack, each passing its own CalcDamage literals
enum class CalcDamageCallSite : uint8_t {
  kMeleePhysical,
  kMeleeMagic,
  kShootPhysical,
  // TryDoingShootAttack 0x14F7F6D: star 5, no soul, boss, party or time
  kShootMagic,
  kMagic,
  // TryDoingJaguarSkill 0xD5E630 and AttackToTargetMob on the owner's +0
  kJaguar,
  // TryDoingMeleeAttackOnMob 0x1521615: nMobCount 1, star 5, no soul or boss
  kBeastTamerHawk,
  // 0x151FE85: nMobCount 1, star 5, no soul or boss, tKeyDown 0
  kBeastTamerHawkMagic,
  // OnSoulBombAttack 0x154516D: star 5, no soul, boss, party or keydown
  kSoulBomb,
  // TryDoingDropTargetAttack 0x152360A: Soul Bomb's literals, rolled nAction
  kSoulShear,
  // TryDoingForceAtomAttack_NonTarget 0x1518205: nMobCount 1, tKeyDown 0
  kNonTargetForceAtom,
  // CSummoned::TryDoingAttackManual 0xD5B932 on the owner's +0: nAction 0
  kSummonedManual,
};
// The sender of an attack of this type, magic when it calls MDamageForPvM
[[nodiscard]] CalcDamageCallSite GetCalcDamageCallSite(AttackType type,
                                                       bool magic);

[[nodiscard]] std::string_view ReplayVariantKindName(ReplayVariantKind kind);

// The inputs one variant changes, absolute values. It runs on the base
// attack's randoms, since none of these draws one
struct ReplayVariant {
  ReplayVariantKind kind = ReplayVariantKind::kBase;
  int32_t tag = 0;
  int32_t proven_skill_id = 0;
  // CUserLocal nReincarnation, which only the melee sender passes
  int32_t reincarnation = 0;
  // CWvsContext nDragonFury and the GetMAD total it gives
  int32_t dragon_fury = 0;
  int32_t total_mad = 0;
  std::optional<int32_t> total_pad = std::nullopt;
  bool previous_mob_statuses = false;
  // pCalcDamageInfo +16
  int32_t clone_skill_id = 0;
  // MDamageInput::guided_bullet_before
  int32_t guided_bullet_before = kGuidedBulletAsLive;
  // The attacker rebuilt from earlier temporary stats, nullptr for the live one
  const CalcDamageUser* user = nullptr;
  // CalcDamageAttack::ar01_pad
  int32_t ar01_pad = 0;
  // Also tried when the base matches, to learn whether the two differ
  bool check_on_match = false;
};

// One client state behind the server: its temporary stats and attacker
struct TemporaryReplayState {
  stat::TemporaryStats temporary;
  CalcDamageUser user;
};

// What P/MDamageForPvM read for one attack, built from the live character
struct AttackReplayInput {
  bool previous_mob_statuses = false;
  uint32_t character_id = 0;
  std::string_view character_name;
  const AttackRequest* request = nullptr;
  const CalcDamageSkillSource* skills = nullptr;
  const wz::SkillEntry* skill_entry = nullptr;
  const DamageBranchSet* damage_branches = nullptr;
  // IsMDamageAttack: the sender calls MDamageForPvM
  bool magic = false;
  CalcDamageCallSite site = CalcDamageCallSite::kMeleePhysical;
  CalcDamageUser user;
  CalcDamageSkill skill;
  CalcDamageAttack attack;
  // What MDamageForPvM reads past the shared inputs, the mob set per target
  MDamageInput magic_input;
  // The attacker's BasicStat, for the set OptionToMob table (+204)
  const stat::BasicStat* basic = nullptr;
  // ApplyItemOption 0x14DC9A0 alone, for senders with no ApplySocketOption
  const stat::AttackItemOption* item_option = nullptr;
  // CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 reads CharacterData +3527
  const stat::EquipUpgradeCounts* equip_upgrade = nullptr;
  // Set when Mana Burn appended the last line, so the formula wrote one less
  std::optional<ManaBurn> mana_burn = std::nullopt;
  // The lines and targets the sender gives for the server's state
  AttackCount count = {};
  // CUserLocal +0xBC38, which the melee sender's a5 reads
  int32_t final_attack_source_skill = 0;
  // Why no target of this attack is replayed, kExact when they may be
  CalcDamageSupport support = CalcDamageSupport::kExact;
  // The other states the client may have computed the attack in, in order
  std::array<ReplayVariant, constants::kMaxReplayVariants> variants{};
  size_t variant_count = 0;
  // Set for a voyage skill, whose lines replace the CalcDamage call
  std::optional<VoyageSkillDamageInput> voyage = std::nullopt;

  [[nodiscard]] std::span<const ReplayVariant> variant_list() const {
    return std::span(variants).first(variant_count);
  }
};

// The base inputs as a variant of this kind, for a builder to change
[[nodiscard]] ReplayVariant MakeBaseVariant(const AttackReplayInput& input,
                                            ReplayVariantKind kind,
                                            int32_t tag);
// The inputs with the CWvsContext values the client may have used
[[nodiscard]] ReplayVariant MakeCalcDamageValuesVariant(
    const AttackReplayInput& input, const character::CharacterData& character,
    const stat::SecondaryStat& secondary, const stat::TemporaryStats& temporary,
    const skill::SkillValues& values, ReplayVariantKind kind, int32_t tag);
// False when full or when the variant gives the base's or a listed
// variant's inputs, which the replay could not tell apart
bool AddReplayVariant(AttackReplayInput& input, const ReplayVariant& variant);

using ReplayVariantsFunction = void (*)(const user::User&, AttackReplayInput&);
void RegisterReplayVariants(int32_t skill_id, ReplayVariantsFunction function);
void AddSkillReplayVariants(const user::User& user, AttackReplayInput& input);
[[nodiscard]] ReplayVariant MakeAddAttackCountVariant(
    const AttackReplayInput& input, const user::User& user, int32_t count);

// The CalcDamageUser of a live character for one skill and weapon type
[[nodiscard]] CalcDamageUser MakeCalcDamageUser(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::PassiveSkillData& psd,
    const stat::TemporaryStats& temporary, int32_t skill_id,
    int32_t weapon_type);
// The live inputs the server does not hold for an attack, kExact for none
[[nodiscard]] CalcDamageSupport GetLiveInputSupport(
    const stat::BasicStat& basic);

// The weapon and shield slots as the CalcDamage callers read them
struct EquippedWeapon {
  // The main form's CUser +0x7C0, a beta Zero's Lapis
  int32_t weapon_id = 0;
  int32_t shield_id = 0;
  int32_t weapon_type = 0;
  // IsEquipedDualDagger: a dagger at aEquipped[11], a katara at [10]
  bool dual_dagger = false;
  // The bShieldEquiped flag the PvM callers pass SecondaryStat::GetPAD 0xD0C610
  bool shield_equipped = false;
};
[[nodiscard]] EquippedWeapon GetEquippedWeapon(
    const character::CharacterData& character);
// The GetACC / GetPAD / GetMAD totals the CalcDamage callers pass
void FillAttackTotals(CalcDamageUser& user,
                      const character::CharacterData& character,
                      const stat::BasicStat& basic,
                      const stat::SecondaryStat& secondary,
                      const stat::TemporaryStats& temporary, int32_t bullet_id,
                      bool shield_equipped, int32_t dragon_fury);
// The accuracy, PDD and MDD totals the psd stat to damage rates read
void FillStatToDamage(CalcDamageUser& user,
                      const character::CharacterData& character,
                      const stat::BasicStat& basic,
                      const stat::SecondaryStat& secondary,
                      const stat::TemporaryStats& temporary);
// The MDamageInput the server holds. No packet sets the rest, so it is 0
[[nodiscard]] MDamageInput MakeMDamageInput(
    const character::CharacterData& character,
    const stat::PassiveSkillData& psd, int32_t skill_id);
// What the attacker's session holds for the formula besides its character
struct ReplaySession {
  uint32_t character_id = 0;
  // 0 without a party
  int32_t party_id = 0;
  // What the skill events keep, CUserLocal nReincarnation among them
  const skill::SkillValues* skill_values = nullptr;
  // CUserLocal bNextAttackCritical, the last kept call's output
  bool next_attack_critical = false;
  int32_t field_type = 0;
  // CUserLocal::GetStarForceClass 0x1488DA0 of the attacker
  int32_t star_force_class = CalcDamageAttack::kMaxStarForceClass;
  // CharacterData +3367 .. +3523 of the attacker, none when null
  const stat::AdditionalItemEffect* additional = nullptr;
  // CUserLocal +0xBC38: the source skill of the last LP 672, 0 since SetField
  int32_t final_attack_source_skill = 0;
  // GetAr01AreaPAD 0x4BBD80 at the server position, 0 outside any ar01 area
  int32_t ar01_pad = 0;
  // The other value, while an area is in flight or the attacker at its edge
  std::optional<int32_t> ar01_alternative = std::nullopt;
};
// The CalcDamageAttack one sender passes for an attack packet
[[nodiscard]] CalcDamageAttack MakeCalcDamageAttack(
    const character::CharacterData& character,
    const CalcDamageSkillSource& skills, const stat::TemporaryStats& temporary,
    const AttackRequest& request, const wz::SkillEntry* skill,
    CalcDamageCallSite site, const ReplaySession& session);

// CAvatar +0x730 0x576FE0: the weapon's attack, or a katara's beside a dagger
[[nodiscard]] int32_t GetAttackActionType(
    const character::CharacterData& character);
// What the senders read to count one attack's lines and targets
[[nodiscard]] AttackCountInput MakeAttackCountInput(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const AttackRequest& request,
    const wz::SkillEntry* skill, int32_t skill_level, int32_t field_type);

// Every input of one attack, the user and attack parts included
[[nodiscard]] AttackReplayInput MakeAttackReplayInput(
    const ReplaySession& session, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const AttackRequest& request,
    const wz::SkillEntry* skill, const AttackCount& count);
// A melee input of a jaguar CP 503 made into what the jaguar senders pass
void SetJaguarCallSite(AttackReplayInput& input);
// A magic input of a death summon CP 503 made into what its sender passes
void SetSummonedManualCallSite(AttackReplayInput& input);

// The CalcDamageMob of a live mob, its statuses written to storage
[[nodiscard]] CalcDamageMob MakeLiveCalcDamageMob(
    const mob::Mob& mob, std::span<CalcDamageMobStatus> storage,
    std::span<const FreshMobStatus> previous = {});
// Fills target in place, rewinding the mob to the target byte the client sent
void FillReplayTarget(ReplayTarget& target, size_t index,
                      uint8_t sent_stat_index, const mob::Mob& mob,
                      const stat::TemporaryStats& temporary, int32_t job,
                      uint32_t attacker_id,
                      std::span<const FreshMobStatus> previous = {});
// The mob and MDamageInput one target passes, from the attack's base input
// and the attacker's BasicStat (none when null)
void MakeReplayTargetInputs(const ReplayTarget& target,
                            const MDamageInput& base,
                            const stat::BasicStat* basic, CalcDamageMob& mob,
                            MDamageInput& extra);

// nAttackDistance of one packet target, nullopt when the packet lacks it
[[nodiscard]] std::optional<int32_t> GetAttackDistance(
    const AttackReplayInput& input, size_t index);
// Why one target of an attack has no exact lines, kExact when it has
[[nodiscard]] CalcDamageSupport GetReplaySupport(const AttackReplayInput& input,
                                                 const ReplayTarget& target);
// The attack's target byte names the mob's current calc damage stat index
[[nodiscard]] bool IsMobStatInStep(uint8_t sent, const ReplayTarget& target);
// The lines P/MDamageForPvM computes for one packet target
void ReplayTargetLines(const AttackReplayInput& input,
                       const CalcDamageRandoms& randoms,
                       const ReplayTarget& target, DamageBranchState& state,
                       CalcDamageLines& out);
// TryDoingMeleeAttack 0x14E54A2: the nAttackCount one target passes
[[nodiscard]] int32_t GetTargetAttackCount(const AttackReplayInput& input,
                                           bool boss);
// What the attack's sender does to one target's lines after the formula
[[nodiscard]] AttackPostStep MakeAttackPostStep(const AttackReplayInput& input,
                                                const ReplayTarget& target);
// The most each unmatched line of target deals: the bound or a post step's
void GetFallbackLineBounds(const AttackReplayInput& input,
                           const ReplayTarget& target, int64_t max_damage,
                           std::span<int64_t, kMaxAttackHits> bounds);

enum class ReplayVerdict : uint8_t {
  // No listed target was one the port computes
  kNotReplayed,
  // Every replayed target matched the client's lines at one position
  kMatched,
  // Matched where the stream was lost, so trusted only from the next match
  kUnconfirmed,
  // A replayed line differs from the client's
  kMismatched,
};
[[nodiscard]] std::string_view ReplayVerdictName(ReplayVerdict verdict);

// The first line of an attack the replay computed differently
struct DamageMismatch {
  uint32_t mob_id = 0;
  int32_t template_id = 0;
  uint8_t line = 0;
  int32_t client = 0;
  int32_t server = 0;
};

// What the replay made of one attack, by packet target
struct AttackReplay {
  ReplayVerdict verdict = ReplayVerdict::kNotReplayed;
  // Why the first target the replay left out was left out, kExact for none
  CalcDamageSupport skipped = CalcDamageSupport::kExact;
  std::array<bool, kMaxAttackTargets> matched{};
  std::array<std::array<bool, kMaxAttackHits>, kMaxAttackTargets> critical{};
  // The resync search moved the stream by this many blocks
  int32_t resync_blocks = 0;
  // Set for kMismatched, with the count of targets whose lines differ
  std::optional<DamageMismatch> first_mismatch;
  size_t mismatched_targets = 0;
  // 1 + the index of the variant whose lines matched, 0 for the base
  size_t variant = 0;
  ReplayVariantKind variant_kind = ReplayVariantKind::kBase;
  int32_t variant_tag = 0;
  // Variants tried at the kept position whose lines differ, a bit each
  uint32_t ruled_out = 0;

  [[nodiscard]] bool RuledOut(const size_t index) const {
    return (ruled_out >> index & 1U) != 0;
  }

  // The client's lines of this target are the formula's, criticals known
  [[nodiscard]] bool exact(const size_t index) const {
    return verdict == ReplayVerdict::kMatched && index < matched.size() &&
           matched[index];
  }
};

// Attacks by verdict since the seed
struct DamageReplayStats {
  uint64_t not_replayed = 0;
  uint64_t matched = 0;
  uint64_t unconfirmed = 0;
  uint64_t mismatched = 0;
  uint64_t resyncs = 0;
};

// One user's CalcDamage +0 stream, resynced by whole 11-draw blocks
class DamageReplay {
 public:
  // CalcDamage::SetSeed 0xD080B0, only for a SetField with CharacterData
  void Seed(const std::array<uint32_t, 3>& seeds);
  [[nodiscard]] bool seeded() const { return seeded_; }
  [[nodiscard]] const CalcDamage& calc_damage() const { return calc_damage_; }
  [[nodiscard]] bool in_step() const { return calc_damage_.in_step(); }
  // Blocks drawn since the seed, counted along the position the stream holds
  [[nodiscard]] uint64_t block() const { return block_; }
  [[nodiscard]] size_t candidate_count() const { return candidate_count_; }
  [[nodiscard]] const AttackReplay& last_replay() const { return last_replay_; }
  [[nodiscard]] const DamageReplayStats& stats() const { return stats_; }
  // CalcDamage +256 / +257 after the last attack the stream kept
  [[nodiscard]] const DamageBranchState& branch_state() const {
    return branch_state_;
  }
  [[nodiscard]] bool next_attack_critical() const {
    return next_attack_critical_;
  }
  // CUserLocal +0xD408, set by a jablin shot (0x14FAAF6) and a new field
  void set_next_attack_critical(const bool critical) {
    next_attack_critical_ = critical;
  }

  // A block per listed target, since the client drew before it sent them
  [[nodiscard]] AttackDraws Draw(const AttackRequest& request);
  // A block per target of a +0 call another packet carries, to resolve
  [[nodiscard]] AttackDraws DrawTargets(size_t targets);
  // Keeps the position whose lines match the client's, else searches one
  [[nodiscard]] AttackReplay Resolve(const AttackDraws& draws,
                                     const AttackReplayInput& input,
                                     std::span<const ReplayTarget> targets,
                                     std::chrono::steady_clock::time_point now);

  // Advances the stream for a CalcDamage +0 call outside CP 105 / 106 / 107
  void DrawUnseen(size_t targets);

 private:
  struct Check {
    size_t index = 0;
    const ReplayTarget* target = nullptr;
  };
  // What one position's calls wrote, committed only for the kept position
  struct Trial {
    DamageBranchState branch_state;
    bool next_attack_critical = false;
  };
  [[nodiscard]] AttackReplay Replay(const AttackDraws& draws,
                                    const AttackReplayInput& input,
                                    std::span<const ReplayTarget> targets,
                                    std::chrono::steady_clock::time_point now);
  // The first check whose lines differ, nullopt when all match
  [[nodiscard]] static std::optional<size_t> Match(
      const AttackReplayInput& input, std::span<const CalcDamageRandoms> blocks,
      std::span<const Check> checks, std::span<CalcDamageLines> lines,
      Trial& trial);
  // The base, then each variant in scratch: 0 for the base, 1 + the index
  // of the first variant that matches, nullopt for none. trial starts the
  // calls and ends with the kept one's
  [[nodiscard]] static std::optional<size_t> MatchAny(
      const AttackReplayInput& input, AttackReplayInput* scratch,
      std::span<const CalcDamageRandoms> blocks, std::span<const Check> checks,
      std::span<CalcDamageLines> lines, Trial& trial, uint32_t& ruled_out);
  [[nodiscard]] Trial StartTrial() const {
    return Trial{.branch_state = branch_state_,
                 .next_attack_critical = next_attack_critical_};
  }
  void DrawBlock(CalcDamageRandoms& randoms);
  [[nodiscard]] const Rand32& HistoryAt(size_t age) const;
  void Search(const AttackDraws& draws, const AttackReplayInput& input,
              AttackReplayInput* scratch, std::span<const Check> checks);
  // After the base matched, tries every check_on_match variant on its
  // randoms and marks the ones whose lines differ
  void CheckVariantsOnMatch(const AttackReplayInput& input,
                            AttackReplayInput& scratch,
                            std::span<const CalcDamageRandoms> blocks,
                            std::span<const Check> checks,
                            AttackReplay& replay) const;
  // Logs every target whose lines differ at the drawn position
  void LogMismatches(const AttackDraws& draws, const AttackReplayInput& input,
                     std::span<const Check> checks, AttackReplay& replay) const;
  void LogNotReplayed(const AttackReplayInput& input,
                      const ReplayTarget& target, CalcDamageSupport support,
                      std::chrono::steady_clock::time_point now);

  // A history slot for every block a search may look behind, plus one packet
  static constexpr size_t kHistory =
      constants::kDamageReplayBehindBlocks + kMaxAttackTargets;

  CalcDamage calc_damage_;
  bool seeded_ = false;
  uint64_t block_ = 0;
  // The start of every recent block, oldest first from history_next_
  std::array<Rand32, kHistory> history_{};
  size_t history_size_ = 0;
  size_t history_next_ = 0;
  std::array<Rand32, constants::kMaxDamageReplayCandidates> candidates_{};
  std::array<uint64_t, constants::kMaxDamageReplayCandidates>
      candidate_blocks_{};
  std::array<int32_t, constants::kMaxDamageReplayCandidates>
      candidate_offsets_{};
  size_t candidate_count_ = 0;
  int32_t unmatched_attacks_ = 0;
  int32_t confirmations_needed_ = 0;
  std::chrono::steady_clock::time_point last_search_;
  AttackReplay last_replay_;
  DamageReplayStats stats_;
  DamageBranchState branch_state_;
  bool next_attack_critical_ = false;
  ReplayLogLimit support_log_;
};

enum class HitReplayVerdict : uint8_t {
  // Not a mob hit the port computes, so the hit has no bound
  kNotReplayed,
  // The client took the formula's damage, or both sides missed
  kMatched,
  // Less than every SetDamaged outcome: a cut the server does not port
  kReduced,
  // More than the formula's at every +0x104 position the search tried
  kMismatched,
  // No CalcDamage +0x40 position in the search window drew the sent rand
  kLost,
};
[[nodiscard]] std::string_view HitReplayVerdictName(HitReplayVerdict verdict);

// What P/MDamageForMvP read for one CP 111, built from the live user
struct MobHitInput {
  uint32_t character_id = 0;
  std::string_view character_name;
  const HitRequest* hit = nullptr;
  // nullptr for a hit by no mob or by a template Mob.wz lacks
  const wz::MobTemplate* mob_template = nullptr;
  MobHitUser user;
  // The live mob's MobStat, or its template's when the mob is gone
  MobHitMob mob;
  // What CUserLocal::SetDamaged 0x150A9F0 reads after the MvP call
  SetDamagedUser set_damaged;
  SetDamagedMob set_damaged_mob;
  // What SetTrueDamaged reads for an IsFixDamRAttack attack
  FixDamRHit fix_dam_r;
  // The share count before fix_dam_r's, still in the client on a lagged hit
  int32_t fix_dam_r_previous_share_count = 0;
};

// The MobHitInput of a live user for one CP 111. skills must outlive it
[[nodiscard]] MobHitInput MakeMobHitInput(
    uint32_t character_id, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const skill::SkillValues* skill_values,
    int32_t star_force_class, const HitRequest& hit);
// The MobStat values a hit reads of a mob with no status
[[nodiscard]] MobHitMob MakeMobHitMob(const wz::MobTemplate& mob,
                                      bool forced = false);
// The MobStat values a hit reads, the statuses taken from the live mob
[[nodiscard]] MobHitMob MakeMobHitMob(const mob::Mob& mob);
// The MobStat counter members GetCounterDamage reads of a live mob
[[nodiscard]] CounterMob MakeCounterMob(const mob::Mob& mob,
                                        mob::MobStatClock::time_point now);

// What the replay made of one CP 111
struct HitReplay {
  HitReplayVerdict verdict = HitReplayVerdict::kNotReplayed;
  // The highest CP 111 damage SetDamaged allows, 0 for a miss
  int32_t expected = 0;
  // Why the SetDamaged steps were not computed, kExact when they were
  SetDamagedSupport set_damaged_support = SetDamagedSupport::kExact;
  // The HP Meso Guard keeps off the user (GetMesoGuardReduce)
  int32_t meso_guard_reduce = 0;
  // The HP, MP and mesos the hit takes, from the matched outcome's v214
  std::optional<MobHitLoss> loss;
  bool missed = false;
  bool deadly = false;
  // SetDamagedResult::guard of the outcome that matched the hit
  bool guard = false;
  // The add evasion roll, nullopt when the replay drew no hit randoms
  std::optional<bool> add_evasion_rolled;
  // +0x40 randoms skipped before the hit's rand
  size_t skipped_hit_randoms = 0;
  // +0x104 randoms the search skipped to match
  int32_t resync_randoms = 0;

  // The most LP 538 may show: the sent damage, capped only on a mismatch
  [[nodiscard]] int32_t RelayDamage(int32_t sent) const;
};

// CP 111 hits by verdict since the seed
struct HitReplayStats {
  uint64_t not_replayed = 0;
  uint64_t matched = 0;
  uint64_t reduced = 0;
  uint64_t mismatched = 0;
  uint64_t lost = 0;
  // Hits whose rand came after skipped +0x40 randoms
  uint64_t hit_skips = 0;
  uint64_t resyncs = 0;
};

// One user's CalcDamage +0x40 and +0x104 streams, aligned on CP 111's rand
class MobHitReplay {
 public:
  // CalcDamage::SetSeed 0xD080B0 seeds both with the +0 seeds
  void Seed(const std::array<uint32_t, 3>& seeds);
  [[nodiscard]] bool seeded() const { return seeded_; }
  [[nodiscard]] const MobHitRand& rand() const { return rand_; }
  [[nodiscard]] const HitReplay& last_replay() const { return last_replay_; }
  [[nodiscard]] const HitReplayStats& stats() const { return stats_; }

  // Every CP 111 drew 8 from +0x40, and a mob's hit that landed one from +0x104
  [[nodiscard]] HitReplay Resolve(const MobHitInput& input,
                                  std::chrono::steady_clock::time_point now);
  // CSummoned::SetDamaged 0xD50560: MvP on the owner's stats for CP 504
  [[nodiscard]] HitReplay ReplaySummonedHit(const MobHitInput& input);

 private:
  [[nodiscard]] HitReplay Replay(const MobHitInput& input,
                                 std::chrono::steady_clock::time_point now);
  void LogMismatch(const MobHitInput& input, const HitReplay& replay) const;

  MobHitRand rand_;
  bool seeded_ = false;
  // Out of step, the +0x40 search runs at most once a search interval
  std::chrono::steady_clock::time_point last_search_;
  HitReplay last_replay_;
  HitReplayStats stats_;
};

}  // namespace lonems::game::combat

#define LONEMS_REPLAY_VARIANTS_IMPL(id, counter)                        \
  static void LONEMS_SKILL_EVENT_CONCAT(LoneMSReplayVariants, counter)( \
      const ::lonems::user::User& user,                                 \
      ::lonems::game::combat::AttackReplayInput& input);                \
  [[maybe_unused]] static const bool LONEMS_SKILL_EVENT_CONCAT(         \
      kLoneMSReplayVariants, counter) = [] {                            \
    ::lonems::game::combat::RegisterReplayVariants(                     \
        ::lonems::game::skill::SkillIdValue(id),                        \
        &LONEMS_SKILL_EVENT_CONCAT(LoneMSReplayVariants, counter));     \
    return true;                                                        \
  }();                                                                  \
  static void LONEMS_SKILL_EVENT_CONCAT(LoneMSReplayVariants, counter)( \
      const ::lonems::user::User& user,                                 \
      ::lonems::game::combat::AttackReplayInput& input)
#define LONEMS_REPLAY_VARIANTS(id) LONEMS_REPLAY_VARIANTS_IMPL(id, __COUNTER__)

#endif  // LONEMS_GAME_COMBAT_DAMAGE_REPLAY_H_
