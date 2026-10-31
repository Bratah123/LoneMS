#include "game/stat/temporary_stat.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

#include "game/constants/skill_constants.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat_layout.h"
#include "net/packet.h"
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
    static_cast<size_t>(Cts::kIndieStatCount);

// sub_D06FF0 u8: nonzero puts tLastUpdated that many ms before now
constexpr uint8_t kRelativeTimePast = 1;
// OnTemporaryStatReset 0x16D3751 u8 for 313 -> SS+0x2CD0: no pose
constexpr uint8_t kPoseTypeReset = 0;
// OnTemporaryStatReset u8 for 417: 0 runs ResetRidingVehicleIDAndHUE
constexpr uint8_t kRideVehicleDismount = 0;
// DurationRate::percent is out of 100
constexpr int64_t kPercentBase = 100;

consteval std::array<bool, kCharacterTemporaryStatCount> MakeSupported() {
  std::array<bool, kCharacterTemporaryStatCount> supported{};
  for (const Cts stat : layout::kLocalBlocks) {
    supported[static_cast<size_t>(stat)] = true;
  }
  for (const auto& steps :
       {std::span<const Step>(layout::kLocalAfterBlocks),
        std::span<const Step>(layout::kLocalAfterBuffedForSpec),
        std::span<const Step>(layout::kLocalAfterDefense),
        std::span<const Step>(layout::kLocalAfterIndie)}) {
    for (const Step& step : steps) {
      supported[static_cast<size_t>(step.stat)] = true;
    }
  }
  for (size_t bit = 0; bit < kIndieTempStatCount; ++bit) {
    supported[bit] = true;
  }
  for (const layout::TwoStateSlot& slot : layout::kTwoStateSlots) {
    supported[static_cast<size_t>(slot.stat)] = true;
  }
  for (const Cts stat : layout::kUnsupported) {
    supported[static_cast<size_t>(stat)] = false;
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
    Cts::kContagion,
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
    Cts::kNightWalkerBat,
    Cts::kNightLordMark,
    Cts::kPinkbeanYoYoStack,
    Cts::kEnergyCharged};
constexpr CharacterTemporaryStatFlag kCalcDamageStats =
    MakeFlag(kCalcDamageStatList);

consteval CharacterTemporaryStatFlag MakeTwoStateStats() {
  CharacterTemporaryStatFlag flag;
  for (const layout::TwoStateSlot& slot : layout::kTwoStateSlots) {
    flag.Set(slot.stat);
  }
  return flag;
}
constexpr CharacterTemporaryStatFlag kTwoStateStats = MakeTwoStateStats();

// sub_D06FF0: u8 past, u32 ms, so tLastUpdated is the entry's start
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
  return flag.Intersects(stats);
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

int32_t FieldValue(const TemporaryStatEntry& entry, const Field field,
                   const TemporaryStatClock::time_point now) {
  switch (field) {
    case Field::kValue:
      return entry.value;
    case Field::kReason:
      return entry.reason;
    case Field::kTime:
      return RemainingMillis(entry, now);
    case Field::kExtra0:
    case Field::kExtra1:
    case Field::kExtra2:
    case Field::kExtra3:
      return entry.extra[static_cast<size_t>(field) -
                         static_cast<size_t>(Field::kExtra0)];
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
  const auto bit = static_cast<size_t>(stat);
  return bit < kSupported.size() && kSupported[bit];
}

bool IsIndieTempStat(const CharacterTemporaryStat stat) {
  return static_cast<size_t>(stat) < kIndieTempStatCount &&
         IsSupportedTemporaryStat(stat);
}

bool HasMovingAffectingStat(const CharacterTemporaryStatFlag& flag) {
  return Intersects(flag, kMovingAffectingStats);
}

bool IsCalcDamageStat(const CharacterTemporaryStatFlag& flag) {
  return Intersects(flag, kCalcDamageStats);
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
  // sub_D08120 reads the mob id only while n != 0 (not_equal<long, 0>)
  constexpr int32_t kGuidedBulletActive = 1;
  TemporaryStatEntry entry = MakeTwoStateTemporaryStat(
      Cts::kGuidedBullet, kGuidedBulletActive, reason, 0, now);
  entry.extra[kGuidedBulletMobExtra] = static_cast<int32_t>(mob_id);
  entry.extra[kGuidedBulletUserExtra] = static_cast<int32_t>(character_id);
  return entry;
}

TemporaryStats::TemporaryStats(TemporaryStats&& other) noexcept
    : entries_(std::move(other.entries_)),
      active_flags_(other.active_flags_),
      last_indie_key_(std::exchange(other.last_indie_key_, 0)),
      larkness_(std::exchange(other.larkness_, LarknessState{})),
      mob_zone_state_(std::move(other.mob_zone_state_)),
      dice_info_(std::move(other.dice_info_)),
      stop_force_atom_(std::move(other.stop_force_atom_)),
      ended_(std::move(other.ended_)),
      defense_att_(std::exchange(other.defense_att_, 0)),
      ended_next_(std::exchange(other.ended_next_, 0)) {
  other.active_flags_.Clear();
}

TemporaryStats& TemporaryStats::operator=(TemporaryStats&& other) noexcept {
  if (this == &other) {
    return *this;
  }
  entries_ = std::move(other.entries_);
  active_flags_ = other.active_flags_;
  other.active_flags_.Clear();
  last_indie_key_ = std::exchange(other.last_indie_key_, 0);
  larkness_ = std::exchange(other.larkness_, LarknessState{});
  mob_zone_state_ = std::move(other.mob_zone_state_);
  dice_info_ = std::move(other.dice_info_);
  stop_force_atom_ = std::move(other.stop_force_atom_);
  ended_ = std::move(other.ended_);
  defense_att_ = std::exchange(other.defense_att_, 0);
  ended_next_ = std::exchange(other.ended_next_, 0);
  return *this;
}

CharacterTemporaryStatFlag TemporaryStats::Set(
    const std::span<const TemporaryStatEntry> entries,
    const DurationRate rate) {
  CharacterTemporaryStatFlag flag;
  for (const TemporaryStatEntry& entry : entries) {
    if (!IsSupportedTemporaryStat(entry.stat)) {
      util::LogWarn(
          "[Stat] CTS bit {} (reason {}) has no traced block, not set",
          static_cast<int>(entry.stat), entry.reason);
      continue;
    }
    const bool indie = IsIndieTempStat(entry.stat);
    // CTS 45's plain n is what +2142 reads (0x14D0A7A), so it keeps one entry
    const bool by_reason = indie && entry.stat != Cts::kIndieAllSkill;
    TemporaryStatEntry* held = nullptr;
    if (active_flags_.Test(entry.stat)) {
      const auto found =
          std::ranges::find_if(entries_, [&](const TemporaryStatEntry& cur) {
            return cur.stat == entry.stat &&
                   (!by_reason || cur.reason == entry.reason);
          });
      if (found != entries_.end()) {
        *found = entry;
        held = &*found;
      }
    }
    if (held == nullptr) {
      if (indie && CountEntries(entry.stat) >=
                       constants::kMaxIndieTempStatEntries) {
        util::LogWarn("[Stat] indie CTS bit {} holds {} entries, {} not set",
                      static_cast<int>(entry.stat),
                      constants::kMaxIndieTempStatEntries, entry.reason);
        continue;
      }
      held = &entries_.emplace_back(entry);
      active_flags_.Set(entry.stat);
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
      held->duration_ms = util::ClampToInt32(
          std::max<int64_t>(int64_t{held->duration_ms} *
                                (kPercentBase + rate.percent) / kPercentBase,
                            1));
      held->expire = held->start + std::chrono::milliseconds(held->duration_ms);
    }
    flag.Set(entry.stat);
  }
  return flag;
}

CharacterTemporaryStatFlag TemporaryStats::Erase(
    auto predicate, const TemporaryStatClock::time_point ended) {
  CharacterTemporaryStatFlag flag;
  std::erase_if(entries_, [&](const TemporaryStatEntry& entry) {
    if (!predicate(entry)) {
      return false;
    }
    flag.Set(entry.stat);
    const EndedTemporaryStat record{.entry = entry, .ended = ended};
    if (!ended_.full()) {
      ended_.push_back(record);
    } else {
      ended_[ended_next_] = record;
    }
    ended_next_ = static_cast<uint8_t>(
        (ended_next_ + 1) % constants::kRecentlyEndedTemporaryStats);
    return true;
  });
  if (!flag.IsEmpty()) {
    active_flags_.Clear();
    for (const TemporaryStatEntry& entry : entries_) {
      active_flags_.Set(entry.stat);
    }
  }
  if (flag.Test(Cts::kMobZoneState)) {
    mob_zone_state_.reset();
  }
  if (flag.Test(Cts::kDice)) {
    dice_info_.reset();
  }
  if (flag.Test(Cts::kStopForceAtomInfo)) {
    stop_force_atom_.reset();
  }
  // ClearSecondaryStat 0xD16BF4 clears the letter with the 104 block
  if (flag.Test(Cts::kDefenseAtt)) {
    defense_att_ = 0;
  }
  return flag;
}

CharacterTemporaryStatFlag TemporaryStats::ResetStat(
    const CharacterTemporaryStat stat) {
  if (!active_flags_.Test(stat)) {
    return {};
  }
  return Erase(
      [&](const TemporaryStatEntry& entry) { return entry.stat == stat; },
      TemporaryStatClock::now());
}

const MobZoneStateSet& TemporaryStats::mob_zone_state() const {
  static const MobZoneStateSet kEmpty{};
  return mob_zone_state_ ? *mob_zone_state_ : kEmpty;
}

bool TemporaryStats::SetMobZoneStateMob(const uint32_t mob_id, const bool in) {
  if (in) {
    return mob_zone_state_.GetOrCreate().Insert(mob_id);
  }
  if (!mob_zone_state_) {
    return false;
  }
  const bool erased = mob_zone_state_.mutable_get().Erase(mob_id);
  if (mob_zone_state_->empty()) {
    mob_zone_state_.reset();
  }
  return erased;
}

const DiceInfo& TemporaryStats::dice_info() const {
  static const DiceInfo kEmpty{};
  return dice_info_ ? *dice_info_ : kEmpty;
}

void TemporaryStats::SetDiceInfo(const DiceInfo& info) {
  if (info == DiceInfo{}) {
    dice_info_.reset();
    return;
  }
  dice_info_.GetOrCreate() = info;
}

const StopForceAtom& TemporaryStats::stop_force_atom() const {
  static const StopForceAtom kEmpty{};
  return stop_force_atom_ ? *stop_force_atom_ : kEmpty;
}

void TemporaryStats::SetStopForceAtom(const StopForceAtom& atom) {
  if (atom == StopForceAtom{}) {
    stop_force_atom_.reset();
    return;
  }
  stop_force_atom_.GetOrCreate() = atom;
}

CharacterTemporaryStatFlag TemporaryStats::ResetByReason(const int32_t reason) {
  if (entries_.empty()) {
    return {};
  }
  return Erase(
      [&](const TemporaryStatEntry& entry) { return entry.reason == reason; },
      TemporaryStatClock::now());
}

CharacterTemporaryStatFlag TemporaryStats::ResetExpired(
    const TemporaryStatClock::time_point now) {
  if (entries_.empty()) {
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

bool TemporaryStats::HasEndedSince(
    const TemporaryStatClock::time_point since) const {
  return std::ranges::any_of(ended_, [since](const EndedTemporaryStat& ended) {
    return ended.ended >= since;
  });
}

TemporaryStats TemporaryStats::WithEndedSince(
    const TemporaryStatClock::time_point since) const {
  TemporaryStats copy = *this;
  for (const EndedTemporaryStat& ended : ended_) {
    if (ended.ended < since) {
      continue;
    }
    const bool by_reason = IsIndieTempStat(ended.entry.stat);
    const bool held =
        copy.active_flags_.Test(ended.entry.stat) &&
        std::ranges::any_of(copy.entries_, [&](const TemporaryStatEntry& entry) {
          return entry.stat == ended.entry.stat &&
                 (!by_reason || entry.reason == ended.entry.reason);
        });
    if (!held) {
      copy.entries_.push_back(ended.entry);
      copy.active_flags_.Set(ended.entry.stat);
    }
  }
  return copy;
}

const TemporaryStatEntry* TemporaryStats::GetPresent(
    const CharacterTemporaryStat stat) const {
  const auto found =
      std::ranges::find(entries_, stat, &TemporaryStatEntry::stat);
  return found != entries_.end() ? &*found : nullptr;
}

int32_t TemporaryStats::GetPresentValue(
    const CharacterTemporaryStat stat) const {
  if (!IsIndieTempStat(stat)) {
    const TemporaryStatEntry* entry = GetPresent(stat);
    return entry != nullptr ? entry->value : 0;
  }
  int32_t sum = 0;
  for (const TemporaryStatEntry& entry : entries_) {
    if (entry.stat == stat) {
      sum += entry.value;
    }
  }
  return sum;
}

size_t TemporaryStats::CountEntries(const CharacterTemporaryStat stat) const {
  if (!active_flags_.Test(stat)) {
    return 0;
  }
  return static_cast<size_t>(
      std::ranges::count(entries_, stat, &TemporaryStatEntry::stat));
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
      mob_zone_state().Encode(packet);
      return;
    case Cts::kDice:
      dice_info().Encode(packet);
      return;
    case Cts::kStopForceAtomInfo:
      stop_force_atom().Encode(packet);
      return;
    default:
      util::LogError("[Stat] CTS bit {} has a custom step and no encoder",
                     static_cast<int>(stat));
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

// SecondaryStat::DecodeIndieTempStat 0xD224F0 -> sub_D21E80 per stat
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
