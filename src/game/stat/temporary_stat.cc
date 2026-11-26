#include "game/stat/temporary_stat.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/constants/skill/skill_constants.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat_layout.h"
#include "net/packet.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"

namespace lonems::game::stat {

namespace {

using Cts = CharacterTemporaryStat;
using layout::Field;
using layout::Step;
using layout::Width;

// DecodeForLocal 0x46952B: an id <= 0 as an int ends the MobZoneState list
constexpr uint32_t kMobZoneStateListEnd = 0;

// SecondaryStat ctor 0xD2F0F7 sizes the indie list array to IndieStatCount
constexpr size_t kIndieTempStatCount =
    static_cast<size_t>(std::to_underlying(Cts::kIndieStatCount));

// DecodeTime 0xD06FF0 u8: nonzero puts tLastUpdated that many ms before now
constexpr uint8_t kRelativeTimePast = 1;
// OnTemporaryStatReset 0x16D3751 u8 for 313 -> SS+0x2CD0: no pose
constexpr uint8_t kPoseTypeReset = 0;
// OnTemporaryStatReset u8 for 417: 0 runs ResetRidingVehicleIDAndHUE
constexpr uint8_t kRideVehicleDismount = 0;

consteval std::array<bool, kCharacterTemporaryStatCount> MakeSupported() {
  std::array<bool, kCharacterTemporaryStatCount> supported{};
  for (const Cts stat : layout::kLocalBlocks) {
    supported[static_cast<size_t>(std::to_underlying(stat))] = true;
  }
  for (const auto& steps :
       {std::span<const Step>(layout::kLocalAfterBlocks),
        std::span<const Step>(layout::kLocalAfterBuffedForSpec),
        std::span<const Step>(layout::kLocalAfterDefense),
        std::span<const Step>(layout::kLocalAfterIndie)}) {
    for (const Step& step : steps) {
      supported[static_cast<size_t>(std::to_underlying(step.stat))] = true;
    }
  }
  for (size_t bit = 0; bit < kIndieTempStatCount; ++bit) {
    supported[bit] = true;
  }
  for (const layout::TwoStateSlot& slot : layout::kTwoStateSlots) {
    supported[static_cast<size_t>(std::to_underlying(slot.stat))] = true;
  }
  for (const Cts stat : layout::kUnsupported) {
    supported[static_cast<size_t>(std::to_underlying(stat))] = false;
  }
  return supported;
}
constexpr auto kSupported = MakeSupported();

consteval CharacterTemporaryStatFlag MakeRemoteStats() {
  CharacterTemporaryStatFlag remote;
  for (const auto& steps :
       {std::span<const Step>(layout::kRemoteValues),
        std::span<const Step>(layout::kRemoteAfterDefense),
        std::span<const Step>(layout::kRemoteAfterTwoState)}) {
    for (const Step& step : steps) {
      remote.Set(step.stat);
    }
  }
  for (const Cts stat : layout::kRemoteFlagOnly) {
    remote.Set(stat);
  }
  for (const layout::TwoStateSlot& slot : layout::kTwoStateSlots) {
    remote.Set(slot.stat);
  }
  return remote;
}
constexpr CharacterTemporaryStatFlag kRemoteStats = MakeRemoteStats();

consteval CharacterTemporaryStatFlag MakeFlag(
    const std::span<const Cts> stats) {
  CharacterTemporaryStatFlag flag;
  for (const Cts stat : stats) {
    flag.Set(stat);
  }
  return flag;
}
constexpr CharacterTemporaryStatFlag kMovingAffectingStats =
    MakeFlag(layout::kMovingAffecting);
constexpr CharacterTemporaryStatFlag kFourByteValueStats =
    MakeFlag(layout::kFourByteValue);
// The bits 0x19DC780 ORs into the CTS_IsCalcDamageStat flag (0x1E2E250)
constexpr std::array<Cts, 135> kCalcDamageStatList = {
    Cts::kIndiePAD,
    Cts::kIndieMAD,
    Cts::kIndiePDD,
    Cts::kIndieMDD,
    Cts::kIndieACC,
    Cts::kIndieEVA,
    Cts::kIndieAllStat,
    Cts::kIndieDodgeCriticalTime,
    Cts::kIndieFixedDamageR,
    Cts::kPyramidBonusDamageBuff,
    Cts::kIndieSTR,
    Cts::kIndieDEX,
    Cts::kIndieINT,
    Cts::kIndieLUK,
    Cts::kIndieDamR,
    Cts::kIndieMaxDamageOver,
    Cts::kIndieCr,
    Cts::kIndiePDDR,
    Cts::kIndieCrMax,
    Cts::kIndieBDR,
    Cts::kIndieIgnoreMobpdpR,
    Cts::kIndiePADR,
    Cts::kIndieMADR,
    Cts::kIndieCrMaxR,
    Cts::kIndieEVAR,
    Cts::kIndieMDDR,
    Cts::kIndieCrMin,
    Cts::kPAD,
    Cts::kMAD,
    Cts::kACC,
    Cts::kEVA,
    Cts::kDarkSight,
    Cts::kSeal,
    Cts::kDarkness,
    Cts::kComboCounter,
    Cts::kWeaponCharge,
    Cts::kShadowPartner,
    Cts::kBasicStatUp,
    Cts::kSharpEyes,
    Cts::kInfinity,
    Cts::kAdvancedBless,
    Cts::kMaxLevelBuff,
    Cts::kComboAbilityBuff,
    Cts::kFinalCut,
    Cts::kHowlingAttackDamage,
    Cts::kEPAD,
    Cts::kEMAD,
    Cts::kHowlingCritical,
    Cts::kBlessingArmor,
    Cts::kDamR,
    Cts::kBeholder,
    Cts::kBless,
    Cts::kSTR,
    Cts::kINT,
    Cts::kDEX,
    Cts::kLUK,
    Cts::kAmplifyDamage,
    Cts::kIceKnight,
    Cts::kKeyDownTimeIgnore,
    Cts::kArcaneAim,
    Cts::kDevilishPower,
    Cts::kSpiritLink,
    Cts::kCriticalBuff,
    Cts::kUsefulAdvancedBless,
    Cts::kCarnivalAttack,
    Cts::kKillingPoint,
    Cts::kIgnoreTargetDEF,
    Cts::kEnrageCr,
    Cts::kEnrageCrDamMin,
    Cts::kJudgement,
    Cts::kMagnet,
    Cts::kMagnetArea,
    Cts::kBlessingArmorIncPAD,
    Cts::kLarkness,
    Cts::kStackBuff,
    Cts::kBlessOfDarkness,
    Cts::kLifeTidal,
    Cts::kSmashStack,
    Cts::kReshuffleSwitch,
    Cts::kSoulGazeCriDamR,
    Cts::kAffinitySlug,
    Cts::kTrinity,
    Cts::kMobZoneState,
    Cts::kGiveMeHeal,
    Cts::kSoulExalt,
    Cts::kIgnorePCounter,
    Cts::kIgnoreAllCounter,
    Cts::kIgnorePImmune,
    Cts::kIgnoreAllImmune,
    Cts::kFinalJudgement,
    Cts::kVengeanceOfAngel,
    Cts::kPreparation,
    Cts::kBullsEye,
    Cts::kBleedingToxin,
    Cts::kAsura,
    Cts::kUnityOfPower,
    Cts::kIgnoreMobpdpR,
    Cts::kBdR,
    Cts::kOverloadCount,
    Cts::kBuckShot,
    Cts::kSurplusSupply,
    Cts::kSetBaseDamage,
    Cts::kEVAR,
    Cts::kAmaranthGenerator,
    Cts::kACCR,
    Cts::kDEXR,
    Cts::kPoseType,
    Cts::kGlimmeringTime,
    Cts::kTrueSight,
    Cts::kSoulSkillDamageUp,
    Cts::kElementalCharge,
    Cts::kCrossOverChain,
    Cts::kChargeBuff,
    Cts::kReincarnation,
    Cts::kKnightsAura,
    Cts::kDotBasedBuff,
    Cts::kBlessEnsenble,
    Cts::kExtremeArchery,
    Cts::kQuiverCatridge,
    Cts::kArmorPiercing,
    Cts::kCriticalGrowing,
    Cts::kQuickDraw,
    Cts::kTimeFastABuff,
    Cts::kTimeFastBBuff,
    Cts::kSetBaseDamageByBuff,
    Cts::kSiphonVitality,
    Cts::kBossWaitingLinesBuff,
    Cts::kJaguarSummoned,
    Cts::kJaguarCount,
    Cts::kAttackCountX,
    Cts::kBombTime,
    Cts::kWillowDodge,
    Cts::kShikigamiHaunting,
    Cts::kIncMADR,
    Cts::kEnergyCharged};
constexpr CharacterTemporaryStatFlag kCalcDamageStats =
    MakeFlag(kCalcDamageStatList);
// The CP 255 stats and the guided mark, which no CP 255 acknowledges
constexpr CharacterTemporaryStatFlag kWatchedStats = [] {
  CharacterTemporaryStatFlag stats = kCalcDamageStats;
  stats.Set(Cts::kGuidedBullet);
  return stats;
}();
// The stats SecondaryStat::CheckByTime 0x41FC80 ends by their t
constexpr std::array<Cts, 46> kCheckByTimeStatList = {
    Cts::kStun,
    Cts::kShock,
    Cts::kPoison,
    Cts::kSeal,
    Cts::kDarkness,
    Cts::kWeakness,
    Cts::kWeaknessMdamage,
    Cts::kCurse,
    Cts::kSlow,
    Cts::kTimeBomb,
    Cts::kDisOrder,
    Cts::kThread,
    Cts::kAttract,
    Cts::kMagnet,
    Cts::kMagnetArea,
    Cts::kReverseInput,
    Cts::kBanMap,
    Cts::kStopPortion,
    Cts::kStopMotion,
    Cts::kFear,
    Cts::kFrozen,
    Cts::kFrozen2,
    Cts::kWeb,
    Cts::kNotDamaged,
    Cts::kFinalCut,
    Cts::kLapidification,
    Cts::kVampDeath,
    Cts::kVampDeathSummon,
    Cts::kGiveMeHeal,
    Cts::kComboUnlimited,
    Cts::kCrossOverChain,
    Cts::kReincarnation,
    Cts::kComboCostInc,
    Cts::kDotBasedBuff,
    Cts::kExtremeArchery,
    Cts::kQuiverCatridge,
    Cts::kAdvancedQuiver,
    Cts::kUserControlMob,
    Cts::kArmorPiercing,
    Cts::kCriticalGrowing,
    Cts::kQuickDraw,
    Cts::kBowMasterConcentration,
    Cts::kComboTempest,
    Cts::kSiphonVitality,
    Cts::kKnockBack,
    Cts::kUnknown386};
constexpr CharacterTemporaryStatFlag kCheckByTimeStats =
    MakeFlag(kCheckByTimeStatList);
// CheckByTime 0x41FC80 counts a stat as ended once tCur - t > -100
constexpr std::chrono::milliseconds kCheckByTimeLead{100};

consteval CharacterTemporaryStatFlag MakeTwoStateStats() {
  CharacterTemporaryStatFlag flag;
  for (const layout::TwoStateSlot& slot : layout::kTwoStateSlots) {
    flag.Set(slot.stat);
  }
  return flag;
}
constexpr CharacterTemporaryStatFlag kTwoStateStats = MakeTwoStateStats();

// DecodeTime 0xD06FF0: u8 past, u32 ms, so tLastUpdated is the entry's start
void EncodeRelativeTime(net::OutPacket& packet, const TemporaryStatEntry& entry,
                        const TemporaryStatClock::time_point now) {
  const auto elapsed =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - entry.start);
  packet.Encode1(kRelativeTimePast);
  packet.Encode4(static_cast<uint32_t>(std::clamp<int64_t>(
      elapsed.count(), 0, std::numeric_limits<int32_t>::max())));
}

uint16_t TwoStateTerm(const TemporaryStatEntry& entry) {
  return static_cast<uint16_t>(
      std::clamp<int32_t>(entry.duration_ms / kTwoStateTermUnitMs, 0,
                          std::numeric_limits<uint16_t>::max()));
}

bool Intersects(const CharacterTemporaryStatFlag& flag,
                const CharacterTemporaryStatFlag& stats) {
  CharacterTemporaryStatFlag both = flag;
  both &= stats;
  return !both.IsEmpty();
}

int32_t RemainingMillis(const TemporaryStatEntry& entry,
                        const TemporaryStatClock::time_point now) {
  const auto left =
      std::chrono::duration_cast<std::chrono::milliseconds>(entry.expire - now);
  return static_cast<int32_t>(
      std::clamp<int64_t>(left.count(), 0, entry.duration_ms));
}

int32_t ElapsedMillis(const TemporaryStatEntry& entry,
                      const TemporaryStatClock::time_point now) {
  return entry.duration_ms - RemainingMillis(entry, now);
}

bool IsValueTimeLeftStat(const Cts stat) {
  return stat == Cts::kVampDeathSummon;
}

int32_t FieldValue(const TemporaryStatEntry& entry, const Field field,
                   const TemporaryStatClock::time_point now) {
  switch (field) {
    case Field::kValue:
      return IsValueTimeLeftStat(entry.stat) ? RemainingMillis(entry, now)
                                             : entry.value;
    case Field::kReason:
      return entry.reason;
    case Field::kTime:
      return RemainingMillis(entry, now);
    case Field::kExtra0:
    case Field::kExtra1:
    case Field::kExtra2:
    case Field::kExtra3:
      return entry
          .extra[static_cast<size_t>(std::to_underlying(field)) -
                 static_cast<size_t>(std::to_underlying(Field::kExtra0))];
    case Field::kCustom:
      return 0;
  }
  return 0;
}

void EncodeWidth(net::OutPacket& packet, const Width width,
                 const int32_t value) {
  switch (width) {
    case Width::kU8:
      packet.Encode1(static_cast<uint8_t>(value));
      return;
    case Width::kU16:
      packet.Encode2(static_cast<uint16_t>(value));
      return;
    case Width::kU32:
      packet.Encode4(static_cast<uint32_t>(value));
      return;
    case Width::kBlock:
      return;
  }
}

std::span<const Step> LocalSteps(const LocalPart part) {
  switch (part) {
    case LocalPart::kBlocks:
      return layout::kLocalAfterBlocks;
    case LocalPart::kAfterBuffedForSpec:
      return layout::kLocalAfterBuffedForSpec;
    case LocalPart::kAfterDefense:
      return layout::kLocalAfterDefense;
    case LocalPart::kTwoState:
    case LocalPart::kIndieTempStat:
      return {};
    case LocalPart::kAfterIndieTempStat:
      return layout::kLocalAfterIndie;
  }
  return {};
}

std::span<const Step> RemoteSteps(const RemotePart part) {
  switch (part) {
    case RemotePart::kValues:
      return layout::kRemoteValues;
    case RemotePart::kAfterDefense:
      return layout::kRemoteAfterDefense;
    case RemotePart::kTwoState:
      return {};
    case RemotePart::kAfterTwoState:
      return layout::kRemoteAfterTwoState;
  }
  return {};
}

}  // namespace

