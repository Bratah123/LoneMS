#ifndef LONEMS_GAME_STAT_TEMPORARY_STAT_H_
#define LONEMS_GAME_STAT_TEMPORARY_STAT_H_

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "game/constants/skill/skill_constants.h"
#include "game/stat/character_temporary_stat.h"
#include "net/packet.h"

namespace lonems::game::stat {

using TemporaryStatClock = std::chrono::steady_clock;

// The most values a stat's own block reads after n, r and t (ElementalCharge)
inline constexpr size_t kTemporaryStatExtraCount = 4;

// TemporaryStatEntry::start before Set fills it
inline constexpr TemporaryStatClock::time_point kUnsetTemporaryStatStart{};

// One temporary stat block of SecondaryStat: n value, r reason, t duration
struct TemporaryStatEntry {
  CharacterTemporaryStat stat = CharacterTemporaryStat{};
  int32_t value = 0;
  int32_t reason = 0;
  int32_t duration_ms = 0;
  TemporaryStatClock::time_point expire;
  // When it was set, the two-state tLastUpdated. Set fills an empty one
  TemporaryStatClock::time_point start = kUnsetTemporaryStatStart;
  // The values the stat's block reads after n, r and t, in the client's order
  std::array<int32_t, kTemporaryStatExtraCount> extra{};
  // IndieTempStatElem nKey: a new key makes the client restart the timer
  uint32_t indie_key = 0;
  // UserSkills::ApplyPartySkill leaves it on the caster
  bool caster_only = false;
};

// TemporaryStat_GuidedBullet 0xD09060: KMST m_dwMobID, the marked mob object
inline constexpr size_t kGuidedBulletMobExtra = 0;
// TemporaryStat_GuidedBullet 0xD09060: KMST m_dwUserID, who marked it
inline constexpr size_t kGuidedBulletUserExtra = 1;
// DecodeForLocal 0x469257 u8 -> SS+0x5E8 mElementalCharge, the charge icon
inline constexpr size_t kElementalChargeCountExtra = 0;
// DecodeForLocal 0x46926D u16 -> SS+0x5F4 wElementalCharge, GetPAD 0xD0C6F7
inline constexpr size_t kElementalChargePadExtra = 1;
// DecodeForLocal 0x469283 u8 -> SS+0x600 uElementalCharge, the ASR
inline constexpr size_t kElementalChargeAsrExtra = 2;
// DecodeForLocal 0x469299 u8 -> SS+0x60C zElementalCharge, SetDamaged cut
inline constexpr size_t kElementalChargeHitCutExtra = 3;
// SecondaryStat::_ZtlSecureGet_bKnightsAura_ 0x1488110 -> SS+0x26C4, caster
inline constexpr size_t kKnightsAuraModeExtra = 0;
// DecodeForLocal 0x4696F8 setter 0x437230 -> SS+0x2CD0, KMST bPoseType
inline constexpr size_t kPoseTypeExtra = 0;
// DecodeForLocal 0x468EDD u32 -> SS+11712 xSoulMP, the gauge window's max
inline constexpr size_t kSoulMpMaxExtra = 0;
// DecodeForLocal 0x468F26 u32 -> SS+11760 xFullSoulMP, the effect's delay
inline constexpr size_t kFullSoulMpDelayExtra = 0;
// DecodeForLocal 0x4699A4 u32 -> xDotHealHPPerSecond, the heal's units left
inline constexpr size_t kDotHealUnitsExtra = 0;
// EnergyCharged extra 0, never encoded: 1 while the gauge is full or draining
inline constexpr size_t kEnergyChargedFullExtra = 0;
// usExpireTerm unit: IsExpiredAt 0xD06D60 compares 1000 * term in ms
inline constexpr int32_t kTwoStateTermUnitMs = 1000;

// DecodeForLocal 0x469110 reads 22 u32 into SS+0x1514, KMST aDiceInfo
inline constexpr size_t kDiceInfoCount = 22;

// aDiceInfo slots, named by the PSD member 0x152CDC5 adds each one to
enum class DiceInfoSlot : uint8_t {
  kMhpR,
  kMmpR,
  kCr,
  kCdMin,
  // UpdatePassiveSkillData skips it
  kUnknown4,
  kEvaR,
  kAr,
  kEr,
  kPddR,
  kMddR,
  kPdR,
  kMdR,
  kDipR,
  kPDamR,
  kMDamR,
  kPadR,
  kMadR,
  kExpR,
  // Pushed to the IMPr list
  kImpR,
  kAsrR,
  kTerR,
  kMesoR,
};

// SecondaryStat aDiceInfo (+0x1514): what the rolled dice face grants
struct DiceInfo {
  std::array<int32_t, kDiceInfoCount> values{};

