#ifndef LONEMS_GAME_MOB_ELITE_MOB_ELITE_MOB_H_
#define LONEMS_GAME_MOB_ELITE_MOB_ELITE_MOB_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <variant>

#include "game/constants/mob/elite_mob_constants.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "game/mob/mob.h"
#include "net/packet.h"
#include "util/rng.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

using EliteClock = std::chrono::steady_clock;

// The grade and skills an elite was rolled with
struct EliteRoll {
  int32_t grade = kNotElite;
  std::array<wz::MobSkillInfo, constants::kEliteMobSkillCount> skills{};
  size_t skill_count = 0;

  [[nodiscard]] std::span<const wz::MobSkillInfo> skill_list() const {
    return std::span(skills).first(skill_count);
  }
  // The ids CMob::Init 0xAE3090 reads, skills[0] first
  [[nodiscard]] std::array<int32_t, constants::kEliteMobSkillCount> skill_ids()
      const;
};

// Filters EliteMobSkill.img to the pairs the server can command. Once, at boot
void InitEliteMobTables();
// False when no grade has enough commandable skills
[[nodiscard]] bool EliteMobsEnabled();
// Grade nullopt rolls one. nullopt when that grade has too few skills
[[nodiscard]] std::optional<EliteRoll> RollElite(util::Rng& rng,
                                                 std::optional<int32_t> grade);
// The real max HP Mob::max_hp reads: finalmaxHP when set, else maxHP
[[nodiscard]] int64_t TemplateMaxHp(const wz::MobTemplate& mob_template);
// base with the grade's HP and EXP rates and the rolled skills appended
[[nodiscard]] std::shared_ptr<const wz::MobTemplate> MakeEliteMobTemplate(
    const wz::MobTemplate& base, const EliteRoll& roll);
// boss at the summoning elite's base level, its HP and EXP times the rates
[[nodiscard]] std::shared_ptr<const wz::MobTemplate> MakeEliteBossTemplate(
    const wz::MobTemplate& boss, const wz::MobTemplate& base);

// An elite a kill queued, spawned by the next field tick
struct PendingEliteSpawn {
  int32_t template_id = 0;
  MobSpawn spawn;
  EliteRoll roll;
};

// The boss the last elite kill queued, from that elite's base template
struct PendingEliteBoss {
  int32_t base_template_id = 0;
  MobSpawn spawn;
};

// No boss and no bonus stage: elites spawn and are tallied
struct EliteCalm {
  std::optional<PendingEliteBoss> pending_boss;
};
// Stage 2: the boss is up until its deadline
struct EliteBossFight {
  uint32_t boss_id = 0;
  EliteClock::time_point deadline;
};
// Stage 3: items fall from start to end
struct EliteBonusStage {
  EliteClock::time_point start;
  EliteClock::time_point end;
  EliteClock::time_point next_wave;
};
using EliteStagePhase =
    std::variant<EliteCalm, EliteBossFight, EliteBonusStage>;

// What an elite kill does to the tally
enum class EliteKillResult : uint8_t {
  // Outside calm: no tally and no notice
  kUncounted,
  kNotice,
  kNearNotice,
  kSummonBoss,
};

// CField m_nEliteState and the server's tally, one per Field
class FieldEliteState {
 public:
  [[nodiscard]] bool enabled() const { return enabled_; }
  void set_enabled(const bool enabled) { enabled_ = enabled; }
  // The stage LP 433 sends. Calm with an elite summoned since is stage 1
  [[nodiscard]] EliteStage stage() const;
  [[nodiscard]] const EliteStagePhase& phase() const { return phase_; }
  [[nodiscard]] EliteStagePhase& mutable_phase() { return phase_; }
  void set_phase(const EliteStagePhase& phase) { phase_ = phase; }
  [[nodiscard]] int32_t kills() const { return kills_; }
  void set_kills(int32_t kills);

  // Calm, past the cooldown, with room for one more of live
  [[nodiscard]] bool CanQueueElite(EliteClock::time_point now,
                                   size_t live_elites) const;
  // Starts the cooldown. False when the queue is full
  bool QueueElite(const PendingEliteSpawn& spawn, EliteClock::time_point now);
  [[nodiscard]] std::span<const PendingEliteSpawn> pending_elites() const {
    return std::span(pending_).first(pending_count_);
  }
  void ClearPendingElites() { pending_count_ = 0; }
  // Counts the kill. kSummonBoss resets the tally and queues the boss
  EliteKillResult OnEliteKilled(const PendingEliteBoss& boss);
  // Back to calm with no elite summoned (stage 0)
  void Reset();

 private:
  bool enabled_ = false;
  EliteStagePhase phase_;
  bool elite_summoned_ = false;
  int32_t kills_ = 0;
  EliteClock::time_point next_elite_ = EliteClock::time_point::min();
  std::array<PendingEliteSpawn, constants::kMaxPendingEliteSpawns> pending_{};
  size_t pending_count_ = 0;
};

// One channel's live elite bosses, which LP 317 shows on the world map
struct EliteBossNotice {
  int32_t field_id = 0;
  int32_t template_id = 0;
  EliteClock::time_point deadline;
};

// Server only. One per FieldManager, so per channel
class EliteBossBoard {
 public:
  using Broadcast = std::function<void(const net::OutPacket&)>;

  void set_broadcast(Broadcast broadcast) { broadcast_ = std::move(broadcast); }
  // LP 317 mode 0 to the channel. False and no notice when the board is full
  bool Add(int32_t field_id, int32_t template_id,
           EliteClock::time_point deadline, EliteClock::time_point now);
  // LP 317 mode 1 when announced. The client expires its icon by itself
  void Remove(int32_t field_id, bool announce);
  // LP 317 mode 0 for each live notice with the time it has left
  void ForEachLive(EliteClock::time_point now,
                   const std::function<void(const net::OutPacket&)>& send);
  [[nodiscard]] std::span<const EliteBossNotice> notices() const {
    return std::span(notices_).first(count_);
  }

 private:
  void Prune(EliteClock::time_point now);

  std::array<EliteBossNotice, constants::kMaxEliteBossNotices> notices_{};
  size_t count_ = 0;
  Broadcast broadcast_;
};

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_ELITE_MOB_ELITE_MOB_H_