void LarknessState::EncodeStack(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(dark_gauge));
  packet.Encode4(static_cast<uint32_t>(light_gauge));
  packet.Encode4(static_cast<uint32_t>(dark_stack));
  packet.Encode4(static_cast<uint32_t>(light_stack));
  packet.Encode4(static_cast<uint32_t>(unknown_2094));
}

void LarknessState::Encode(net::OutPacket& packet) const {
  for (const LarknessInfo& entry : info) {
    packet.Encode4(static_cast<uint32_t>(entry.reason));
    packet.Encode4(static_cast<uint32_t>(entry.time));
  }
  EncodeStack(packet);
}

void DiceInfo::Encode(net::OutPacket& packet) const {
  for (const int32_t value : values) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
}

bool StopForceAtom::SetAngles(const std::span<const int32_t> angles) {
  if (angles.size() > angle_info.size()) {
    return false;
  }
  std::ranges::copy(angles, angle_info.begin());
  angle_count = angles.size();
  return true;
}

void StopForceAtom::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(idx));
  packet.Encode4(static_cast<uint32_t>(count));
  packet.Encode4(static_cast<uint32_t>(weapon_id));
  const std::span<const int32_t> held = angles();
  packet.Encode4(static_cast<uint32_t>(held.size()));
  for (const int32_t angle : held) {
    packet.Encode4(static_cast<uint32_t>(angle));
  }
}