  [[nodiscard]] int32_t Get(DiceInfoSlot slot) const {
    return values[static_cast<size_t>(std::to_underlying(slot))];
  }
  void Set(DiceInfoSlot slot, int32_t value) {
    values[static_cast<size_t>(std::to_underlying(slot))] = value;
  }
  // DecodeForLocal 0x469110: the 22 u32 in slot order
  void Encode(net::OutPacket& packet) const;

  friend bool operator==(const DiceInfo&, const DiceInfo&) = default;
};

// SecondaryStat::StopForceAtom (+0x25C4), Kaiser's blade state
struct StopForceAtom {
  int32_t idx = 0;
  int32_t count = 0;
  int32_t weapon_id = 0;
  std::array<int32_t, constants::kMaxStopForceAtomAngles> angle_info{};
  size_t angle_count = 0;

  [[nodiscard]] std::span<const int32_t> angles() const {
    return std::span(angle_info)
        .first(std::min(angle_count, angle_info.size()));
  }
  // Refuses more angles than the struct keeps
  bool SetAngles(std::span<const int32_t> angles);
  // StopForceAtom::Decode 0xD2E730: idx, count, weapon, u32 n, n angles
  void Encode(net::OutPacket& packet) const;

  friend bool operator==(const StopForceAtom& left,
                         const StopForceAtom& right) {
    return left.idx == right.idx && left.count == right.count &&
           left.weapon_id == right.weapon_id &&
           std::ranges::equal(left.angles(), right.angles());
  }
};

// DecodeForLocal 0x469343 calls LarknessInfo::Decode 0x435FF0 twice
inline constexpr size_t kLarknessInfoCount = 2;

// SecondaryStat::LarknessInfo, one entry of qLarknessInfo (+0x2580)
struct LarknessInfo {
  int32_t reason = 0;
  int32_t time = 0;

  friend bool operator==(const LarknessInfo&, const LarknessInfo&) = default;
};

// SecondaryStat +0x207C .. +0x20AC and qLarknessInfo, kept past a reset
struct LarknessState {
  // No client code reads the queue. An entry with r 0 is not queued
  std::array<LarknessInfo, kLarknessInfoCount> info{};
  // +0x207C KMST dgLarkness, the dark gauge CUILarkness draws
  int32_t dark_gauge = 0;
  // +0x2088 KMST lgLarkness, the light gauge
  int32_t light_gauge = 0;
  // +0x20A0, IsLarknessStackSkillUsable 0x16CE6A0: > 0 allows Eclipse 20040217
  int32_t dark_stack = 0;
  // +0x20AC, IsLarknessStackSkillUsable 0x16CE6A0: > 0 allows Sunfire 20040216
  int32_t light_stack = 0;
  // +0x2094, which no client code reads
  int32_t unknown_2094 = 0;

  // LP 649 CWvsContext::SetLarknessGauge 0x16D19A0: gauges, stacks, +0x2094
  void EncodeStack(net::OutPacket& packet) const;
  // DecodeForLocal 0x469343: both LarknessInfo, then the EncodeStack order
  void Encode(net::OutPacket& packet) const;

  friend bool operator==(const LarknessState&, const LarknessState&) = default;
};

// SecondaryStat +0x2604 setMobZoneState: zone mob object ids the user is in
class MobZoneStateSet {
 public:
  [[nodiscard]] bool Contains(uint32_t mob_id) const;
  // Refuses an id the client's list would end at and a full set
  bool Insert(uint32_t mob_id);
  bool Erase(uint32_t mob_id);
  void Clear() { count_ = 0; }
  [[nodiscard]] bool empty() const { return count_ == 0; }
  [[nodiscard]] std::span<const uint32_t> ids() const {
    return std::span(ids_).first(count_);
  }
  // DecodeForLocal 0x4694FA: each id, then the u32 0 that ends the list
  void Encode(net::OutPacket& packet) const;

