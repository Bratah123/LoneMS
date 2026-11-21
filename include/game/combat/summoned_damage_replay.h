#ifndef LONEMS_GAME_COMBAT_SUMMONED_DAMAGE_REPLAY_H_
#define LONEMS_GAME_COMBAT_SUMMONED_DAMAGE_REPLAY_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_summon.h"
#include "game/combat/damage_replay.h"
#include "game/constants/skill/combat_constants.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"

namespace lonems::game::combat {

// A nibble each in CP 503's counts byte
inline constexpr size_t kMaxSummonedReplayBlocks =
    summoned::kMaxSummonedAttackTargets * summoned::kMaxSummonedAttackHits;

// The randoms one CP 503 drew from CalcDamage +0xA0, a block per target line
struct SummonedAttackDraws {
  std::array<CalcDamageRandoms, kMaxSummonedReplayBlocks> randoms{};
  size_t count = 0;
  // Blocks per target, the packet's hit count
  size_t lines = 0;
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

// TryDoingAttack 0xD55C80 draws +0xA0, except for a direct line or a jaguar
[[nodiscard]] bool DrawsSummonedCalcDamage(int32_t skill_id,
                                           summoned::AssistType assist_type);
// The jaguar's PD 0xD5E630 / 0xD58C50 and the death's MD 0xD5B932 draw +0
[[nodiscard]] bool DrawsOwnerCalcDamage(int32_t summoned_skill_id);
// A resolved CP 503 as the attack of that type the owner's DamageReplay reads
[[nodiscard]] AttackRequest MakeOwnerStreamAttackRequest(
    const summoned::SummonedAttackRequest& request, uint8_t skill_level,
    AttackType type);

// What P/MDamageForSvM read for one CP 503, built from the live owner
struct SummonedReplayInput {
  uint32_t character_id = 0;
  std::string_view character_name;
  const summoned::SummonedAttackRequest* request = nullptr;
  // CSummoned +0x100, whose SKILLENTRY the SvM functions get
  int32_t summoned_skill_id = 0;
  // SummonedAttackInfo +24 of attack 0: the attack calls MDamageForSvM
  bool magic = false;
  CalcDamageUser user;
  CalcDamageSkill skill;
  CalcDamageAttack attack;
  MDamageInput magic_input;
  SummonedDamageInput summoned;
  // The line of a summon that calls no CalcDamage function
  std::optional<int32_t> direct_line;
  // The owner's BasicStat, for the set OptionToMob table (+204)
  const stat::BasicStat* basic = nullptr;
  // CharacterData +3527 CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 reads
  const stat::EquipUpgradeCounts* equip_upgrade = nullptr;
  // TryDoingAttack calls 0x95C9F0 at 0xD580C2, the Tesla sender 0xD5D830 not
  bool upgrades_first_line = true;
  // HandleCtrlKeyDown 0x1505FE7: each key tap adds x to CUserLocal+0xBC1C
  int32_t charge_step = 0;
  // The highest CUserLocal+0xBC1C percent tried, 0 when there is no charge
  int32_t max_charge = 0;
  // Why no target of this attack is replayed, kExact when they may be
  CalcDamageSupport support = CalcDamageSupport::kExact;
  // The mob the owner's GuidedBullet marked before, tried after a mismatch
  int32_t guided_bullet_before = kGuidedBulletAsLive;
};

// Every input of one CP 503 of summoned, as its owner's client computes it
[[nodiscard]] SummonedReplayInput MakeSummonedReplayInput(
    const ReplaySession& session, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const summoned::Summoned& summoned,
    const summoned::SummonedAttackRequest& request);

// Why one target of a CP 503 has no exact lines, kExact when it has
[[nodiscard]] CalcDamageSupport GetSummonedReplaySupport(
    const SummonedReplayInput& input, const ReplayTarget& target);
// The lines TryDoingAttack gives one packet target, from its blocks
void ReplaySummonedTargetLines(
    const SummonedReplayInput& input, std::span<const CalcDamageRandoms> blocks,
    const ReplayTarget& target, std::span<int32_t> out,
    int32_t guided_bullet_before = kGuidedBulletAsLive);
// The most each unmatched line of target deals: the bound or a forced line
void GetSummonedFallbackLineBounds(const SummonedReplayInput& input,
                                   const ReplayTarget& target,
                                   int64_t max_damage,
                                   std::span<int64_t> bounds);

// What the replay made of one CP 503, by packet target
struct SummonedAttackReplay {
  ReplayVerdict verdict = ReplayVerdict::kNotReplayed;
  // Why the first target the replay left out was left out, kExact for none
  CalcDamageSupport skipped = CalcDamageSupport::kExact;
  std::array<bool, summoned::kMaxSummonedAttackTargets> matched{};
  // The resync search moved the stream by this many blocks
  int32_t resync_blocks = 0;
  // Set for kMismatched, with the count of targets whose lines differ
  std::optional<DamageMismatch> first_mismatch;
  size_t mismatched_targets = 0;