bool MobZoneStateSet::Contains(const uint32_t mob_id) const {
  return std::ranges::binary_search(ids(), mob_id);
}

bool MobZoneStateSet::Insert(const uint32_t mob_id) {
  if (static_cast<int32_t>(mob_id) <= 0 || count_ == ids_.size()) {
    return false;
  }
  const std::span<const uint32_t> held = ids();
  const auto at = std::ranges::lower_bound(held, mob_id);
  if (at != held.end() && *at == mob_id) {
    return false;
  }
  const auto index = static_cast<size_t>(at - held.begin());
  for (size_t moved = count_; moved > index; --moved) {
    ids_[moved] = ids_[moved - 1];
  }
  ids_[index] = mob_id;
  ++count_;
  return true;
}

bool MobZoneStateSet::Erase(const uint32_t mob_id) {
  const std::span<const uint32_t> held = ids();
  const auto at = std::ranges::lower_bound(held, mob_id);
  if (at == held.end() || *at != mob_id) {
    return false;
  }
  for (auto index = static_cast<size_t>(at - held.begin()); index + 1 < count_;
       ++index) {
    ids_[index] = ids_[index + 1];
  }
  --count_;
  return true;
}

void MobZoneStateSet::Encode(net::OutPacket& packet) const {
  for (const uint32_t mob_id : ids()) {
    packet.Encode4(mob_id);
  }
  packet.Encode4(kMobZoneStateListEnd);
}