 private:
  std::array<uint32_t, constants::kMaxMobZoneStateMobs> ids_{};
  size_t count_ = 0;
};

// The parts of SecondaryStat::DecodeForLocal 0x446BB0, in order
enum class LocalPart : uint8_t {
  kBlocks,
  kAfterBuffedForSpec,
  kAfterDefense,
  // The two-state slots after the viper charge (0x469B55)
  kTwoState,
  kIndieTempStat,
  kAfterIndieTempStat,
};

// The parts of SecondaryStat::DecodeForRemote 0x439350, in order
enum class RemotePart : uint8_t {
  kValues,
  kAfterDefense,
  kTwoState,
  kAfterTwoState,
};

// The extras SecondaryStat's reset 0xD12FB0 leaves before LP 45 sets them
[[nodiscard]] std::array<int32_t, kTemporaryStatExtraCount>
GetResetTemporaryStatExtra(CharacterTemporaryStat stat);
// A stat whose DecodeForLocal 0x446BB0 block the server writes in full
[[nodiscard]] bool IsSupportedTemporaryStat(CharacterTemporaryStat stat);
// SecondaryStat::DecodeIndieTempStat 0xD224F0: a list of entries per stat
[[nodiscard]] bool IsIndieTempStat(CharacterTemporaryStat stat);
// SecondaryStat::IsMovementAffectingStat 0xD07AB0: a changed point byte follows
[[nodiscard]] bool HasMovingAffectingStat(
    const CharacterTemporaryStatFlag& flag);
// IsCalcDamageStat 0xD08A20: LP 45 / 46 with one of them trigger CP 255
[[nodiscard]] bool IsCalcDamageStat(const CharacterTemporaryStatFlag& flag);
// The stats SecondaryStat::DecodeForRemote 0x439350 reads
[[nodiscard]] CharacterTemporaryStatFlag RemoteTemporaryStatFlag(
    const CharacterTemporaryStatFlag& flag);
// One of the seven TwoStateTemporaryStat slots (get_CTS_from_TSIndex 0x414DB0)
[[nodiscard]] bool IsTwoStateTemporaryStat(CharacterTemporaryStat stat);
// SoulMP and FullSoulMP follow the Soul Weapon, never their soul skill reason
[[nodiscard]] constexpr bool IsSoulGaugeTemporaryStat(
    const CharacterTemporaryStat stat) {
  return stat == CharacterTemporaryStat::kSoulMP ||
         stat == CharacterTemporaryStat::kFullSoulMP;
}
// The last bytes OnTemporaryStatReset 0x16D3660 and the remote reset read
void EncodeTemporaryStatResetTrailer(net::OutPacket& packet,
                                     const CharacterTemporaryStatFlag& flag);

// A two-state stat set now. A duration of 0 never expires (NoExpire slots)
[[nodiscard]] TemporaryStatEntry MakeTwoStateTemporaryStat(
    CharacterTemporaryStat stat, int32_t value, int32_t reason,
    int32_t duration_ms, TemporaryStatClock::time_point now);
// GuidedBullet on a mob object, marked by character_id
[[nodiscard]] TemporaryStatEntry MakeGuidedBullet(
    int32_t reason, uint32_t mob_id, uint32_t character_id,
    TemporaryStatClock::time_point now);

// SecondaryStat::ClearSecondaryStat 0xD12FB0 a2 from CWvsContext::OnRevive
enum class ClearSecondaryStatMode : int32_t {
  kRevive = 1,
  // CWvsContext+28672 holds the LP 648 buff protector item
  kBuffProtectorRevive = 3,
};

// IsBeneficialSecondaryStat 0xC7C890: cancelable, or no item noCancelMouse
[[nodiscard]] bool IsBeneficialSecondaryStat(int32_t reason);
// is_buff_protector_except_reason 0xC78480: a buff no protector keeps
[[nodiscard]] bool IsBuffProtectorExceptReason(int32_t reason);
// ClearExcept 0xD02830: false keeps the reason through a mode 1 or 3 clear
[[nodiscard]] bool ClearExcept(ClearSecondaryStatMode mode, int32_t reason);
// Whether ClearSecondaryStat 0xD12FB0 clears the entry in field_type
[[nodiscard]] bool IsClearedBySecondaryStatClear(
    const TemporaryStatEntry& entry, ClearSecondaryStatMode mode,
    int32_t field_type);

// A percent added to the duration of one reason's entries as they are set
struct DurationRate {
  int32_t reason = 0;
  int32_t percent = 0;
};

// An entry a reset erased, and when
struct EndedTemporaryStat {
  TemporaryStatEntry entry;
  TemporaryStatClock::time_point ended;
};

// An entry of a watched stat as it was before a Set or a reset
struct TemporaryStatBefore {
  TemporaryStatEntry entry;
  // False when the change added the entry and none was held before
  bool existed = false;
};

// The watched entries Set and the resets changed since the last take
struct TemporaryStatChanges {
  std::array<TemporaryStatBefore, constants::kMaxTemporaryStatBefore> entries{};
  size_t count = 0;
  // More entries changed than it holds, so the earlier state is unknown
  bool overflow = false;