  // The client's lines of this target are the formula's
  [[nodiscard]] bool exact(const size_t index) const {
    return verdict == ReplayVerdict::kMatched && index < matched.size() &&
           matched[index];
  }
};

// One user's CalcDamage +0xA0 stream, which only summon attacks draw
class SummonedDamageReplay {
 public:
  // CalcDamage::SetSeed 0xD080B0 seeds +0xA0 with the +0 seeds
  void Seed(const std::array<uint32_t, 3>& seeds);
  [[nodiscard]] bool seeded() const { return seeded_; }
  [[nodiscard]] const CalcDamage& calc_damage() const { return calc_damage_; }
  [[nodiscard]] uint64_t block() const { return block_; }
  [[nodiscard]] size_t candidate_count() const { return candidate_count_; }
  [[nodiscard]] const SummonedAttackReplay& last_replay() const {
    return last_replay_;
  }
  [[nodiscard]] const DamageReplayStats& stats() const { return stats_; }

  // The client drew a block per target line before it sent CP 503
  void Draw(const summoned::SummonedAttackRequest& request, bool draws_calc,
            SummonedAttackDraws& out);
  // Keeps the position whose lines match the client's, else searches one
  [[nodiscard]] SummonedAttackReplay Resolve(
      const SummonedAttackDraws& draws, const SummonedReplayInput& input,
      std::span<const ReplayTarget> targets,
      std::chrono::steady_clock::time_point now);

 private:
  [[nodiscard]] SummonedAttackReplay Replay(
      const SummonedAttackDraws& draws, const SummonedReplayInput& input,
      std::span<const ReplayTarget> targets,
      std::chrono::steady_clock::time_point now);
  // True when every checked target's lines are the client's on these blocks
  [[nodiscard]] static bool Match(const SummonedReplayInput& input,
                                  std::span<const CalcDamageRandoms> blocks,
                                  size_t lines,
                                  std::span<const ReplayTarget* const> checks);
  // Match at the input's own rate, with no charge tried
  [[nodiscard]] static bool MatchSummonedLines(
      const SummonedReplayInput& input,
      std::span<const CalcDamageRandoms> blocks, size_t lines,
      std::span<const ReplayTarget* const> checks);
  void DrawBlock(CalcDamageRandoms& randoms);
  [[nodiscard]] const Rand32& HistoryAt(size_t age) const;
  void Search(const SummonedAttackDraws& draws,
              const SummonedReplayInput& input,
              std::span<const ReplayTarget* const> checks);
  void LogMismatches(const SummonedAttackDraws& draws,
                     const SummonedReplayInput& input,
                     std::span<const ReplayTarget* const> checks,
                     SummonedAttackReplay& replay) const;
  void LogNotReplayed(const SummonedReplayInput& input,
                      const ReplayTarget& target, CalcDamageSupport support,
                      std::chrono::steady_clock::time_point now);

  // A history slot for every block a search may look behind, plus one packet
  static constexpr size_t kHistory =
      constants::kDamageReplayBehindBlocks + kMaxSummonedReplayBlocks;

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
  SummonedAttackReplay last_replay_;
  DamageReplayStats stats_;
  ReplayLogLimit support_log_;
};

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_SUMMONED_DAMAGE_REPLAY_H_