std::array<int32_t, kTemporaryStatExtraCount> GetResetTemporaryStatExtra(
    const CharacterTemporaryStat stat) {
  // SecondaryStat reset 0xD12FB0 puts 1 into these extras, 0 into the rest
  constexpr int32_t kResetExtraValue = 1;
  std::array<int32_t, kTemporaryStatExtraCount> extra{};
  switch (stat) {
    case Cts::kIgnoreMobpdpR:
    case Cts::kBdR:
      extra[0] = kResetExtraValue;
      break;
    case Cts::kDropRIncrease:
      extra[1] = kResetExtraValue;
      break;
    default:
      break;
  }
  return extra;
}

bool IsSupportedTemporaryStat(const CharacterTemporaryStat stat) {
  const auto bit = static_cast<size_t>(std::to_underlying(stat));
  return bit < kSupported.size() && kSupported[bit];
}

bool IsIndieTempStat(const CharacterTemporaryStat stat) {
  return static_cast<size_t>(std::to_underlying(stat)) < kIndieTempStatCount &&
         IsSupportedTemporaryStat(stat);
}

bool HasMovingAffectingStat(const CharacterTemporaryStatFlag& flag) {
  return Intersects(flag, kMovingAffectingStats);
}

bool IsCalcDamageStat(const CharacterTemporaryStatFlag& flag) {
  return Intersects(flag, kCalcDamageStats);
}

namespace {

// CTS 45's plain n is what +2142 reads (0x14D0A7A), so it keeps one entry
[[nodiscard]] bool IsKeyedByReason(const CharacterTemporaryStat stat) {
  return IsIndieTempStat(stat) && stat != Cts::kIndieAllSkill;
}

}  // namespace

CharacterTemporaryStatFlag WatchedTemporaryStatFlag(
    const CharacterTemporaryStatFlag& flag) {
  CharacterTemporaryStatFlag watched = flag;
  watched &= kWatchedStats;
  return watched;
}

const TemporaryStatBefore* TemporaryStatChanges::Find(
    const CharacterTemporaryStat stat) const {
  const std::span<const TemporaryStatBefore> held = list();
  return util::FindPtrIf(held, [stat](const TemporaryStatBefore& before) {
    return before.entry.stat == stat;
  });
}

CharacterTemporaryStatFlag TemporaryStatChanges::flag() const {
  CharacterTemporaryStatFlag stats;
  for (const TemporaryStatBefore& before : list()) {
    stats.Set(before.entry.stat);
  }
  return stats;
}

CharacterTemporaryStatFlag RemoteTemporaryStatFlag(
    const CharacterTemporaryStatFlag& flag) {
  CharacterTemporaryStatFlag remote = flag;
  remote &= kRemoteStats;
  return remote;
}

bool IsTwoStateTemporaryStat(const CharacterTemporaryStat stat) {
  return kTwoStateStats.Test(stat);
}

void EncodeTemporaryStatResetTrailer(net::OutPacket& packet,
                                     const CharacterTemporaryStatFlag& flag) {
  for (const layout::ResetTrailer& trailer : layout::kResetTrailer) {
    if (!flag.Test(trailer.stat)) {
      continue;
    }
    const uint8_t value = trailer.stat == Cts::kRideVehicle
                              ? kRideVehicleDismount
                              : kPoseTypeReset;
    EncodeWidth(packet, trailer.width, value);
  }
}