  [[nodiscard]] std::span<const TemporaryStatBefore> list() const {
    return std::span(entries).first(count);
  }
  [[nodiscard]] const TemporaryStatBefore* Find(
      CharacterTemporaryStat stat) const;
  // The stats it holds an earlier entry of
  [[nodiscard]] CharacterTemporaryStatFlag flag() const;
};

// The stats in flag whose changes are recorded: the damage replay's inputs
[[nodiscard]] CharacterTemporaryStatFlag WatchedTemporaryStatFlag(
    const CharacterTemporaryStatFlag& flag);

// The temporary stats of one character, set by buffs
class TemporaryStats {
 public:
  // Replaces each stat, an indie stat other than 45 by reason
  CharacterTemporaryStatFlag Set(std::span<const TemporaryStatEntry> entries,
                                 DurationRate rate = {});
  // Every stat of the reason but the Soul Weapon gauge
  [[nodiscard]] CharacterTemporaryStatFlag ResetByReason(int32_t reason);
  [[nodiscard]] CharacterTemporaryStatFlag ResetExpired(
      TemporaryStatClock::time_point now);
  [[nodiscard]] bool HasExpired(TemporaryStatClock::time_point now) const;
  [[nodiscard]] bool HasCheckedByTime(TemporaryStatClock::time_point now) const;
  // ResetExpired, and the stats CheckByTime 0x41FC80 already counts as ended
  [[nodiscard]] CharacterTemporaryStatFlag ResetCheckedByTime(
      TemporaryStatClock::time_point now);
  // Every entry of one stat
  [[nodiscard]] CharacterTemporaryStatFlag ResetStat(
      CharacterTemporaryStat stat);
  // CWvsContext::OnRevive 0x16CDC10: what the client's own clear erases
  CharacterTemporaryStatFlag ClearSecondaryStat(ClearSecondaryStatMode mode,
                                                int32_t field_type);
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
  // Whether a reset erased an entry at or after since
  [[nodiscard]] bool HasEndedSince(TemporaryStatClock::time_point since) const;
  // A copy that also holds the entries a reset erased at or after since and
  // no entry holds again
  [[nodiscard]] TemporaryStats WithEndedSince(
      TemporaryStatClock::time_point since) const;
  void CopyWithEndedSince(TemporaryStats& out,
                          TemporaryStatClock::time_point since) const;
  // The watched changes since the last call, which then start again
  [[nodiscard]] TemporaryStatChanges TakeChanges();
  // Puts every entry in changes back to its earlier state
  void Revert(const TemporaryStatChanges& changes);

