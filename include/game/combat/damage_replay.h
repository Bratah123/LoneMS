#ifndef LONEMS_GAME_COMBAT_DAMAGE_REPLAY_H_
#define LONEMS_GAME_COMBAT_DAMAGE_REPLAY_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/combat/calc_damage.h"
#include "game/combat/combat.h"
#include "game/constants/combat_constants.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "wz/skill_info.h"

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

// A listed target the field found alive, in reach and of its template
struct ReplayTarget {
  // Its place in the packet, which picks its block of randoms
  size_t index = 0;
  CalcDamageMob mob;
};

// What P/MDamageForPvM read for one attack, built from the live character
struct AttackReplayInput {
  uint32_t character_id = 0;
  const AttackRequest* request = nullptr;
  const CalcDamageSkillSource* skills = nullptr;
  // IsMDamageAttack: the sender calls MDamageForPvM
  bool magic = false;
  CalcDamageUser user;
  CalcDamageSkill skill;
  CalcDamageAttack attack;
};

// The CalcDamageUser of a live character for one skill and weapon type
[[nodiscard]] CalcDamageUser MakeCalcDamageUser(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::PassiveSkillData& psd,
    const stat::TemporaryStats& temporary, int32_t skill_id,
    int32_t weapon_type);
// The CalcDamageAttack of one attack packet
[[nodiscard]] CalcDamageAttack MakeCalcDamageAttack(
    const character::CharacterData& character,
    const CalcDamageSkillSource& skills, const AttackRequest& request,
    int32_t field_type);
// Every input of one attack, the user and attack parts included
[[nodiscard]] AttackReplayInput MakeAttackReplayInput(
    uint32_t character_id, const character::CharacterData& character,
    const stat::BasicStat& basic, const stat::SecondaryStat& secondary,
    const stat::PassiveSkillData& psd, const stat::TemporaryStats& temporary,
    const CalcDamageSkillSource& skills, const AttackRequest& request,
    const wz::SkillEntry* skill, int32_t field_type);

// Why one target of an attack has no exact lines, kExact when it has
[[nodiscard]] CalcDamageSupport GetReplaySupport(const AttackReplayInput& input,
                                                 const CalcDamageMob& mob);
// The lines P/MDamageForPvM (or the skill's damage branch) computes
void ReplayTargetLines(const AttackReplayInput& input,
                       const CalcDamageRandoms& randoms,
                       const CalcDamageMob& mob, CalcDamageLines& out);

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

// What the replay made of one attack, by packet target
struct AttackReplay {
  ReplayVerdict verdict = ReplayVerdict::kNotReplayed;
  std::array<bool, kMaxAttackTargets> matched{};
  std::array<std::array<bool, kMaxAttackHits>, kMaxAttackTargets> critical{};
  // The resync search moved the stream by this many blocks
  int32_t resync_blocks = 0;

  // The client's lines of this target are the formula's, criticals known
  [[nodiscard]] bool exact(const size_t index) const {
    return verdict == ReplayVerdict::kMatched && index < matched.size() &&
           matched[index];
  }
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

  // A block per listed target, since the client drew before it sent them
  [[nodiscard]] AttackDraws Draw(const AttackRequest& request);
  // Keeps the position whose lines match the client's, else searches one
  [[nodiscard]] AttackReplay Resolve(const AttackDraws& draws,
                                     const AttackReplayInput& input,
                                     std::span<const ReplayTarget> targets,
                                     std::chrono::steady_clock::time_point now);

 private:
  struct Check {
    size_t index = 0;
    const CalcDamageMob* mob = nullptr;
  };
  // The first check whose lines differ, nullopt when all match
  [[nodiscard]] static std::optional<size_t> Match(
      const AttackReplayInput& input, std::span<const CalcDamageRandoms> blocks,
      std::span<const Check> checks, std::span<CalcDamageLines> lines);
  void DrawBlock(CalcDamageRandoms& randoms);
  [[nodiscard]] const Rand32& HistoryAt(size_t age) const;
  void Search(const AttackDraws& draws, const AttackReplayInput& input,
              std::span<const Check> checks);
  void LogMismatch(const AttackDraws& draws, const AttackReplayInput& input,
                   const Check& check, const CalcDamageLines& lines,
                   std::chrono::steady_clock::time_point now);
  // One replay log line per interval. The skipped ones are counted
  [[nodiscard]] bool TakeLog(std::chrono::steady_clock::time_point now,
                             uint32_t& suppressed);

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
  std::chrono::steady_clock::time_point last_log_;
  uint32_t suppressed_logs_ = 0;
};

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_DAMAGE_REPLAY_H_