TemporaryStatEntry MakeTwoStateTemporaryStat(
    const CharacterTemporaryStat stat, const int32_t value,
    const int32_t reason, const int32_t duration_ms,
    const TemporaryStatClock::time_point now) {
  TemporaryStatEntry entry;
  entry.stat = stat;
  entry.value = value;
  entry.reason = reason;
  entry.duration_ms = std::max(duration_ms, 0);
  entry.start = now;
  entry.expire = entry.duration_ms > 0
                     ? now + std::chrono::milliseconds(entry.duration_ms)
                     : TemporaryStatClock::time_point::max();
  return entry;
}

TemporaryStatEntry MakeGuidedBullet(const int32_t reason, const uint32_t mob_id,
                                    const uint32_t character_id,
                                    const TemporaryStatClock::time_point now) {
  // ApplyGuidedBulletDamage 0xD08120 reads the mob id only while n != 0
  constexpr int32_t kGuidedBulletActive = 1;
  TemporaryStatEntry entry = MakeTwoStateTemporaryStat(
      Cts::kGuidedBullet, kGuidedBulletActive, reason, 0, now);
  entry.extra[kGuidedBulletMobExtra] = static_cast<int32_t>(mob_id);
  entry.extra[kGuidedBulletUserExtra] = static_cast<int32_t>(character_id);
  return entry;
}

void TemporaryStats::IndexEntry(const CharacterTemporaryStat stat,
                                const size_t index) {
  active_flag_.Set(stat);
  const size_t bit = static_cast<size_t>(std::to_underlying(stat));
  if (index_[bit] == kAbsentIndex) {
    index_[bit] =
        index < kOverflowIndex ? static_cast<uint8_t>(index) : kOverflowIndex;
  }
}

void TemporaryStats::RebuildIndex() {
  active_flag_ = CharacterTemporaryStatFlag{};
  index_.fill(kAbsentIndex);
  for (size_t index = 0; index < entries_.size(); ++index) {
    IndexEntry(entries_[index].stat, index);
  }
}

CharacterTemporaryStatFlag TemporaryStats::Set(
    const std::span<const TemporaryStatEntry> entries,
    const DurationRate rate) {
  CharacterTemporaryStatFlag flag;
  for (const TemporaryStatEntry& entry : entries) {
    if (!IsSupportedTemporaryStat(entry.stat)) {
      util::LogWarn(
          "[Stat] CTS bit {} (reason {}) has no traced block, not set",
          static_cast<int>(std::to_underlying(entry.stat)), entry.reason);
      continue;
    }
    const bool indie = IsIndieTempStat(entry.stat);
    const bool by_reason = IsKeyedByReason(entry.stat);
    auto found = entries_.end();
    if (active_flag_.Test(entry.stat)) {
      const uint8_t idx =
          index_[static_cast<size_t>(std::to_underlying(entry.stat))];
      if (!by_reason && idx < kOverflowIndex) {
        found = entries_.begin() + idx;
      } else {
        const auto start =
            idx < kOverflowIndex ? entries_.begin() + idx : entries_.begin();
        found = std::find_if(
            start, entries_.end(), [&](const TemporaryStatEntry& held) {
              return held.stat == entry.stat &&
                     (!by_reason || held.reason == entry.reason);
            });
      }
    }
    TemporaryStatEntry* held = nullptr;
    if (found != entries_.end()) {
      RecordChange(*found, true);
      *found = entry;
      held = &*found;
    } else if (indie && CountEntries(entry.stat) >=
                            constants::kMaxIndieTempStatEntries) {
      util::LogWarn("[Stat] indie CTS bit {} holds {} entries, {} not set",
                    static_cast<int>(std::to_underlying(entry.stat)),
                    constants::kMaxIndieTempStatEntries, entry.reason);
      continue;
    } else {
      RecordChange(entry, false);
      held = &entries_.emplace_back(entry);
      IndexEntry(entry.stat, entries_.size() - 1);
    }
    if (indie) {
      held->indie_key = ++last_indie_key_;
    }
    if (held->start == kUnsetTemporaryStatStart) {
      held->start =
          held->duration_ms > 0
              ? held->expire - std::chrono::milliseconds(held->duration_ms)
              : TemporaryStatClock::now();
    }
    if (rate.percent != 0 && held->reason == rate.reason &&
        held->duration_ms > 0) {
      held->duration_ms = util::ClampToInt32(std::max<int64_t>(
          int64_t{held->duration_ms} * (util::kPercent + rate.percent) /
              util::kPercent,
          1));
      held->expire = held->start + std::chrono::milliseconds(held->duration_ms);
    }
    IncludeExpiry(*held);
    flag.Set(entry.stat);
  }
  return flag;
}

CharacterTemporaryStatFlag TemporaryStats::Erase(
    auto predicate, const TemporaryStatClock::time_point ended) {
  expiry_deadlines_dirty_ = true;
  CharacterTemporaryStatFlag flag;
  std::erase_if(entries_, [&](const TemporaryStatEntry& entry) {
    if (!predicate(entry)) {
      return false;
    }
    flag.Set(entry.stat);
    RecordChange(entry, true);
    ended_[ended_next_] = EndedTemporaryStat{.entry = entry, .ended = ended};
    ended_next_ = (ended_next_ + 1) % ended_.size();
    ended_count_ = std::min(ended_count_ + 1, ended_.size());
    return true;
  });
  if (!flag.IsEmpty()) {
    RebuildIndex();
  }
  if (flag.Test(Cts::kMobZoneState)) {
    mob_zone_state_.Clear();
  }
  if (flag.Test(Cts::kDice)) {
    dice_info_ = DiceInfo{};
  }
  if (flag.Test(Cts::kStopForceAtomInfo)) {
    stop_force_atom_ = StopForceAtom{};
  }
  // ClearSecondaryStat 0xD16BF4 clears the letter with the 104 block
  if (flag.Test(Cts::kDefenseAtt)) {
    defense_att_ = 0;
  }
  return flag;
}

