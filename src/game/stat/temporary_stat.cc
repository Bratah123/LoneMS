#include "game/stat/temporary_stat.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>

#include "game/constants/skill_constants.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat_layout.h"
#include "net/packet.h"
#include "util/log.h"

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

CharacterTemporaryStatFlag RemoteTemporaryStatFlag(
    const CharacterTemporaryStatFlag& flag) {
  CharacterTemporaryStatFlag remote = flag;
  remote &= kRemoteStats;
  return remote;
}

CharacterTemporaryStatFlag TemporaryStats::Set(
    const std::span<const TemporaryStatEntry> entries) {
  CharacterTemporaryStatFlag flag;
  for (const TemporaryStatEntry& entry : entries) {
    if (!IsSupportedTemporaryStat(entry.stat)) {
      util::LogWarn(
          "[Stat] CTS bit {} (reason {}) has no traced block, not set",
          static_cast<int>(entry.stat), entry.reason);
      continue;
    }
    const bool indie = IsIndieTempStat(entry.stat);
    const auto found =
        std::ranges::find_if(entries_, [&](const TemporaryStatEntry& held) {
          return held.stat == entry.stat &&
                 (!indie || held.reason == entry.reason);
        });
    TemporaryStatEntry* held = nullptr;
    if (found != entries_.end()) {
      *found = entry;
      held = &*found;
    } else if (indie && CountEntries(entry.stat) >=
                            constants::kMaxIndieTempStatEntries) {
      util::LogWarn("[Stat] indie CTS bit {} holds {} entries, {} not set",
                    static_cast<int>(entry.stat),
                    constants::kMaxIndieTempStatEntries, entry.reason);
      continue;
    } else {
      held = &entries_.emplace_back(entry);
    }
    if (indie) {
      held->indie_key = ++last_indie_key_;
    }
    flag.Set(entry.stat);
  }
  return flag;
}

CharacterTemporaryStatFlag TemporaryStats::Erase(auto predicate) {
  CharacterTemporaryStatFlag flag;
  std::erase_if(entries_, [&](const TemporaryStatEntry& entry) {
    if (!predicate(entry)) {
      return false;
    }
    flag.Set(entry.stat);
    return true;
  });
  if (flag.Test(Cts::kMobZoneState)) {
    mob_zone_state_.Clear();
  }
  return flag;
}

CharacterTemporaryStatFlag TemporaryStats::ResetStat(
    const CharacterTemporaryStat stat) {
  return Erase(
      [&](const TemporaryStatEntry& entry) { return entry.stat == stat; });
}

bool TemporaryStats::SetMobZoneStateMob(const uint32_t mob_id, const bool in) {
  return in ? mob_zone_state_.Insert(mob_id) : mob_zone_state_.Erase(mob_id);
}

CharacterTemporaryStatFlag TemporaryStats::ResetByReason(const int32_t reason) {
  return Erase(
      [&](const TemporaryStatEntry& entry) { return entry.reason == reason; });
}

CharacterTemporaryStatFlag TemporaryStats::ResetExpired(
    const TemporaryStatClock::time_point now) {
  return Erase(
      [&](const TemporaryStatEntry& entry) { return entry.expire <= now; });
}

const TemporaryStatEntry* TemporaryStats::Get(
    const CharacterTemporaryStat stat) const {
  const auto found =
      std::ranges::find(entries_, stat, &TemporaryStatEntry::stat);
  return found != entries_.end() ? &*found : nullptr;
}

bool TemporaryStats::IsSet(const CharacterTemporaryStat stat) const {
  return Get(stat) != nullptr;
}

int32_t TemporaryStats::GetValue(const CharacterTemporaryStat stat) const {
  if (!IsIndieTempStat(stat)) {
    const TemporaryStatEntry* entry = Get(stat);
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

CharacterTemporaryStatFlag TemporaryStats::flag() const {
  CharacterTemporaryStatFlag flag;
  for (const TemporaryStatEntry& entry : entries_) {
    flag.Set(entry.stat);
  }
  return flag;
}

size_t TemporaryStats::CountEntries(const CharacterTemporaryStat stat) const {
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

void TemporaryStats::EncodeCustomBlock(net::OutPacket& packet,
                                       const CharacterTemporaryStat stat) const {
  switch (stat) {
    case Cts::kLarkness:
      larkness_.Encode(packet);
      return;
    case Cts::kMobZoneState:
      mob_zone_state_.Encode(packet);
      return;
    default:
      util::LogError("[Stat] CTS bit {} has a custom step and no encoder",
                     static_cast<int>(stat));
      return;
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
  for (const Step& step : RemoteSteps(part)) {
    const TemporaryStatEntry* entry =
        flag.Test(step.stat) ? Get(step.stat) : nullptr;
    if (entry != nullptr) {
      EncodeWidth(packet, step.width, FieldValue(*entry, step.field, now));
    }
  }
}

}  // namespace lonems::game::stat