  // The Larkness gauges and stacks, which a Larkness reset keeps (0x4427D7)
  [[nodiscard]] const LarknessState& larkness() const { return larkness_; }
  void SetLarknessState(const LarknessState& state) { larkness_ = state; }
  // Erasing the MobZoneState entry clears it, as Reset 0x44679D does
  [[nodiscard]] const MobZoneStateSet& mob_zone_state() const {
    return mob_zone_state_;
  }
  // Adds or removes one zone mob. Returns whether the set changed
  bool SetMobZoneStateMob(uint32_t mob_id, bool in);
  // Erasing the Dice entry clears it, as ClearSecondaryStat 0xD18052 does
  [[nodiscard]] const DiceInfo& dice_info() const { return dice_info_; }
  void SetDiceInfo(const DiceInfo& info) { dice_info_ = info; }
  // LP 551 writes it every time. Erasing StopForceAtomInfo clears it
  [[nodiscard]] const StopForceAtom& stop_force_atom() const {
    return stop_force_atom_;
  }
  void SetStopForceAtom(const StopForceAtom& atom) { stop_force_atom_ = atom; }
  // CalcBuffDefenseAttr 0x14884F0 letter (I, F, L, S). Erasing 104 clears it
  [[nodiscard]] uint8_t defense_att() const { return defense_att_; }
  void SetDefenseAtt(const uint8_t letter) { defense_att_ = letter; }
  // SS+0x315C nViperEnergyCharge: EnergyCharged r while the gauge is full
  [[nodiscard]] int32_t viper_energy_charge() const;

  // One part of SecondaryStat::DecodeForLocal 0x446BB0 for the stats in flag
  void EncodeForLocal(net::OutPacket& packet,
                      const CharacterTemporaryStatFlag& flag, LocalPart part,
                      TemporaryStatClock::time_point now) const;
  // One part of SecondaryStat::DecodeForRemote 0x439350
  void EncodeForRemote(net::OutPacket& packet,
                       const CharacterTemporaryStatFlag& flag,
                       RemotePart part) const;

 private:
  static constexpr uint8_t kAbsentIndex = 0xFF;
  static constexpr uint8_t kOverflowIndex = 0xFE;

  static consteval std::array<uint8_t, kCharacterTemporaryStatCount>
  MakeAbsentIndex() {
    std::array<uint8_t, kCharacterTemporaryStatCount> absent{};
    absent.fill(kAbsentIndex);
    return absent;
  }

  void IndexEntry(CharacterTemporaryStat stat, size_t index);
  void RebuildIndex();
  void IncludeExpiry(const TemporaryStatEntry& entry) const;
  void RecordChange(const TemporaryStatEntry& entry, bool existed);
  void UpdateExpiryDeadlines() const;
  CharacterTemporaryStatFlag Erase(auto predicate,
                                   TemporaryStatClock::time_point ended);
  [[nodiscard]] size_t CountEntries(CharacterTemporaryStat stat) const;
  void EncodeIndieTempStat(net::OutPacket& packet,
                           const CharacterTemporaryStatFlag& flag,
                           TemporaryStatClock::time_point now) const;
  // A layout::Field::kCustom step: the stat's struct tail
  void EncodeCustomBlock(net::OutPacket& packet,
                         CharacterTemporaryStat stat) const;
  // The TwoStateTemporaryStat DecodeForClient of each slot in flag
  void EncodeTwoState(net::OutPacket& packet,
                      const CharacterTemporaryStatFlag& flag,
                      TemporaryStatClock::time_point now) const;

  std::vector<TemporaryStatEntry> entries_;
  CharacterTemporaryStatFlag active_flag_;
  std::array<uint8_t, kCharacterTemporaryStatCount> index_ = MakeAbsentIndex();
  mutable TemporaryStatClock::time_point next_expire_ =
      TemporaryStatClock::time_point::max();
  mutable TemporaryStatClock::time_point next_checked_expire_ =
      TemporaryStatClock::time_point::max();
  mutable bool expiry_deadlines_dirty_ = false;
  uint32_t last_indie_key_ = 0;
  LarknessState larkness_;
  MobZoneStateSet mob_zone_state_;
  DiceInfo dice_info_;
  StopForceAtom stop_force_atom_;
  uint8_t defense_att_ = 0;
  // The entries resets erased last, the oldest overwritten first
  std::array<EndedTemporaryStat, constants::kRecentlyEndedTemporaryStats>
      ended_{};
  size_t ended_next_ = 0;
  size_t ended_count_ = 0;
  TemporaryStatChanges changes_;
};

}  // namespace lonems::game::stat

#endif  // LONEMS_GAME_STAT_TEMPORARY_STAT_H_