void TemporaryStats::RecordChange(const TemporaryStatEntry& entry,
                                  const bool existed) {
  if (!kWatchedStats.Test(entry.stat) || changes_.overflow) {
    return;
  }
  const bool by_reason = IsKeyedByReason(entry.stat);
  const std::span<const TemporaryStatBefore> held = changes_.list();
  const bool recorded =
      std::ranges::any_of(held, [&](const TemporaryStatBefore& before) {
        return before.entry.stat == entry.stat &&
               (!by_reason || before.entry.reason == entry.reason);
      });
  if (recorded) {
    return;
  }
  if (changes_.count == changes_.entries.size()) {
    changes_.overflow = true;
    return;
  }
  changes_.entries[changes_.count++] =
      TemporaryStatBefore{.entry = entry, .existed = existed};
}

TemporaryStatChanges TemporaryStats::TakeChanges() {
  return std::exchange(changes_, {});
}

void TemporaryStats::Revert(const TemporaryStatChanges& changes) {
  expiry_deadlines_dirty_ = true;
  const std::span<const TemporaryStatBefore> list = changes.list();
  for (const TemporaryStatBefore& before : list) {
    const bool by_reason = IsKeyedByReason(before.entry.stat);
    const auto found =
        std::ranges::find_if(entries_, [&](const TemporaryStatEntry& held) {
          return held.stat == before.entry.stat &&
                 (!by_reason || held.reason == before.entry.reason);
        });
    if (!before.existed) {
      if (found != entries_.end()) {
        entries_.erase(found);
      }
    } else if (found != entries_.end()) {
      *found = before.entry;
    } else {
      entries_.push_back(before.entry);
    }
  }
  if (!list.empty()) {
    RebuildIndex();
  }
}

CharacterTemporaryStatFlag TemporaryStats::ResetStat(
    const CharacterTemporaryStat stat) {
  return Erase(
      [&](const TemporaryStatEntry& entry) { return entry.stat == stat; },
      TemporaryStatClock::now());
}

CharacterTemporaryStatFlag TemporaryStats::ClearSecondaryStat(
    const ClearSecondaryStatMode mode, const int32_t field_type) {
  const CharacterTemporaryStatFlag flag = Erase(
      [&](const TemporaryStatEntry& entry) {
        return IsClearedBySecondaryStatClear(entry, mode, field_type);
      },
      TemporaryStatClock::now());
  // ClearSecondaryStat 0xD12FB0 clears the Larkness gauges with its n
  if (Get(Cts::kLarkness) == nullptr) {
    larkness_ = LarknessState{};
  }
  return flag;
}

bool TemporaryStats::SetMobZoneStateMob(const uint32_t mob_id, const bool in) {
  return in ? mob_zone_state_.Insert(mob_id) : mob_zone_state_.Erase(mob_id);
}

CharacterTemporaryStatFlag TemporaryStats::ResetByReason(const int32_t reason) {
  return Erase(
      [&](const TemporaryStatEntry& entry) {
        return entry.reason == reason && !IsSoulGaugeTemporaryStat(entry.stat);
      },
      TemporaryStatClock::now());
}

CharacterTemporaryStatFlag TemporaryStats::ResetExpired(
    const TemporaryStatClock::time_point now) {
  if (!HasExpired(now)) {
    return {};
  }
  return Erase(
      [&](const TemporaryStatEntry& entry) {
        if (entry.duration_ms == 0 && IsTwoStateTemporaryStat(entry.stat)) {
          return false;
        }
        return entry.expire <= now;
      },
      now);
}

CharacterTemporaryStatFlag TemporaryStats::ResetCheckedByTime(
    const TemporaryStatClock::time_point now) {
  if (!HasCheckedByTime(now)) {
    return {};
  }
  return Erase(
      [&](const TemporaryStatEntry& entry) {
        if (entry.duration_ms == 0 && IsTwoStateTemporaryStat(entry.stat)) {
          return false;
        }
        const TemporaryStatClock::time_point due =
            kCheckByTimeStats.Test(entry.stat) ? now + kCheckByTimeLead : now;
        return entry.expire <= due;
      },
      now);
}

void TemporaryStats::IncludeExpiry(const TemporaryStatEntry& entry) const {
  if (entry.duration_ms == 0 && IsTwoStateTemporaryStat(entry.stat)) {
    return;
  }
  next_expire_ = std::min(next_expire_, entry.expire);
  TemporaryStatClock::time_point checked = entry.expire;
  if (kCheckByTimeStats.Test(entry.stat)) {
    checked =
        entry.expire < TemporaryStatClock::time_point::min() + kCheckByTimeLead
            ? TemporaryStatClock::time_point::min()
            : entry.expire - kCheckByTimeLead;
  }
  next_checked_expire_ = std::min(next_checked_expire_, checked);
}

void TemporaryStats::UpdateExpiryDeadlines() const {
  if (!expiry_deadlines_dirty_) {
    return;
  }
  next_expire_ = TemporaryStatClock::time_point::max();
  next_checked_expire_ = TemporaryStatClock::time_point::max();
  for (const TemporaryStatEntry& entry : entries_) {
    IncludeExpiry(entry);
  }
  expiry_deadlines_dirty_ = false;
}

