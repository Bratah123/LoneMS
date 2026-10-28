#ifndef LONEMS_GAME_STAT_TEMPORARY_STAT_H_
#define LONEMS_GAME_STAT_TEMPORARY_STAT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "game/stat/character_temporary_stat.h"
#include "net/packet.h"

namespace lonems::game::stat {

using TemporaryStatClock = std::chrono::steady_clock;

// The most values a stat's own block reads after n, r and t (ElementalCharge)
inline constexpr size_t kTemporaryStatExtraCount = 4;

// One temporary stat block of SecondaryStat: n value, r reason, t duration
struct TemporaryStatEntry {
  CharacterTemporaryStat stat = CharacterTemporaryStat{};
  int32_t value = 0;
  int32_t reason = 0;
  int32_t duration_ms = 0;
  TemporaryStatClock::time_point expire;
  // The values the stat's block reads after n, r and t, in the client's order
  std::array<int32_t, kTemporaryStatExtraCount> extra{};
  // IndieTempStatElem nKey: a new key makes the client restart the timer
  uint32_t indie_key = 0;
};

// The parts of SecondaryStat::DecodeForLocal 0x446BB0, in order
enum class LocalPart : uint8_t {
  kBlocks,
  kAfterBuffedForSpec,
  kAfterDefense,
  kIndieTempStat,
  kAfterIndieTempStat,
};

// The parts of SecondaryStat::DecodeForRemote 0x439350, in order
enum class RemotePart : uint8_t {
  kValues,
  kAfterDefense,
  kAfterTwoState,
};

// A stat whose DecodeForLocal 0x446BB0 block the server writes in full
[[nodiscard]] bool IsSupportedTemporaryStat(CharacterTemporaryStat stat);
// SecondaryStat::DecodeIndieTempStat 0xD224F0: a list of entries per stat
[[nodiscard]] bool IsIndieTempStat(CharacterTemporaryStat stat);
// sub_D07AB0: stats after which the client reads a changed point byte
[[nodiscard]] bool HasMovingAffectingStat(
    const CharacterTemporaryStatFlag& flag);
// The stats SecondaryStat::DecodeForRemote 0x439350 reads
[[nodiscard]] CharacterTemporaryStatFlag RemoteTemporaryStatFlag(
    const CharacterTemporaryStatFlag& flag);

// The temporary stats of one character, set by buffs
class TemporaryStats {
 public:
  // Replaces each stat, an indie stat by reason. Returns the stats set
  CharacterTemporaryStatFlag Set(std::span<const TemporaryStatEntry> entries);
  [[nodiscard]] CharacterTemporaryStatFlag ResetByReason(int32_t reason);
  [[nodiscard]] CharacterTemporaryStatFlag ResetExpired(
      TemporaryStatClock::time_point now);
  // The entry of a stat, the first one of an indie stat
  [[nodiscard]] const TemporaryStatEntry* Get(
      CharacterTemporaryStat stat) const;
  [[nodiscard]] bool IsSet(CharacterTemporaryStat stat) const;
  // n, or the sum of an indie stat's entries (GetIndieTempStatSum 0xD094A0)
  [[nodiscard]] int32_t GetValue(CharacterTemporaryStat stat) const;
  [[nodiscard]] int32_t GetReason(CharacterTemporaryStat stat) const;
  [[nodiscard]] int32_t GetExtra(CharacterTemporaryStat stat,
                                 size_t index) const;
  [[nodiscard]] bool empty() const { return entries_.empty(); }
  [[nodiscard]] std::span<const TemporaryStatEntry> entries() const {
    return entries_;
  }
  [[nodiscard]] CharacterTemporaryStatFlag flag() const;

  // One part of SecondaryStat::DecodeForLocal 0x446BB0 for the stats in flag
  void EncodeForLocal(net::OutPacket& packet,
                      const CharacterTemporaryStatFlag& flag, LocalPart part,
                      TemporaryStatClock::time_point now) const;
  // One part of SecondaryStat::DecodeForRemote 0x439350
  void EncodeForRemote(net::OutPacket& packet,
                       const CharacterTemporaryStatFlag& flag,
                       RemotePart part) const;

 private:
  CharacterTemporaryStatFlag Erase(auto predicate);
  [[nodiscard]] size_t CountEntries(CharacterTemporaryStat stat) const;
  void EncodeIndieTempStat(net::OutPacket& packet,
                           const CharacterTemporaryStatFlag& flag,
                           TemporaryStatClock::time_point now) const;

  std::vector<TemporaryStatEntry> entries_;
  uint32_t last_indie_key_ = 0;
};

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_TEMPORARY_STAT_H_