bool TemporaryStats::HasExpired(
    const TemporaryStatClock::time_point now) const {
  if (entries_.empty()) {
    return false;
  }
  UpdateExpiryDeadlines();
  return now >= next_expire_;
}

bool TemporaryStats::HasCheckedByTime(
    const TemporaryStatClock::time_point now) const {
  if (entries_.empty()) {
    return false;
  }
  UpdateExpiryDeadlines();
  return now >= next_checked_expire_;
}

bool TemporaryStats::HasEndedSince(
    const TemporaryStatClock::time_point since) const {
  for (size_t i = 0; i < ended_count_; ++i) {
    if (ended_[i].ended >= since) {
      return true;
    }
  }
  return false;
}

void TemporaryStats::CopyWithEndedSince(
    TemporaryStats& out, const TemporaryStatClock::time_point since) const {
  out.entries_.assign(entries_.begin(), entries_.end());
  out.active_flag_ = active_flag_;
  out.index_ = index_;
  out.next_expire_ = next_expire_;
  out.next_checked_expire_ = next_checked_expire_;
  out.expiry_deadlines_dirty_ = expiry_deadlines_dirty_;
  out.last_indie_key_ = last_indie_key_;
  out.larkness_ = larkness_;
  out.mob_zone_state_ = mob_zone_state_;
  out.dice_info_ = dice_info_;
  out.stop_force_atom_ = stop_force_atom_;
  out.defense_att_ = defense_att_;
  out.ended_ = ended_;
  out.ended_next_ = ended_next_;
  out.ended_count_ = ended_count_;
  out.changes_ = changes_;
  for (size_t i = 0; i < ended_count_; ++i) {
    const EndedTemporaryStat& ended = ended_[i];
    if (ended.ended < since) {
      continue;
    }
    const bool by_reason = IsIndieTempStat(ended.entry.stat);
    bool held = false;
    if (out.active_flag_.Test(ended.entry.stat)) {
      if (!by_reason) {
        held = true;
      } else {
        const uint8_t idx = out.index_[static_cast<size_t>(
            std::to_underlying(ended.entry.stat))];
        const auto start = idx < kOverflowIndex ? out.entries_.begin() + idx
                                                : out.entries_.begin();
        held = std::any_of(start, out.entries_.end(),
                           [&](const TemporaryStatEntry& entry) {
                             return entry.stat == ended.entry.stat &&
                                    entry.reason == ended.entry.reason;
                           });
      }
    }
    if (!held) {
      out.entries_.push_back(ended.entry);
      out.IndexEntry(ended.entry.stat, out.entries_.size() - 1);
      out.IncludeExpiry(ended.entry);
    }
  }
}

TemporaryStats TemporaryStats::WithEndedSince(
    const TemporaryStatClock::time_point since) const {
  TemporaryStats copy;
  CopyWithEndedSince(copy, since);
  return copy;
}

const TemporaryStatEntry* TemporaryStats::Get(
    const CharacterTemporaryStat stat) const {
  if (!active_flag_.Test(stat)) {
    return nullptr;
  }
  const uint8_t idx = index_[static_cast<size_t>(std::to_underlying(stat))];
  if (idx < kOverflowIndex) {
    return &entries_[idx];
  }
  return util::FindPtr(entries_, stat, &TemporaryStatEntry::stat);
}

bool TemporaryStats::IsSet(const CharacterTemporaryStat stat) const {
  return active_flag_.Test(stat);
}

int32_t TemporaryStats::GetValue(const CharacterTemporaryStat stat) const {
  if (!active_flag_.Test(stat)) {
    return 0;
  }
  const uint8_t idx = index_[static_cast<size_t>(std::to_underlying(stat))];
  if (!IsIndieTempStat(stat)) {
    if (idx < kOverflowIndex) {
      return entries_[idx].value;
    }
    const TemporaryStatEntry* entry =
        util::FindPtr(entries_, stat, &TemporaryStatEntry::stat);
    return entry != nullptr ? entry->value : 0;
  }
  int32_t sum = 0;
  const size_t start = idx < kOverflowIndex ? idx : 0;
  for (size_t i = start; i < entries_.size(); ++i) {
    if (entries_[i].stat == stat) {
      sum += entries_[i].value;
    }
  }
  return sum;
}

int32_t TemporaryStats::GetReason(const CharacterTemporaryStat stat) const {
  const TemporaryStatEntry* entry = Get(stat);
  return entry != nullptr ? entry->reason : 0;
}

int32_t TemporaryStats::GetExtra(const CharacterTemporaryStat stat,
                                 const size_t index) const {
  const TemporaryStatEntry* entry = Get(stat);
  return entry != nullptr && index < entry->extra.size() ? entry->extra[index]
                                                         : 0;
}

int32_t TemporaryStats::viper_energy_charge() const {
  const TemporaryStatEntry* entry = Get(Cts::kEnergyCharged);
  return entry != nullptr && entry->extra[kEnergyChargedFullExtra] != 0
             ? entry->reason
             : 0;
}

CharacterTemporaryStatFlag TemporaryStats::flag() const { return active_flag_; }

size_t TemporaryStats::CountEntries(const CharacterTemporaryStat stat) const {
  if (!active_flag_.Test(stat)) {
    return 0;
  }
  if (!IsIndieTempStat(stat)) {
    return 1;
  }
  const uint8_t idx = index_[static_cast<size_t>(std::to_underlying(stat))];
  const auto start =
      idx < kOverflowIndex ? entries_.begin() + idx : entries_.begin();
  return static_cast<size_t>(std::count_if(
      start, entries_.end(),
      [stat](const TemporaryStatEntry& e) { return e.stat == stat; }));
}

void TemporaryStats::EncodeForLocal(
    net::OutPacket& packet, const CharacterTemporaryStatFlag& flag,
    const LocalPart part, const TemporaryStatClock::time_point now) const {
  if (part == LocalPart::kIndieTempStat) {
    EncodeIndieTempStat(packet, flag, now);
    return;
  }
  if (part == LocalPart::kTwoState) {
    EncodeTwoState(packet, flag, now);
    return;
  }
  if (part == LocalPart::kBlocks) {
    const Width value_width =
        Intersects(flag, kFourByteValueStats) ? Width::kU32 : Width::kU16;
    for (const Cts stat : layout::kLocalBlocks) {
      const TemporaryStatEntry* entry = flag.Test(stat) ? Get(stat) : nullptr;
      if (entry == nullptr) {
        continue;
      }
      EncodeWidth(packet, value_width, entry->value);
      packet.Encode4(static_cast<uint32_t>(entry->reason));
      packet.Encode4(static_cast<uint32_t>(RemainingMillis(*entry, now)));
    }
  }
  for (const Step& step : LocalSteps(part)) {
    const TemporaryStatEntry* entry =
        flag.Test(step.stat) ? Get(step.stat) : nullptr;
    if (entry == nullptr) {
      continue;
    }
    if (step.field == Field::kCustom) {
      EncodeCustomBlock(packet, step.stat);
      continue;
    }
    EncodeWidth(packet, step.width, FieldValue(*entry, step.field, now));
  }
}

void TemporaryStats::EncodeCustomBlock(
    net::OutPacket& packet, const CharacterTemporaryStat stat) const {
  switch (stat) {
    case Cts::kLarkness:
      larkness_.Encode(packet);
      return;
    case Cts::kMobZoneState:
      mob_zone_state_.Encode(packet);
      return;
    case Cts::kDice:
      dice_info_.Encode(packet);
      return;
    case Cts::kStopForceAtomInfo:
      stop_force_atom_.Encode(packet);
      return;
    default:
      util::LogError("[Stat] CTS bit {} has a custom step and no encoder",
                     static_cast<int>(std::to_underlying(stat)));
      return;
  }
}

// TwoStateTemporaryStat DecodeForClient per slot (0xD07640 and the kinds)
void TemporaryStats::EncodeTwoState(
    net::OutPacket& packet, const CharacterTemporaryStatFlag& flag,
    const TemporaryStatClock::time_point now) const {
  for (const layout::TwoStateSlot& slot : layout::kTwoStateSlots) {
    const TemporaryStatEntry* entry =
        flag.Test(slot.stat) ? Get(slot.stat) : nullptr;
    if (entry == nullptr) {
      continue;
    }
    packet.Encode4(static_cast<uint32_t>(entry->value));
    packet.Encode4(static_cast<uint32_t>(entry->reason));
    EncodeRelativeTime(packet, *entry, now);
    switch (slot.kind) {
      case layout::TwoStateKind::kBase:
        break;
      case layout::TwoStateKind::kTerm:
        packet.Encode2(TwoStateTerm(*entry));
        break;
      case layout::TwoStateKind::kCurrentTerm:
        EncodeRelativeTime(packet, *entry, now);
        packet.Encode2(TwoStateTerm(*entry));
        break;
      case layout::TwoStateKind::kGuidedBullet:
        packet.Encode4(
            static_cast<uint32_t>(entry->extra[kGuidedBulletMobExtra]));
        packet.Encode4(
            static_cast<uint32_t>(entry->extra[kGuidedBulletUserExtra]));
        break;
    }
  }
}

// SecondaryStat::DecodeIndieTempStat 0xD224F0 -> IndieTempStat::Decode 0xD21E80
void TemporaryStats::EncodeIndieTempStat(
    net::OutPacket& packet, const CharacterTemporaryStatFlag& flag,
    const TemporaryStatClock::time_point now) const {
  for (size_t bit = 0; bit < kIndieTempStatCount; ++bit) {
    const auto stat = static_cast<Cts>(bit);
    if (!flag.Test(stat) || !IsIndieTempStat(stat)) {
      continue;
    }
    packet.Encode4(static_cast<uint32_t>(CountEntries(stat)));
    for (const TemporaryStatEntry& entry : entries_) {
      if (entry.stat != stat) {
        continue;
      }
      packet.Encode4(static_cast<uint32_t>(entry.reason));
      packet.Encode4(static_cast<uint32_t>(entry.value));
      packet.Encode4(entry.indie_key);
      packet.Encode4(static_cast<uint32_t>(ElapsedMillis(entry, now)));
      packet.Encode4(static_cast<uint32_t>(entry.duration_ms));
    }
  }
}

void TemporaryStats::EncodeForRemote(net::OutPacket& packet,
                                     const CharacterTemporaryStatFlag& flag,
                                     const RemotePart part) const {
  const TemporaryStatClock::time_point now = TemporaryStatClock::now();
  if (part == RemotePart::kTwoState) {
    EncodeTwoState(packet, flag, now);
    return;
  }
  for (const Step& step : RemoteSteps(part)) {
    const TemporaryStatEntry* entry =
        flag.Test(step.stat) ? Get(step.stat) : nullptr;
    if (entry != nullptr) {
      EncodeWidth(packet, step.width, FieldValue(*entry, step.field, now));
    }
  }
}

}  // namespace lonems::game::stat
