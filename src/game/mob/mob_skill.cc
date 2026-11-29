#include "game/mob/mob_skill.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "game/constants/mob/mob_skill_constants.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/mob_stat_flag.h"
#include "game/mob/mob_teleport.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {

namespace {

// CMob::TryDoingSkill 0xABB960 adds 30 to entry +20, which holds action - 1
constexpr uint8_t kMobSkillMoveActionBase = 29;
// CMob::OnMove 0xAE8840 plays a skill for move actions 30 to 46
constexpr uint8_t kFirstMobSkillMoveAction = 30;
constexpr uint8_t kLastMobSkillMoveAction = 46;
// CMobTemplate +20 defaults the entry action to 1
constexpr int32_t kDefaultMobSkillEntryAction = 1;

// The u8 skill and level of LP 766 and the CP 641 target word
constexpr int32_t kMaxWireMobSkillValue = 0xFF;
constexpr uint32_t kTargetInfoByteMask = 0xFF;
constexpr uint32_t kTargetInfoLevelShift = 8;

constexpr int32_t kTargetMobTypeUnset = 0;
constexpr int32_t kTargetMobTypeSelf = 1;
constexpr int32_t kTargetMobTypeSummoner = 2;

constexpr int32_t kAreaForceAtCasterTargetType = 0;
constexpr int32_t kAreaForceAtTargetUserTargetType = 1;
constexpr std::string_view kMobSkillFieldScriptKey = "fieldScript";
constexpr std::string_view kMobSummonFixedPosKey = "fixedPos";
constexpr std::string_view kMobSummonFixedDirKey = "fixedDir";
constexpr int32_t kMobSummonFixedDirRight = 0;
constexpr int32_t kMobSummonFixedDirLeft = 1;
constexpr size_t kMobSummonFixedIndexChars = 8;

static_assert(kMobCallSkillSlotIndex >= constants::kMaxMobSkillSlots);

struct SkillStat {
  MobSkillId skill;
  MobStatFlag stat;
};

// The MobStat each self or area buff sets (CMob::OnStatSet 0xAEE890)
constexpr std::array kSkillStats{
    SkillStat{.skill = MobSkillId::kPowerUp, .stat = MobStatFlag::kPowerUp},
    SkillStat{.skill = MobSkillId::kMagicUp, .stat = MobStatFlag::kMagicUp},
    SkillStat{.skill = MobSkillId::kPGuardUp, .stat = MobStatFlag::kPGuardUp},
    SkillStat{.skill = MobSkillId::kMGuardUp, .stat = MobStatFlag::kMGuardUp},
    SkillStat{.skill = MobSkillId::kHaste, .stat = MobStatFlag::kSpeed},
    SkillStat{.skill = MobSkillId::kPowerUpM, .stat = MobStatFlag::kPowerUp},
    SkillStat{.skill = MobSkillId::kMagicUpM, .stat = MobStatFlag::kMagicUp},
    SkillStat{.skill = MobSkillId::kPGuardUpM, .stat = MobStatFlag::kPGuardUp},
    SkillStat{.skill = MobSkillId::kMGuardUpM, .stat = MobStatFlag::kMGuardUp},
    SkillStat{.skill = MobSkillId::kHasteM, .stat = MobStatFlag::kSpeed},
    SkillStat{.skill = MobSkillId::kPhysicalImmune,
              .stat = MobStatFlag::kPImmune},
    SkillStat{.skill = MobSkillId::kMagicImmune, .stat = MobStatFlag::kMImmune},
    SkillStat{.skill = MobSkillId::kHardSkin, .stat = MobStatFlag::kHardSkin},
    SkillStat{.skill = MobSkillId::kInvincible,
              .stat = MobStatFlag::kInvincible},
    SkillStat{.skill = MobSkillId::kPAD, .stat = MobStatFlag::kPAD},
    SkillStat{.skill = MobSkillId::kMAD, .stat = MobStatFlag::kMAD},
    SkillStat{.skill = MobSkillId::kPDR, .stat = MobStatFlag::kPDR},
    SkillStat{.skill = MobSkillId::kMDR, .stat = MobStatFlag::kMDR},
    SkillStat{.skill = MobSkillId::kACC, .stat = MobStatFlag::kACC},
    SkillStat{.skill = MobSkillId::kEVA, .stat = MobStatFlag::kEVA},
    SkillStat{.skill = MobSkillId::kSpeed, .stat = MobStatFlag::kSpeed},
    SkillStat{.skill = MobSkillId::kFixDamRBuff,
              .stat = MobStatFlag::kFixDamRBuff},
};

constexpr std::array kAreaStatSkills{
    MobSkillId::kPowerUpM,  MobSkillId::kMagicUpM, MobSkillId::kPGuardUpM,
    MobSkillId::kMGuardUpM, MobSkillId::kHasteM,
};

constexpr std::array kUserDiseaseSkills{
    MobSkillId::kUndead,
    MobSkillId::kSeal,
    MobSkillId::kDarkness,
    MobSkillId::kWeakness,
    MobSkillId::kStun,
    MobSkillId::kCurse,
    MobSkillId::kPoison,
    MobSkillId::kSlow,
    MobSkillId::kAttract,
    MobSkillId::kReverseInput,
    MobSkillId::kStopPortion,
    MobSkillId::kStopMotion,
    MobSkillId::kFear,
    MobSkillId::kFrozen,
    MobSkillId::kDispelItemOption,
    MobSkillId::kUserBomb,
    MobSkillId::kUserMorph,
    MobSkillId::kLapidification,
    MobSkillId::kDeathMark,
    MobSkillId::kSlowAttack,
    MobSkillId::kPainMark,
    MobSkillId::kVampDeath,
    MobSkillId::kMagnet,
    MobSkillId::kFireBomb,
    MobSkillId::kCapDebuffRed,
    MobSkillId::kCapDebuffBlue,
    MobSkillId::kVenomSnake,
    MobSkillId::kDazzle,
    MobSkillId::kDarkTornado,
    MobSkillId::kRestraint,
};

constexpr std::array kCounterSkills{
    MobSkillId::kPCounter,
    MobSkillId::kMCounter,
    MobSkillId::kPMCounter,
};

// A stopped or skill-sealed mob never casts (CMob::TryDoingSkill 0xABB960)
constexpr std::array kCastDisablingStats{
    MobStatFlag::kStun,
    MobStatFlag::kFreeze,
    MobStatFlag::kSealSkill,
    MobStatFlag::kExchangeAttack,
};

using Cts = stat::CharacterTemporaryStat;

// How a disease's n comes from its level data
enum class DiseaseValue : uint8_t {
  // x where the level has one, else 1
  kXOrOne,
  kOne,
  // x, and a level without one is not applied
  kX,
  kNonZeroX,
  // x in the low u16, which CUserLocal::Update 0x1526600 deals each tick
  kPoison,
  // 1, then 1 more per recast up to 2 (GetDeathMarkIncrease 0xD06780)
  kDeathMark,
  // 1 more per recast up to the level's count, the stacking inferred
  kPainMark,
  kLapidification,
  kVenomSnake,
  kStack,
};

struct DiseaseStat {
  MobSkillId skill;
  Cts stat;
  DiseaseValue value;
};

// The CTS each disease sets (CUser::OnTemporaryStatChanged 0x1480080)
constexpr std::array kDiseaseStats{
    DiseaseStat{.skill = MobSkillId::kUserBomb,
                .stat = Cts::kExplosion,
                .value = DiseaseValue::kX},
    DiseaseStat{.skill = MobSkillId::kDazzle,
                .stat = Cts::kAttract,
                .value = DiseaseValue::kOne},
    DiseaseStat{.skill = MobSkillId::kSeal,
                .stat = Cts::kSeal,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kDarkness,
                .stat = Cts::kDarkness,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kWeakness,
                .stat = Cts::kWeakness,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kStun,
                .stat = Cts::kStun,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kCurse,
                .stat = Cts::kCurse,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kPoison,
                .stat = Cts::kPoison,
                .value = DiseaseValue::kPoison},
    DiseaseStat{.skill = MobSkillId::kSlow,
                .stat = Cts::kSlow,
                .value = DiseaseValue::kX},
    DiseaseStat{.skill = MobSkillId::kAttract,
                .stat = Cts::kAttract,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kReverseInput,
                .stat = Cts::kReverseInput,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kStopPortion,
                .stat = Cts::kStopPortion,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kStopMotion,
                .stat = Cts::kStopMotion,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kFear,
                .stat = Cts::kFear,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kFrozen,
                .stat = Cts::kFrozen,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kDispelItemOption,
                .stat = Cts::kDispelItemOption,
                .value = DiseaseValue::kOne},
    DiseaseStat{.skill = MobSkillId::kUserMorph,
                .stat = Cts::kMorph,
                .value = DiseaseValue::kX},
    DiseaseStat{.skill = MobSkillId::kUserBomb,
                .stat = Cts::kExplosion,
                .value = DiseaseValue::kOne},
    DiseaseStat{.skill = MobSkillId::kDarkTornado,
                .stat = Cts::kDarkTornado,
                .value = DiseaseValue::kX},
    DiseaseStat{.skill = MobSkillId::kDeathMark,
                .stat = Cts::kDeathMark,
                .value = DiseaseValue::kDeathMark},
    DiseaseStat{.skill = MobSkillId::kSlowAttack,
                .stat = Cts::kSlowAttack,
                .value = DiseaseValue::kXOrOne},
    DiseaseStat{.skill = MobSkillId::kPainMark,
                .stat = Cts::kPainMark,
                .value = DiseaseValue::kPainMark},
    DiseaseStat{.skill = MobSkillId::kUndead,
                .stat = Cts::kUndead,
                .value = DiseaseValue::kNonZeroX},
    DiseaseStat{.skill = MobSkillId::kLapidification,
                .stat = Cts::kLapidification,
                .value = DiseaseValue::kLapidification},
    DiseaseStat{.skill = MobSkillId::kVenomSnake,
                .stat = Cts::kVenomSnake,
                .value = DiseaseValue::kVenomSnake},
    DiseaseStat{.skill = MobSkillId::kFireBomb,
                .stat = Cts::kFireBomb,
                .value = DiseaseValue::kStack},
    DiseaseStat{.skill = MobSkillId::kCapDebuffRed,
                .stat = Cts::kCapDebuff,
                .value = DiseaseValue::kX},
    DiseaseStat{.skill = MobSkillId::kCapDebuffBlue,
                .stat = Cts::kCapDebuff,
                .value = DiseaseValue::kX},
    DiseaseStat{.skill = MobSkillId::kRestraint,
                .stat = Cts::kStun,
                .value = DiseaseValue::kOne},
};

constexpr std::array kCapDebuffDiseaseSkills{
    MobSkillId::kCapDebuffRed,
    MobSkillId::kCapDebuffBlue,
};

constexpr std::array kCasterBoundDiseaseSkills{
    MobSkillId::kVampDeath,
    MobSkillId::kMagnet,
};

// Their stat alone does nothing: an encounter runs the explosion and the pull
constexpr std::array kEncounterDiseaseSkills{
    MobSkillId::kUserBomb,
    MobSkillId::kDazzle,
};

constexpr std::array kEncounterEffectSkills{
    MobSkillId::kDebuffArea,         MobSkillId::kBounceAttack,
    MobSkillId::kDelayedAreaLaunch,  MobSkillId::kPullArea,
    MobSkillId::kLaserControl,       MobSkillId::kUnknownMobSkill229,
    MobSkillId::kSequencedAreaStrike,
};

std::vector<int32_t>& EncounterDiseases() {
  static std::vector<int32_t> reasons;
  return reasons;
}

constexpr int32_t kVampDeathActive = 1;
constexpr uint32_t kReturnTeleportXShift = 16;
constexpr std::string_view kMobSummonExceptRangeKey = "exceptRange";

// GetDeathMarkIncrease 0xD06780 reads x at n 1 and y at n 2, nothing past it
constexpr int32_t kMaxDeathMarkStack = 2;
// The Poison n CUserLocal::Update deals is its low u16
constexpr int32_t kPoisonValueMask = 0xFFFF;
constexpr std::string_view kMobPoisonOptionKey = "option_poison";
constexpr std::string_view kMobPoisonKillKey = "kill";
constexpr std::string_view kMobPoisonDamageTypeKey = "damageType";
constexpr std::string_view kMobPoisonDamageValueKey = "damageValue";
constexpr std::string_view kMobPoisonFixRateType = "fixRate";
constexpr int32_t kMobSkillReasonSkillMask = 0xFFFF;
constexpr int32_t kMobSkillReasonLevelShift = 16;
// Distinct attack disease ids the startup coverage log lists
constexpr size_t kDiseaseCoverageIds = 32;
// Distinct missing MobSkill.img levels the startup coverage log lists
constexpr size_t kMissingLevelCoverageIds = 32;
constexpr size_t kMobSkillTableSize = 256;

struct MissingMobSkillLevel {
  int32_t skill = 0;
  int32_t level = 0;
  int32_t first_template = 0;
  size_t templates = 0;
};

constexpr std::array<int8_t, kMobSkillTableSize> kDiseaseStatIndex = [] {
  std::array<int8_t, kMobSkillTableSize> table{};
  table.fill(-1);
  for (size_t i = 0; i < kDiseaseStats.size(); ++i) {
    const int32_t id = MobSkillIdValue(kDiseaseStats[i].skill);
    if (id >= 0 && std::cmp_less(id, kMobSkillTableSize) && table[id] < 0) {
      table[id] = static_cast<int8_t>(i);
    }
  }
  return table;
}();

constexpr std::array<int8_t, kMobSkillTableSize> kSkillStatIndex = [] {
  std::array<int8_t, kMobSkillTableSize> table{};
  table.fill(-1);
  for (size_t i = 0; i < kSkillStats.size(); ++i) {
    const int32_t id = MobSkillIdValue(kSkillStats[i].skill);
    if (id >= 0 && std::cmp_less(id, kMobSkillTableSize) && table[id] < 0) {
      table[id] = static_cast<int8_t>(i);
    }
  }
  return table;
}();

constexpr std::array<MobSkillFamily, kMobSkillTableSize> kMobSkillFamilies =
    [] {
      std::array<MobSkillFamily, kMobSkillTableSize> table{};
      table.fill(MobSkillFamily::kUnsupported);
      const auto set_all = [&](const auto& list, const MobSkillFamily family) {
        for (const MobSkillId id : list) {
          table[static_cast<size_t>(MobSkillIdValue(id))] = family;
        }
      };
      for (const SkillStat& entry : kSkillStats) {
        table[static_cast<size_t>(MobSkillIdValue(entry.skill))] =
            MobSkillFamily::kMobStat;
      }
      set_all(kAreaStatSkills, MobSkillFamily::kMobStatArea);
      set_all(kCounterSkills, MobSkillFamily::kCounter);
      set_all(kUserDiseaseSkills, MobSkillFamily::kUserDisease);
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kHealM))] =
          MobSkillFamily::kHeal;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kDispel))] =
          MobSkillFamily::kDispel;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kBanMap))] =
          MobSkillFamily::kBanMap;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kUserSkillCall))] =
          MobSkillFamily::kUserSkillCall;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kSummon))] =
          MobSkillFamily::kSummon;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kSummon2))] =
          MobSkillFamily::kSummon;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kTeleport))] =
          MobSkillFamily::kTeleport;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kAreaPoison))] =
          MobSkillFamily::kAreaPoison;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kMobConsume))] =
          MobSkillFamily::kMobConsume;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kDamage))] =
          MobSkillFamily::kScreenDamage;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kAreaForce))] =
          MobSkillFamily::kAreaForce;
      table[static_cast<size_t>(MobSkillIdValue(
          MobSkillId::kSpaceTimeCollapse))] = MobSkillFamily::kScriptedOnly;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kAreaTimeZone))] =
          MobSkillFamily::kAreaTimeZone;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kReturnTeleport))] =
          MobSkillFamily::kReturnTeleport;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kCureFireBomb))] =
          MobSkillFamily::kCureFireBomb;
      table[static_cast<size_t>(MobSkillIdValue(MobSkillId::kLaser))] =
          MobSkillFamily::kLaser;
      set_all(kEncounterEffectSkills, MobSkillFamily::kEncounterEffect);
      return table;
    }();

[[nodiscard]] const DiseaseStat* FindDiseaseStat(const int32_t skill) {
  if (skill < 0 || std::cmp_greater_equal(skill, kMobSkillTableSize)) {
    return nullptr;
  }
  const int8_t index = kDiseaseStatIndex[static_cast<size_t>(skill)];
  return index < 0
             ? nullptr
             : &kDiseaseStats[static_cast<size_t>(static_cast<uint8_t>(index))];
}

// The n of a disease level, nullopt when the level cannot set one
[[nodiscard]] std::optional<int32_t> DiseaseBaseValue(
    const DiseaseStat& disease, const wz::MobSkillLevelData& data) {
  switch (disease.value) {
    case DiseaseValue::kXOrOne:
      return data.x != 0 ? data.x : 1;
    case DiseaseValue::kOne:
    case DiseaseValue::kDeathMark:
    case DiseaseValue::kPainMark:
    case DiseaseValue::kLapidification:
      return 1;
    case DiseaseValue::kVenomSnake:
      return data.y > 0 ? std::optional<int32_t>(1) : std::nullopt;
    case DiseaseValue::kStack:
      return data.y > 0 && data.limit > 0
                 ? std::optional<int32_t>(std::min(data.y, data.limit))
                 : std::nullopt;
    case DiseaseValue::kX:
      return data.x > 0 ? std::optional<int32_t>(data.x) : std::nullopt;
    case DiseaseValue::kNonZeroX:
      return data.x != 0 ? std::optional<int32_t>(data.x) : std::nullopt;
    case DiseaseValue::kPoison:
      return data.x > 0 ? std::optional<int32_t>(data.x & kPoisonValueMask)
                        : std::nullopt;
  }
  return std::nullopt;
}

[[nodiscard]] int32_t DiseaseStackCap(const DiseaseStat& disease,
                                      const wz::MobSkillLevelData& data) {
  if (disease.value == DiseaseValue::kDeathMark) {
    return kMaxDeathMarkStack;
  }
  if (disease.value == DiseaseValue::kStack) {
    return std::max(data.limit, 1);
  }
  return std::max(data.count, 1);
}

[[nodiscard]] bool IsAnyOf(const int32_t skill,
                           const std::span<const MobSkillId> skills) {
  return std::ranges::any_of(skills, [&](const MobSkillId id) {
    return MobSkillIdValue(id) == skill;
  });
}

[[nodiscard]] int64_t GetVampDeathTimeMillis(
    const wz::MobSkillLevelData& data) {
  return int64_t{data.time} * util::kMillisPerSecond;
}

[[nodiscard]] bool FitsRemoteVampDeathGauge(const wz::MobSkillLevelData& data) {
  const int64_t millis = GetVampDeathTimeMillis(data);
  return millis > 0 && millis <= constants::kMaxVampDeathGaugeMillis;
}

[[nodiscard]] int32_t GetVampDeathGaugeMillis(
    const wz::MobSkillLevelData& data) {
  return static_cast<int32_t>(std::clamp<int64_t>(
      GetVampDeathTimeMillis(data), 0, constants::kMaxVampDeathGaugeMillis));
}

[[nodiscard]] bool IsCasterBoundDiseaseLevelUsable(
    const int32_t skill, const wz::MobSkillLevelData& data) {
  if (skill == MobSkillIdValue(MobSkillId::kVampDeath)) {
    return FitsRemoteVampDeathGauge(data) &&
           wz::MobInfo::Get().GetMobTemplate(data.z) != nullptr;
  }
  return data.time > 0 && data.x > 0;
}

[[nodiscard]] bool IsBuiltFamily(const MobSkillFamily family) {
  return family != MobSkillFamily::kUnsupported;
}

[[nodiscard]] bool IsAreaPoisonLevelUsable(const wz::MobSkillLevelData& data) {
  return data.lt.x < data.rb.x && data.lt.y < data.rb.y && data.time > 0 &&
         data.x > 0;
}

[[nodiscard]] bool IsAreaTimeZoneLevelUsable(
    const wz::MobSkillLevelData& data) {
  return data.lt.x < data.rb.x && data.lt.y < data.rb.y && data.time > 0;
}

[[nodiscard]] bool IsScreenDamageLevelUsable(
    const wz::MobSkillLevelData& data) {
  return data.lt.x < data.rb.x && data.lt.y < data.rb.y &&
         (data.x > 0 || data.fix_dam_r > 0);
}

[[nodiscard]] bool NeedsFieldTeleportPoints(const int32_t skill,
                                            const wz::MobSkillLevelData& data) {
  return GetMobSkillFamily(skill) == MobSkillFamily::kTeleport && data.x > 0 &&
         IsMobTeleportFieldPointType(static_cast<uint32_t>(data.x));
}

[[nodiscard]] bool NeedsIndexedTeleportPoint(
    const int32_t skill, const wz::MobSkillLevelData& data) {
  return GetMobSkillFamily(skill) == MobSkillFamily::kTeleport && data.x > 0 &&
         IsMobTeleportIndexedPointType(static_cast<uint32_t>(data.x));
}

[[nodiscard]] bool IsCounterLevelEmpty(const wz::MobSkillLevelData& data) {
  return data.x == 0 && data.time == 0;
}

[[nodiscard]] bool IsPlainSeduceDazzleLevel(const wz::MobSkillLevelData& data) {
  return data.boss_heal == 0 && data.after_effect == 0 && data.x > 0;
}

[[nodiscard]] bool NeedsUserTarget(const MobSkillFamily family) {
  return family == MobSkillFamily::kUserDisease ||
         family == MobSkillFamily::kDispel ||
         family == MobSkillFamily::kBanMap ||
         family == MobSkillFamily::kScreenDamage ||
         family == MobSkillFamily::kReturnTeleport ||
         family == MobSkillFamily::kUserSkillCall;
}

[[nodiscard]] std::chrono::milliseconds Seconds(const int32_t seconds) {
  return std::chrono::seconds(std::max(seconds, 0));
}

[[nodiscard]] std::chrono::milliseconds Millis(const int32_t millis) {
  return std::chrono::milliseconds(std::max(millis, 0));
}

[[nodiscard]] MobStatClock::time_point MobSkillSlotReadyAt(
    const wz::MobSkillLevelData& data, const MobStatClock::time_point from) {
  return from + Seconds(data.GetInterval()) - constants::kMobSkillCastSlack;
}

[[nodiscard]] bool StartsOnCooldownAtSpawn(const int32_t skill) {
  return skill == MobSkillIdValue(MobSkillId::kBanMap);
}

[[nodiscard]] MobRect SkillRect(const wz::MobSkillLevelData& data) {
  return MobRect{.left = data.lt.x,
                 .top = data.lt.y,
                 .right = data.rb.x,
                 .bottom = data.rb.y};
}

[[nodiscard]] int32_t PickSummonXInRect(const MobRect& rect,
                                        const int32_t caster_x,
                                        util::Rng* rng) {
  if (rect.left < rect.right && rng != nullptr) {
    return rng->NextInt(rect.left, rect.right);
  }
  return caster_x;
}

[[nodiscard]] int32_t PickSummonYInRect(const MobRect& rect,
                                        const int32_t caster_y,
                                        util::Rng* rng) {
  if (rect.top < rect.bottom && rng != nullptr) {
    return rng->NextInt(rect.top, rect.bottom);
  }
  return caster_y;
}

[[nodiscard]] int32_t PickSummonXOutsideExceptRange(const MobRect& rect,
                                                    const int32_t caster_x,
                                                    const int32_t except_range,
                                                    util::Rng* rng) {
  const MobRect left_band{
      .left = rect.left,
      .top = rect.top,
      .right = std::min(rect.right, caster_x - except_range - 1),
      .bottom = rect.bottom};
  const MobRect right_band{
      .left = std::max(rect.left, caster_x + except_range + 1),
      .top = rect.top,
      .right = rect.right,
      .bottom = rect.bottom};
  const bool left_open = left_band.left <= left_band.right;
  const bool right_open = right_band.left <= right_band.right;
  if (!left_open && !right_open) {
    return caster_x + (rng != nullptr && rng->NextInt(0, 1) == 0
                           ? -except_range - 1
                           : except_range + 1);
  }
  const bool pick_left =
      left_open && (!right_open || rng == nullptr || rng->NextInt(0, 1) == 0);
  const MobRect& band = pick_left ? left_band : right_band;
  return rng != nullptr && band.left < band.right
             ? rng->NextInt(band.left, band.right)
             : band.left;
}

[[nodiscard]] bool TargetsMobSummoner(const int32_t skill,
                                      const wz::MobSkillLevelData& data) {
  return skill == MobSkillIdValue(MobSkillId::kInvincible) &&
         data.target_mob_type == kTargetMobTypeSummoner;
}

[[nodiscard]] bool HasLiveSummonerInReach(const Mob& mob,
                                          const MobBehaviorContext& context,
                                          const wz::MobSkillLevelData& data) {
  if (mob.summoner() == 0) {
    return false;
  }
  const std::optional<MobView> summoner = context.GetMob(mob.summoner());
  return summoner.has_value() && summoner->alive &&
         MakeMobSkillRect(data, mob.x(), mob.y(), mob.facing_left())
             .Contains(summoner->x, summoner->y);
}

[[nodiscard]] size_t GetMobSummonCastSize(const wz::MobSkillLevelData& data) {
  const size_t listed = data.summon_group_count > 0 ? 1 : data.summons.size();
  return std::min(listed, constants::kMaxMobSkillPlanSummons);
}

[[nodiscard]] int32_t PickMobSummonGroupMember(
    const wz::MobSkillLevelData& data, const size_t cast_number) {
  const size_t group_count =
      std::min(data.summon_group_count, data.summon_groups.size());
  if (group_count == 0 || data.summon_groups[0].empty()) {
    return 0;
  }
  const size_t cycle = data.summon_groups[0].size();
  const std::span<const int32_t> group =
      data.summon_groups[(cast_number / cycle) % group_count];
  if (group.empty()) {
    return 0;
  }
  return group[(cast_number % cycle) % group.size()];
}

[[nodiscard]] size_t GetMobSummonGroupMemberCount(
    const wz::MobSkillLevelData& data) {
  const size_t group_count =
      std::min(data.summon_group_count, data.summon_groups.size());
  size_t members = 0;
  for (const std::span<const int32_t> group :
       std::span(data.summon_groups).first(group_count)) {
    members += group.size();
  }
  return members;
}

// One usable slot of the WZ picker, ranked by doFirst then priority
struct Candidate {
  uint8_t slot = 0;
  bool do_first = false;
  int32_t priority = 0;
};

[[nodiscard]] bool RanksAbove(const Candidate& left, const Candidate& right) {
  if (left.do_first != right.do_first) {
    return left.do_first;
  }
  return left.priority > right.priority;
}

[[nodiscard]] bool RanksEqual(const Candidate& left, const Candidate& right) {
  return left.do_first == right.do_first && left.priority == right.priority;
}

[[nodiscard]] bool HasMobConsumeTargetInReach(
    const Mob& mob, const MobBehaviorContext& context,
    const wz::MobSkillLevelData& data) {
  const MobRect reach =
      MakeMobSkillRect(data, mob.x(), mob.y(), mob.facing_left());
  std::array<uint32_t, kMaxMobConsumeTargets> found{};
  for (const int32_t template_id : data.summons) {
    const size_t count = context.FindMobs(template_id, found);
    for (const uint32_t object_id : std::span(found).first(count)) {
      if (object_id == mob.object_id()) {
        continue;
      }
      const std::optional<MobView> target = context.GetMob(object_id);
      if (target.has_value() && target->alive &&
          reach.Contains(target->x, target->y)) {
        return true;
      }
    }
  }
  return false;
}

constexpr uint8_t kMetaUsable = 1U << 0U;
constexpr uint8_t kMetaFieldScript = 1U << 1U;
constexpr uint8_t kMetaNeedsUserTarget = 1U << 2U;
constexpr uint8_t kMetaNeedsTeleportPoints = 1U << 3U;
constexpr uint8_t kMetaTargetAggro = 1U << 4U;
constexpr uint8_t kMetaIsEncounterDisease = 1U << 5U;
constexpr uint8_t kMetaTargetsSummoner = 1U << 6U;
constexpr uint8_t kMetaNeedsIndexedTeleportPoint = 1U << 7U;

struct MobSkillLevelMeta {
  const wz::MobSkillLevelData* data = nullptr;
  int32_t summon_effect = kNoSummonEffect;
  int32_t except_range = 0;
  MobSkillFamily family = MobSkillFamily::kUnsupported;
  uint8_t flags = 0;
  MobRect target_rect{};
};

struct MobSkillMetaTable {
  std::array<std::vector<MobSkillLevelMeta>, kMobSkillTableSize> by_skill;
};

[[nodiscard]] MobSkillMetaTable BuildMobSkillMetaTable(
    const wz::SkillInfo& info) {
  MobSkillMetaTable table;
  for (const wz::MobSkillEntry& entry : info.mob_skills()) {
    const int32_t skill = entry.skill_id();
    if (skill <= 0 || skill > kMaxWireMobSkillValue) {
      continue;
    }
    const std::span<const wz::MobSkillLevelData> levels = entry.levels();
    const size_t count = std::min<size_t>(
        levels.size(), static_cast<size_t>(kMaxWireMobSkillValue));
    auto& slots = table.by_skill[static_cast<size_t>(skill)];
    slots.resize(count + 1);
    const MobSkillFamily family = GetMobSkillFamily(skill);
    const bool encounter_disease = IsAnyOf(skill, kEncounterDiseaseSkills);
    const bool needs_user = NeedsUserTarget(family);
    for (size_t level = 1; level <= count; ++level) {
      const wz::MobSkillLevelData& data = levels[level - 1];
      uint8_t flags = 0;
      if (IsMobSkillLevelUsable(skill, data)) {
        flags |= kMetaUsable;
      }
      if (IsFieldScriptMobSkillLevel(data)) {
        flags |= kMetaFieldScript;
      }
      if (needs_user) {
        flags |= kMetaNeedsUserTarget;
      }
      if (NeedsFieldTeleportPoints(skill, data)) {
        flags |= kMetaNeedsTeleportPoints;
      }
      if (NeedsIndexedTeleportPoint(skill, data)) {
        flags |= kMetaNeedsIndexedTeleportPoint;
      }
      if (GetMobSkillTargetAggro(data)) {
        flags |= kMetaTargetAggro;
      }
      if (encounter_disease) {
        flags |= kMetaIsEncounterDisease;
      }
      if (TargetsMobSummoner(skill, data)) {
        flags |= kMetaTargetsSummoner;
      }
      slots[level] =
          MobSkillLevelMeta{.data = &data,
                            .summon_effect = GetMobSummonEffect(data),
                            .except_range = GetMobSummonExceptRange(data),
                            .family = family,
                            .flags = flags,
                            .target_rect = MobSkillTargetRect(skill, data)};
    }
  }
  return table;
}

[[nodiscard]] const MobSkillLevelMeta* LookupMobSkillMeta(const int32_t skill,
                                                          const int32_t level) {
  if (skill <= 0 || skill > kMaxWireMobSkillValue || level <= 0 ||
      level > kMaxWireMobSkillValue) {
    return nullptr;
  }
  const wz::SkillInfo& info = wz::SkillInfo::Get();
  if (info.mob_skills().empty()) {
    return nullptr;
  }
  static const MobSkillMetaTable table = BuildMobSkillMetaTable(info);
  const auto& levels = table.by_skill[static_cast<size_t>(skill)];
  if (static_cast<size_t>(level) >= levels.size()) {
    return nullptr;
  }
  const MobSkillLevelMeta& meta = levels[static_cast<size_t>(level)];
  return meta.data != nullptr ? &meta : nullptr;
}

[[nodiscard]] const MobSkillLevelMeta* LookupCommandableMeta(
    const wz::MobSkillInfo& entry, const bool scripted) {
  const MobSkillLevelMeta* meta = LookupMobSkillMeta(entry.skill, entry.level);
  if (meta == nullptr || (meta->flags & kMetaUsable) == 0) {
    return nullptr;
  }
  if ((meta->flags & kMetaIsEncounterDisease) != 0 &&
      !IsEncounterDisease(entry.skill, entry.level)) {
    return nullptr;
  }
  if (!scripted && (meta->flags & kMetaFieldScript) != 0) {
    return nullptr;
  }
  return meta;
}

[[nodiscard]] int64_t EffectiveMobSummonLimit(
    const Mob& caster, const size_t slot, const wz::MobSkillLevelData& data) {
  const int64_t level_limit = GetMobSummonLimit(data);
  if (slot >= constants::kMaxMobSkillSlots) {
    return level_limit;
  }
  const int32_t override_limit = caster.skill_state().summon_limit(slot);
  return override_limit > 0 ? std::min<int64_t>(level_limit, override_limit)
                            : level_limit;
}

[[nodiscard]] bool PassesWzGates(const Mob& mob, MobBehaviorContext& context,
                                 const MobSkillPickContext& pick,
                                 const size_t index,
                                 const wz::MobSkillInfo& entry,
                                 const MobSkillLevelMeta& meta) {
  const wz::MobSkillLevelData& data = *meta.data;
  const bool after_dead = entry.after_dead != 0;
  if (entry.only_fsm != 0 || entry.only_other_skill != 0 ||
      after_dead != (pick.reason == MobSkillPickReason::kAfterDead)) {
    return false;
  }
  const MobSkillState& state = mob.skill_state();
  if (pick.now < state.next_use(index) || pick.now < state.forbid_until() ||
      pick.now < state.after_delay_until()) {
    return false;
  }
  const int32_t hp_below = data.GetHpBelow();
  if (hp_below != 0 && std::cmp_greater(mob.hp_percent(), hp_below)) {
    return false;
  }
  if (!state.hp_window(index).Holds(mob.hp(), mob.max_hp())) {
    return false;
  }
  if (entry.use_limit > 0 &&
      std::cmp_greater_equal(state.uses(index), entry.use_limit)) {
    return false;
  }
  if (entry.pre_skill_count > 0) {
    const auto pre = static_cast<size_t>(entry.pre_skill_index);
    if (entry.pre_skill_index < 0 || pre >= constants::kMaxMobSkillSlots ||
        std::cmp_less(state.uses(pre), entry.pre_skill_count)) {
      return false;
    }
  }
  if (data.mp_con > mob.mp()) {
    return false;
  }
  const MobSkillFamily family = meta.family;
  const bool once_spent = data.summon_once != 0 && state.used_once(index);
  if (family == MobSkillFamily::kSummon) {
    const bool group_pass_done =
        data.summon_group_count > 0 &&
        std::cmp_greater_equal(state.uses(index),
                               GetMobSummonGroupMemberCount(data));
    const size_t counted = CountMobSkillLevelSummons(
        data, [&context](const std::span<const int32_t> templates) {
          return context.CountSummoned(templates);
        });
    const int64_t room = EffectiveMobSummonLimit(mob, index, data) -
                         static_cast<int64_t>(counted);
    if (once_spent || group_pass_done || room <= 0 ||
        (data.summon_once != 0 &&
         std::cmp_less(room, GetMobSummonCastSize(data)))) {
      return false;
    }
  }
  if ((meta.flags & kMetaTargetsSummoner) != 0 &&
      !HasLiveSummonerInReach(mob, context, data)) {
    return false;
  }
  if (family == MobSkillFamily::kScreenDamage && once_spent) {
    return false;
  }
  if (family == MobSkillFamily::kLaser && mob.laser().has_value()) {
    return false;
  }
  if (family == MobSkillFamily::kEncounterEffect &&
      !pick.field_runs_encounter) {
    return false;
  }
  if ((meta.flags & kMetaNeedsTeleportPoints) != 0 &&
      !pick.field_has_teleport_points) {
    return false;
  }
  if ((meta.flags & kMetaNeedsIndexedTeleportPoint) != 0 &&
      (data.y < 0 || !std::cmp_less(data.y, pick.field_teleport_point_count))) {
    util::LogDebug(
        "[MobSkill] Field {} mob {} ({}) skips teleport {}/{}: no mobTeleport "
        "point {}",
        context.field_id(), mob.object_id(), mob.template_id(), entry.skill,
        entry.level, data.y);
    return false;
  }
  if (family == MobSkillFamily::kMobConsume &&
      ((data.limit > 0 &&
        std::cmp_greater_equal(state.uses(index), data.limit)) ||
       !HasMobConsumeTargetInReach(mob, context, data))) {
    return false;
  }
  if ((meta.flags & kMetaNeedsUserTarget) != 0) {
    std::array<uint32_t, constants::kMaxMobBehaviorTargets> users{};
    if (context.UsersInRect(meta.target_rect, users) == 0) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool CanStartWzCastingBar(const Mob& mob, const size_t index,
                                        const MobStatClock::time_point now) {
  return mob.behavior() == nullptr && mob.casting_bar().ReadyToStart(now) &&
         !IsMobSkillCastDisabled(mob) &&
         PlanMobCastingBar(mob.mob_template(), index).has_value();
}

constexpr size_t kBalogDisableHiddenExtra = 1;

[[nodiscard]] bool IsMobHeldPassiveByClient(const Mob& mob) {
  if (const MobTemporaryStatEntry* balog_disable =
          mob.GetTemporaryStat(MobStatFlag::kBalogDisable)) {
    return balog_disable->extra[kBalogDisableHiddenExtra] != 0;
  }
  return mob.mob_template().disable() != 0;
}

struct MobSummonFixedPoint {
  int32_t x = 0;
  int32_t y = 0;
  std::optional<bool> facing_left;
};

[[nodiscard]] std::optional<MobSummonFixedPoint> FindMobSummonFixedPoint(
    const wz::MobSkillLevelData& data, const size_t index) {
  std::array<char, kMobSummonFixedIndexChars> digits{};
  const auto [end, error] =
      std::to_chars(digits.data(), digits.data() + digits.size(), index);
  if (error != std::errc{}) {
    return std::nullopt;
  }
  const std::string_view name(digits.data(), end);
  const wz::WzProperty position = data.property[kMobSummonFixedPosKey][name];
  if (!position || position.type() != wz::WzNodeType::kVector) {
    return std::nullopt;
  }
  const wz::WzVector point = position.GetVector();
  MobSummonFixedPoint fixed{.x = point.x, .y = point.y, .facing_left = {}};
  const wz::WzProperty direction = data.property[kMobSummonFixedDirKey][name];
  if (direction) {
    const int32_t dir = direction.GetInt(kMobSummonFixedDirRight);
    if (dir == kMobSummonFixedDirLeft || dir == kMobSummonFixedDirRight) {
      fixed.facing_left = dir == kMobSummonFixedDirLeft;
    }
  }
  return fixed;
}

}  // namespace

MobSkillFamily GetMobSkillFamily(const int32_t skill) {
  if (skill < 0 || std::cmp_greater_equal(skill, kMobSkillTableSize)) {
    return MobSkillFamily::kUnsupported;
  }
  return kMobSkillFamilies[static_cast<size_t>(skill)];
}

std::string_view MobSkillFamilyName(const MobSkillFamily family) {
  switch (family) {
    case MobSkillFamily::kMobStat:
      return "mob stat";
    case MobSkillFamily::kMobStatArea:
      return "mob stat area";
    case MobSkillFamily::kHeal:
      return "heal";
    case MobSkillFamily::kCounter:
      return "counter";
    case MobSkillFamily::kUserDisease:
      return "user disease";
    case MobSkillFamily::kDispel:
      return "dispel";
    case MobSkillFamily::kBanMap:
      return "ban map";
    case MobSkillFamily::kSummon:
      return "summon";
    case MobSkillFamily::kTeleport:
      return "teleport";
    case MobSkillFamily::kAreaPoison:
      return "area poison";
    case MobSkillFamily::kMobConsume:
      return "mob consume";
    case MobSkillFamily::kScreenDamage:
      return "screen damage";
    case MobSkillFamily::kAreaForce:
      return "area force";
    case MobSkillFamily::kScriptedOnly:
      return "scripted only";
    case MobSkillFamily::kAreaTimeZone:
      return "area time zone";
    case MobSkillFamily::kReturnTeleport:
      return "return teleport";
    case MobSkillFamily::kCureFireBomb:
      return "cure fire bomb";
    case MobSkillFamily::kUserSkillCall:
      return "user skill call";
    case MobSkillFamily::kLaser:
      return "laser";
    case MobSkillFamily::kEncounterEffect:
      return "encounter effect";
    case MobSkillFamily::kUnsupported:
      break;
  }
  return "unsupported";
}

std::optional<MobStatFlag> GetMobSkillStat(const int32_t skill) {
  if (skill < 0 || std::cmp_greater_equal(skill, kMobSkillTableSize)) {
    return std::nullopt;
  }
  const int8_t index = kSkillStatIndex[static_cast<size_t>(skill)];
  if (index < 0) {
    return std::nullopt;
  }
  return kSkillStats[static_cast<size_t>(static_cast<uint8_t>(index))].stat;
}

bool IsMobSkillLevelUsable(const int32_t skill,
                           const wz::MobSkillLevelData& data) {
  constexpr int32_t kMaxStatSeconds =
      std::numeric_limits<int32_t>::max() / util::kMillisPerSecond32;
  if (skill == MobSkillIdValue(MobSkillId::kDazzle)) {
    return IsPlainSeduceDazzleLevel(data) ||
           (data.after_effect > 0 && data.after_effect <= kMaxStatSeconds &&
            data.boss_heal > 0 && data.boss_heal <= util::kPercent32);
  }
  if (skill == MobSkillIdValue(MobSkillId::kUserBomb)) {
    return data.time > 0 && data.time <= kMaxStatSeconds &&
           data.bomb_time > 0 && data.fix_dam_r_bt > 0 &&
           data.fix_dam_r_bt <= util::kPercent32 &&
           data.bomb_lt.x < data.bomb_rb.x && data.bomb_lt.y < data.bomb_rb.y &&
           data.y > 0;
  }
  const MobSkillFamily family = GetMobSkillFamily(skill);
  if (!IsBuiltFamily(family) || family == MobSkillFamily::kCureFireBomb) {
    return false;
  }
  if (family == MobSkillFamily::kLaser ||
      family == MobSkillFamily::kEncounterEffect) {
    return true;
  }
  if (family == MobSkillFamily::kUserSkillCall) {
    // x and y name the disease level the cast puts on the users it picks
    const wz::MobSkillLevelData* called =
        GetMobSkillFamily(data.x) == MobSkillFamily::kUserDisease
            ? wz::SkillInfo::Get().GetMobSkillLevelData(data.x, data.y)
            : nullptr;
    return called != nullptr && data.lt.x < data.rb.x &&
           data.lt.y < data.rb.y && IsMobSkillLevelUsable(data.x, *called);
  }
  if (family == MobSkillFamily::kMobStat ||
      family == MobSkillFamily::kMobStatArea) {
    const std::optional<MobStatFlag> stat = GetMobSkillStat(skill);
    if (!stat.has_value() || !IsSupportedMobTemporaryStat(*stat)) {
      return false;
    }
  }
  if (family == MobSkillFamily::kUserDisease && IsCasterBoundDisease(skill)) {
    return IsCasterBoundDiseaseLevelUsable(skill, data);
  }
  if (family == MobSkillFamily::kUserDisease) {
    const DiseaseStat* disease = FindDiseaseStat(skill);
    return disease != nullptr && data.time > 0 &&
           stat::IsSupportedTemporaryStat(disease->stat) &&
           DiseaseBaseValue(*disease, data).has_value();
  }
  // A 129 level with fieldScript runs a field script, which is not traced
  if (family == MobSkillFamily::kBanMap) {
    return data.property["fieldScript"].GetInt(0) == 0;
  }
  if (family == MobSkillFamily::kSummon) {
    return !data.summons.empty() || data.summon_group_count > 0;
  }
  if (family == MobSkillFamily::kTeleport) {
    return IsMobTeleportLevelUsable(data);
  }
  if (family == MobSkillFamily::kAreaPoison) {
    return IsAreaPoisonLevelUsable(data);
  }
  if (family == MobSkillFamily::kMobConsume) {
    return !data.summons.empty() && data.x > 0;
  }
  if (family == MobSkillFamily::kScreenDamage) {
    return IsScreenDamageLevelUsable(data);
  }
  if (family == MobSkillFamily::kAreaForce) {
    return IsMobAreaForceLevelUsable(data);
  }
  if (family == MobSkillFamily::kScriptedOnly) {
    return IsFieldScriptMobSkillLevel(data);
  }
  if (family == MobSkillFamily::kAreaTimeZone) {
    return IsAreaTimeZoneLevelUsable(data);
  }
  if (family == MobSkillFamily::kReturnTeleport) {
    return data.lt.x < data.rb.x && data.lt.y < data.rb.y && data.time > 0 &&
           data.time <= kMaxStatSeconds &&
           stat::IsSupportedTemporaryStat(Cts::kReturnTeleport);
  }
  if (family == MobSkillFamily::kCounter) {
    return !IsCounterLevelEmpty(data);
  }
  return skill != MobSkillIdValue(MobSkillId::kInvincible) ||
         data.target_mob_type == kTargetMobTypeUnset ||
         data.target_mob_type == kTargetMobTypeSelf ||
         data.target_mob_type == kTargetMobTypeSummoner;
}

int32_t GetMobSummonLimit(const wz::MobSkillLevelData& data) {
  return data.limit > 0 ? data.limit : constants::kDefaultMobSummonLimit;
}

size_t CountMobSkillLevelSummons(
    const wz::MobSkillLevelData& data,
    const util::FunctionRef<size_t(std::span<const int32_t>)> count_templates) {
  const size_t group_count =
      std::min(data.summon_group_count, data.summon_groups.size());
  if (group_count == 0) {
    return count_templates(data.summons);
  }
  size_t counted = 0;
  for (const std::span<const int32_t> group :
       std::span(data.summon_groups).first(group_count)) {
    counted += count_templates(group);
  }
  return counted;
}

int32_t GetMobSummonEffect(const wz::MobSkillLevelData& data) {
  return data.property["summonEffect"].GetInt(kNoSummonEffect);
}

bool GetMobSkillTargetAggro(const wz::MobSkillLevelData& data) {
  return data.property["targetAggro"].GetInt(0) != 0;
}

size_t GetMobConsumeLimit(const wz::MobSkillLevelData& data) {
  const int32_t limit = data.y > 0 ? data.y : kUnknownMobConsumeY;
  return std::min(static_cast<size_t>(limit), kMaxMobConsumeTargets);
}

bool IsMobCallSkillApplicable(const int32_t skill, const int32_t level) {
  const MobSkillLevelMeta* meta = LookupMobSkillMeta(skill, level);
  return meta != nullptr && (meta->flags & kMetaUsable) != 0;
}

bool IsFieldScriptMobSkillLevel(const wz::MobSkillLevelData& data) {
  return data.property[kMobSkillFieldScriptKey].GetInt(0) != 0;
}

const wz::MobSkillLevelData* GetCommandableLevel(const wz::MobSkillInfo& entry,
                                                 const bool scripted) {
  const MobSkillLevelMeta* meta = LookupCommandableMeta(entry, scripted);
  return meta != nullptr ? meta->data : nullptr;
}

bool IsMobAreaForceLevelUsable(const wz::MobSkillLevelData& data) {
  return data.time > 0 && data.force != 0 &&
         (data.target_type == kAreaForceAtCasterTargetType ||
          data.target_type == kAreaForceAtTargetUserTargetType);
}

bool IsMobAreaForceAtTargetUser(const wz::MobSkillLevelData& data) {
  return data.target_type == kAreaForceAtTargetUserTargetType;
}

std::optional<int32_t> GetFireBombCureStacks(const int32_t skill,
                                             const int32_t level) {
  if (GetMobSkillFamily(skill) != MobSkillFamily::kCureFireBomb || level <= 0) {
    return std::nullopt;
  }
  const wz::MobSkillLevelData* data =
      wz::SkillInfo::Get().GetMobSkillLevelData(skill, level);
  if (data == nullptr || data->y <= 0) {
    return std::nullopt;
  }
  return data->y;
}

uint32_t MakeMobAreaForce(const wz::MobSkillLevelData& data,
                          const int32_t target_x) {
  const auto power = static_cast<int16_t>(
      std::clamp<int32_t>(data.force, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
  const auto target = static_cast<int16_t>(
      std::clamp<int32_t>(target_x, std::numeric_limits<int16_t>::min(),
                          std::numeric_limits<int16_t>::max()));
  return (uint32_t{static_cast<uint16_t>(power)} << 16U) |
         uint32_t{static_cast<uint16_t>(target)};
}

std::optional<stat::CharacterTemporaryStat> GetMobDiseaseStat(
    const int32_t skill) {
  const DiseaseStat* disease = FindDiseaseStat(skill);
  if (disease == nullptr) {
    return std::nullopt;
  }
  return disease->stat;
}

const wz::MobSkillLevelData* GetUsableDiseaseLevel(const int32_t skill,
                                                   const int32_t level) {
  const MobSkillLevelMeta* meta = LookupMobSkillMeta(skill, level);
  if (meta == nullptr || (meta->flags & kMetaUsable) == 0 ||
      meta->family != MobSkillFamily::kUserDisease ||
      IsCasterBoundDisease(skill)) {
    return nullptr;
  }
  if ((meta->flags & kMetaIsEncounterDisease) != 0 &&
      !IsEncounterDisease(skill, level)) {
    return nullptr;
  }
  return meta->data;
}

bool IsMobSkillReason(const int32_t reason, const MobSkillId skill) {
  return (reason & kMobSkillReasonSkillMask) == MobSkillIdValue(skill) &&
         (reason >> kMobSkillReasonLevelShift) > 0;
}

bool IsMobDiseaseEntry(const stat::TemporaryStatEntry& entry) {
  const DiseaseStat* disease =
      FindDiseaseStat(entry.reason & kMobSkillReasonSkillMask);
  return disease != nullptr && disease->stat == entry.stat &&
         !IsAnyOf(MobSkillIdValue(disease->skill), kCapDebuffDiseaseSkills) &&
         (entry.reason >> kMobSkillReasonLevelShift) > 0;
}

std::optional<stat::TemporaryStatEntry> MakeDiseaseStat(
    const int32_t skill, const int32_t level, const wz::MobSkillLevelData& data,
    const stat::TemporaryStats& current, const MobStatClock::time_point now) {
  const DiseaseStat* disease = FindDiseaseStat(skill);
  if (disease == nullptr || data.time <= 0) {
    return std::nullopt;
  }
  std::optional<int32_t> value = DiseaseBaseValue(*disease, data);
  if (!value.has_value()) {
    return std::nullopt;
  }
  if (disease->value == DiseaseValue::kLapidification &&
      current.Get(disease->stat) != nullptr) {
    return std::nullopt;
  }
  const bool stacks = disease->value == DiseaseValue::kDeathMark ||
                      disease->value == DiseaseValue::kPainMark ||
                      disease->value == DiseaseValue::kStack;
  if (stacks) {
    const int32_t cap = DiseaseStackCap(*disease, data);
    const int32_t added = disease->value == DiseaseValue::kStack ? *value : 1;
    const stat::TemporaryStatEntry* held = current.Get(disease->stat);
    if (held != nullptr && IsMobSkillReason(held->reason, disease->skill)) {
      value = std::min(held->value + added, cap);
    }
  }
  const int64_t duration_ms = int64_t{data.time} * util::kMillisPerSecond;
  if (stat::IsTwoStateTemporaryStat(disease->stat)) {
    return stat::MakeTwoStateTemporaryStat(
        disease->stat, *value, MobSkillReason(skill, level),
        static_cast<int32_t>(std::min<int64_t>(
            duration_ms, std::numeric_limits<int32_t>::max())),
        now);
  }
  stat::TemporaryStatEntry entry{
      .stat = disease->stat,
      .value = *value,
      .reason = MobSkillReason(skill, level),
      .duration_ms = static_cast<int32_t>(
          std::min<int64_t>(duration_ms, std::numeric_limits<int32_t>::max())),
      .expire = now + std::chrono::milliseconds(duration_ms)};
  if (disease->stat == Cts::kSlow) {
    entry.extra[kSlowLimitMoveSkillExtra] = data.limit_move_skill != 0 ? 1 : 0;
  }
  return entry;
}

bool IsCasterBoundDisease(const int32_t skill) {
  return IsAnyOf(skill, kCasterBoundDiseaseSkills);
}

bool IsCapDebuffDisease(const int32_t skill) {
  return IsAnyOf(skill, kCapDebuffDiseaseSkills);
}

void RegisterEncounterDisease(const MobSkillId skill, const int32_t level) {
  EncounterDiseases().push_back(MobSkillReason(MobSkillIdValue(skill), level));
}

bool IsEncounterDisease(const int32_t skill, const int32_t level) {
  return std::ranges::contains(EncounterDiseases(),
                               MobSkillReason(skill, level));
}

VampDeathStats MakeVampDeathStats(const int32_t level,
                                  const wz::MobSkillLevelData& data,
                                  const MobStatClock::time_point now) {
  const int32_t duration_ms = GetVampDeathGaugeMillis(data);
  const int32_t reason =
      MobSkillReason(MobSkillIdValue(MobSkillId::kVampDeath), level);
  const auto make = [&](const Cts stat, const int32_t value) {
    stat::TemporaryStatEntry entry;
    entry.stat = stat;
    entry.value = value;
    entry.reason = reason;
    entry.duration_ms = duration_ms;
    entry.expire = now + std::chrono::milliseconds(duration_ms);
    return entry;
  };
  return {make(Cts::kVampDeath, kVampDeathActive),
          make(Cts::kVampDeathSummon, duration_ms)};
}

MagnetStats MakeMagnetStats(const int32_t level,
                            const wz::MobSkillLevelData& data,
                            const int32_t caster_x,
                            const MobStatClock::time_point now) {
  const int64_t duration_ms = int64_t{data.time} * util::kMillisPerSecond;
  const auto clamped_ms = static_cast<int32_t>(
      std::min<int64_t>(duration_ms, std::numeric_limits<int32_t>::max()));
  const int32_t reason =
      MobSkillReason(MobSkillIdValue(MobSkillId::kMagnet), level);
  const auto make = [&](const Cts stat, const int32_t value) {
    stat::TemporaryStatEntry entry;
    entry.stat = stat;
    entry.value = value;
    entry.reason = reason;
    entry.duration_ms = clamped_ms;
    entry.expire = now + std::chrono::milliseconds(clamped_ms);
    return entry;
  };
  return {make(Cts::kMagnet, caster_x), make(Cts::kMagnetArea, data.x)};
}

int32_t PackReturnTeleportPoint(const int16_t x, const int16_t y) {
  return static_cast<int32_t>(
      (uint32_t{static_cast<uint16_t>(x)} << kReturnTeleportXShift) |
      uint32_t{static_cast<uint16_t>(y)});
}

stat::TemporaryStatEntry MakeReturnTeleportStat(
    const int32_t level, const wz::MobSkillLevelData& data, const int16_t x,
    const int16_t y, const MobStatClock::time_point now) {
  const auto duration_ms = static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{data.time} * util::kMillisPerSecond, 0,
                          std::numeric_limits<int32_t>::max()));
  stat::TemporaryStatEntry entry;
  entry.stat = Cts::kReturnTeleport;
  entry.value = PackReturnTeleportPoint(x, y);
  entry.reason =
      MobSkillReason(MobSkillIdValue(MobSkillId::kReturnTeleport), level);
  entry.duration_ms = duration_ms;
  entry.expire = now + std::chrono::milliseconds(duration_ms);
  return entry;
}

int32_t GetMobSummonExceptRange(const wz::MobSkillLevelData& data) {
  return std::max(data.property[kMobSummonExceptRangeKey].GetInt(0), 0);
}

bool IsMobDiseaseActive(const stat::TemporaryStats& temporary,
                        const stat::CharacterTemporaryStat stat,
                        const MobStatClock::time_point now) {
  const stat::TemporaryStatEntry* entry = temporary.Get(stat);
  if (entry == nullptr) {
    return false;
  }
  if (entry->start != stat::kUnsetTemporaryStatStart &&
      now < entry->start + constants::kMobSkillCastSlack) {
    return false;
  }
  return now + constants::kMobSkillCastSlack < entry->expire;
}

bool RollMobSkillProp(const wz::MobSkillLevelData& data, util::Rng* rng) {
  const int32_t prop =
      data.prop > 0 ? data.prop : constants::kDefaultMobSkillProp;
  if (prop >= util::kPercent32) {
    return true;
  }
  return rng != nullptr && rng->NextInt(0, util::kPercent32 - 1) < prop;
}

MobPoisonOption GetMobPoisonOption(const wz::MobSkillLevelData& data) {
  const wz::WzProperty option = data.property[kMobPoisonOptionKey];
  if (!option.valid()) {
    return {};
  }
  return MobPoisonOption{
      .present = true,
      .kill = option.GetInt(kMobPoisonKillKey, 0) != 0,
      .fix_rate =
          option[kMobPoisonDamageTypeKey].GetString() == kMobPoisonFixRateType,
      .damage_value = option.GetInt(kMobPoisonDamageValueKey, 0)};
}

int32_t GetMobPoisonTickCap(const int32_t poison_value,
                            const MobPoisonOption& option, const int32_t hp,
                            const int32_t max_hp) {
  const int64_t amount =
      option.fix_rate
          ? int64_t{std::max(max_hp, 0)} *
                std::clamp(option.damage_value, 0, util::kPercent32) /
                util::kPercent32
          : int64_t{poison_value & kPoisonValueMask};
  const int32_t ceiling = option.kill ? std::max(hp, 0) : std::max(hp - 1, 0);
  return static_cast<int32_t>(std::min<int64_t>(amount, ceiling));
}

void LogMobPoisonOptions() {
  for (const wz::MobSkillEntry& skill : wz::SkillInfo::Get().mob_skills()) {
    const std::span<const wz::MobSkillLevelData> levels = skill.levels();
    for (size_t index = 0; index < levels.size(); ++index) {
      const MobPoisonOption option = GetMobPoisonOption(levels[index]);
      if (!option.present) {
        continue;
      }
      util::LogInfo(
          "[MobSkill] {}/{} has option_poison: kill {}, fixRate {}, "
          "damageValue {}{}",
          skill.skill_id(), index + 1, option.kill, option.fix_rate,
          option.damage_value,
          skill.skill_id() == MobSkillIdValue(MobSkillId::kPoison)
              ? ""
              : " (not a poison skill, ignored)");
    }
  }
}

size_t SelectMobSkillUsers(const std::span<const MobSkillTargetUser> users,
                           const size_t limit, const bool random,
                           util::Rng* rng, MobSkillUserIds& out,
                           const uint32_t aggro_first) {
  std::array<MobSkillTargetUser, constants::kMaxMobSkillUserTargets> pool{};
  const size_t count = std::min(users.size(), pool.size());
  std::copy_n(users.begin(), count, pool.begin());
  const size_t picked = std::min({limit, count, out.size()});
  if (picked == 0) {
    return 0;
  }
  const std::span<MobSkillTargetUser> filled = std::span(pool).first(count);
  size_t first_free = 0;
  if (aggro_first != 0) {
    const auto aggro = std::ranges::find(filled, aggro_first,
                                         &MobSkillTargetUser::character_id);
    if (aggro != filled.end()) {
      std::iter_swap(filled.begin(), aggro);
      first_free = 1;
    }
  }
  const std::span<MobSkillTargetUser> candidates = filled.subspan(first_free);
  const size_t rest = picked - first_free;
  if (random && rng != nullptr) {
    for (size_t index = 0; index < rest; ++index) {
      const auto swap_with = static_cast<size_t>(
          rng->NextInt(static_cast<int32_t>(index),
                       static_cast<int32_t>(candidates.size()) - 1));
      std::swap(candidates[index], candidates[swap_with]);
    }
  } else {
    std::ranges::partial_sort(
        candidates, candidates.begin() + static_cast<std::ptrdiff_t>(rest),
        [](const MobSkillTargetUser& left, const MobSkillTargetUser& right) {
          return left.distance != right.distance
                     ? left.distance < right.distance
                     : left.character_id < right.character_id;
        });
  }
  for (size_t index = 0; index < picked; ++index) {
    out[index] = filled[index].character_id;
  }
  return picked;
}

std::optional<MobSkillSlot> MakeMobSkillSlot(
    const wz::MobTemplate& mob_template, const size_t index,
    const bool scripted) {
  const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
  if (index >= skills.size() || index >= constants::kMaxMobSkillSlots) {
    return std::nullopt;
  }
  const wz::MobSkillInfo& entry = skills[index];
  if (GetCommandableLevel(entry, scripted) == nullptr) {
    return std::nullopt;
  }
  return MobSkillSlot{.index = static_cast<uint8_t>(index),
                      .skill = static_cast<uint8_t>(entry.skill),
                      .level = static_cast<uint8_t>(entry.level)};
}

MobSkillSlot MakeMobCallSkillSlot(const int32_t skill, const int32_t level) {
  return MobSkillSlot{
      .index = kMobCallSkillSlotIndex,
      .skill =
          static_cast<uint8_t>(std::clamp(skill, 0, kMaxWireMobSkillValue)),
      .level =
          static_cast<uint8_t>(std::clamp(level, 0, kMaxWireMobSkillValue))};
}

std::string_view MobSkillCastRefusalName(const MobSkillCastRefusal refusal) {
  switch (refusal) {
    case MobSkillCastRefusal::kNoCommand:
      return "no pending command";
    case MobSkillCastRefusal::kNotSent:
      return "command not sent yet";
    case MobSkillCastRefusal::kStaleCtrlSn:
      return "stale ctrl SN";
    case MobSkillCastRefusal::kNoSlot:
      return "no such slot";
    case MobSkillCastRefusal::kWrongAction:
      return "wrong action";
    case MobSkillCastRefusal::kWrongSkill:
      return "wrong skill";
    case MobSkillCastRefusal::kWrongLevel:
      return "wrong level";
    case MobSkillCastRefusal::kDead:
      return "dead";
    case MobSkillCastRefusal::kDisabled:
      return "stunned, frozen or skill sealed";
  }
  return "unknown";
}

bool IsMobSkillMoveAction(const uint8_t action) {
  return action >= kFirstMobSkillMoveAction &&
         action <= kLastMobSkillMoveAction;
}

int32_t GetMobSkillEntryAction(const wz::MobSkillInfo& entry) {
  return entry.action > 0 ? entry.action : kDefaultMobSkillEntryAction;
}

uint8_t GetMobSkillMoveAction(const wz::MobSkillInfo& entry) {
  return static_cast<uint8_t>(kMobSkillMoveActionBase +
                              GetMobSkillEntryAction(entry));
}

MobRect MakeMobRect(const MobRect& relative, const int32_t x, const int32_t y,
                    const bool left) {
  if (left) {
    return MobRect{.left = x + relative.left,
                   .top = y + relative.top,
                   .right = x + relative.right,
                   .bottom = y + relative.bottom};
  }
  return MobRect{.left = x - relative.right,
                 .top = y + relative.top,
                 .right = x - relative.left,
                 .bottom = y + relative.bottom};
}

MobRect MakeMobSkillRect(const wz::MobSkillLevelData& data, const int32_t x,
                         const int32_t y, const bool left) {
  return MakeMobRect(SkillRect(data), x, y, left);
}

MobRect MobSkillTargetRect(const int32_t skill,
                           const wz::MobSkillLevelData& data) {
  const bool rectless = data.lt.x == data.rb.x && data.lt.y == data.rb.y;
  if (skill == MobSkillIdValue(MobSkillId::kDazzle) && rectless) {
    return MobRect{.left = -constants::kFieldWideMobSkillReach,
                   .top = -constants::kFieldWideMobSkillReach,
                   .right = constants::kFieldWideMobSkillReach,
                   .bottom = constants::kFieldWideMobSkillReach};
  }
  return SkillRect(data);
}

bool MobSkillState::HasLivePending(const MobStatClock::time_point now) const {
  return pending_.has_value() && now < pending_deadline();
}

MobStatClock::time_point MobSkillState::pending_deadline() const {
  if (!pending_.has_value()) {
    return MobStatClock::time_point::max();
  }
  return pending_->issued + constants::kMobSkillCommandTimeout;
}

void MobSkillState::KeepCastingBarPendingOnly() {
  if (pending_.has_value() && pending_->sent_by_casting_bar) {
    pending_->sent_ctrl_sn.reset();
    return;
  }
  pending_.reset();
}

void MobSkillState::MarkSent(const uint16_t ctrl_sn) {
  if (pending_.has_value() && !pending_->sent()) {
    pending_->sent_ctrl_sn = ctrl_sn;
  }
}

bool MobSkillState::ExpirePending(const MobStatClock::time_point now) {
  if (!pending_.has_value() || now < pending_deadline()) {
    return false;
  }
  pending_.reset();
  return true;
}

void MobSkillState::OnCast(const MobSkillSlot& slot,
                           const wz::MobSkillInfo& entry,
                           const wz::MobSkillLevelData& data,
                           const MobStatClock::time_point now) {
  const size_t index = slot.index;
  if (index >= constants::kMaxMobSkillSlots) {
    return;
  }
  next_use_[index] = MobSkillSlotReadyAt(data, now);
  forbid_until_ = std::max(forbid_until_, now + Millis(entry.skill_forbid));
  after_delay_until_ =
      std::max(after_delay_until_, now + Millis(entry.after_delay));
  if (uses_[index] < std::numeric_limits<uint16_t>::max()) {
    ++uses_[index];
  }
  if (data.summon_once != 0) {
    used_once_.set(index);
  }
  if (skill_gap_.count() > 0) {
    next_command_at_ = now + skill_gap_;
  }
  pending_.reset();
}

void MobSkillState::DelaySlot(const size_t slot,
                              const MobStatClock::time_point until) {
  if (slot >= constants::kMaxMobSkillSlots) {
    return;
  }
  next_use_[slot] = std::max(next_use_[slot], until);
}

void MobSkillState::SetHpWindow(const size_t slot,
                                const MobSkillHpWindow window) {
  if (slot >= constants::kMaxMobSkillSlots || !window.valid()) {
    return;
  }
  hp_windows_[slot] = window;
}

bool MobSkillHpWindow::Holds(const int64_t hp, const int64_t max_hp) const {
  if (unbounded()) {
    return true;
  }
  if (hp <= 0 || max_hp <= 0) {
    return false;
  }
  const int64_t whole_percent =
      std::max<int64_t>(hp * int64_t{kFullMobSkillHpWindow} / max_hp, 1);
  return std::cmp_greater(whole_percent, above_percent) &&
         std::cmp_less_equal(whole_percent, at_most_percent);
}

void MobSkillState::StartSpawnCooldowns(
    const std::span<const wz::MobSkillInfo> skills,
    const MobStatClock::time_point spawned) {
  const size_t count = std::min(skills.size(), constants::kMaxMobSkillSlots);
  for (size_t index = 0; index < count; ++index) {
    const wz::MobSkillInfo& entry = skills[index];
    if (entry.skill == MobSkillIdValue(MobSkillId::kDazzle)) {
      next_use_[index] = spawned + constants::kDazzleFirstCastDelay;
      continue;
    }
    if (!StartsOnCooldownAtSpawn(entry.skill)) {
      continue;
    }
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
    if (data != nullptr) {
      next_use_[index] = MobSkillSlotReadyAt(*data, spawned);
    }
  }
}

std::optional<MobSkillCommand> WzPickNextSkill(
    const Mob& mob, MobBehaviorContext& context,
    const MobSkillPickContext& pick) {
  if (mob.dead() || IsMobHeldPassiveByClient(mob)) {
    return std::nullopt;
  }
  const std::span<const wz::MobSkillInfo> skills = mob.mob_template().skills();
  if (skills.empty()) {
    return std::nullopt;
  }
  util::Rng* rng = context.rng();
  if (!pick.skip_command_chance && !IsBossTemplate(mob.mob_template()) &&
      (rng == nullptr || rng->NextInt(0, util::kPercent32 - 1) >=
                             constants::kMobSkillCommandChance)) {
    return std::nullopt;
  }
  std::array<Candidate, constants::kMaxMobSkillSlots> best{};
  size_t best_count = 0;
  const size_t count = std::min(skills.size(), constants::kMaxMobSkillSlots);
  for (size_t index = 0; index < count; ++index) {
    if (!pick.allowed.test(index)) {
      continue;
    }
    const wz::MobSkillInfo& entry = skills[index];
    const Candidate candidate{.slot = static_cast<uint8_t>(index),
                              .do_first = entry.do_first != 0,
                              .priority = entry.priority};
    if (best_count > 0 && RanksAbove(best[0], candidate)) {
      continue;
    }
    const bool casting_bar = IsMobCastingBarSkill(entry.skill);
    const MobSkillLevelMeta* meta =
        casting_bar ? LookupMobSkillMeta(entry.skill, entry.level)
                    : LookupCommandableMeta(entry, pick.scripted);
    if (meta == nullptr ||
        !PassesWzGates(mob, context, pick, index, entry, *meta) ||
        (casting_bar && !CanStartWzCastingBar(mob, index, pick.now))) {
      continue;
    }
    if (best_count == 0 || RanksAbove(candidate, best[0])) {
      best[0] = candidate;
      best_count = 1;
    } else if (RanksEqual(candidate, best[0])) {
      best[best_count++] = candidate;
    }
  }
  if (best_count == 0) {
    return std::nullopt;
  }
  const size_t chosen = best_count == 1 || rng == nullptr
                            ? 0
                            : static_cast<size_t>(rng->NextInt(
                                  0, static_cast<int32_t>(best_count) - 1));
  const uint8_t chosen_index = best[chosen].slot;
  const wz::MobSkillInfo& chosen_entry = skills[chosen_index];
  return MobSkillCommand{
      .slot = MobSkillSlot{.index = chosen_index,
                           .skill = static_cast<uint8_t>(chosen_entry.skill),
                           .level = static_cast<uint8_t>(chosen_entry.level)},
      .issued = pick.now,
      .forced = false,
      .scripted = pick.scripted};
}

bool IsMobSkillCastDisabled(const Mob& mob) {
  return std::ranges::any_of(kCastDisablingStats, [&](const MobStatFlag stat) {
    return mob.temporary_flags().Test(stat);
  });
}

std::expected<MobSkillCast, MobSkillCastRefusal> AcceptMobSkillCast(
    const Mob& mob, const MobSkillCastReport& report) {
  const std::optional<MobSkillCommand>& pending = mob.skill_state().pending();
  if (!pending.has_value()) {
    return std::unexpected(MobSkillCastRefusal::kNoCommand);
  }
  if (!pending->sent_ctrl_sn && !pending->sent_by_casting_bar) {
    return std::unexpected(MobSkillCastRefusal::kNotSent);
  }
  if (pending->sent_ctrl_sn.has_value() &&
      static_cast<int16_t>(report.ctrl_sn - *pending->sent_ctrl_sn) <= 0) {
    return std::unexpected(MobSkillCastRefusal::kStaleCtrlSn);
  }
  if (mob.dead()) {
    return std::unexpected(MobSkillCastRefusal::kDead);
  }
  if (IsMobSkillCastDisabled(mob)) {
    return std::unexpected(MobSkillCastRefusal::kDisabled);
  }
  const std::span<const wz::MobSkillInfo> skills = mob.mob_template().skills();
  if (pending->slot.index >= skills.size()) {
    return std::unexpected(MobSkillCastRefusal::kNoSlot);
  }
  const wz::MobSkillInfo& entry = skills[pending->slot.index];
  if ((report.action >> 1) != GetMobSkillMoveAction(entry)) {
    return std::unexpected(MobSkillCastRefusal::kWrongAction);
  }
  if ((report.target_info & kTargetInfoByteMask) != pending->slot.skill) {
    return std::unexpected(MobSkillCastRefusal::kWrongSkill);
  }
  if (((report.target_info >> kTargetInfoLevelShift) & kTargetInfoByteMask) !=
      pending->slot.level) {
    return std::unexpected(MobSkillCastRefusal::kWrongLevel);
  }
  return MobSkillCast{.slot = pending->slot,
                      .left = (report.action & 1) != 0,
                      .x = mob.x(),
                      .y = mob.y(),
                      .target_character = pending->target_character,
                      .consume_template = pending->consume_template};
}

MobSkillPlan PlanMobSkill(const Mob& caster, const MobSkillCast& cast,
                          const MobSkillTargets& targets, util::Rng* rng) {
  MobSkillPlan plan;
  const MobSkillLevelMeta* meta =
      LookupMobSkillMeta(cast.slot.skill, cast.slot.level);
  if (meta == nullptr || (meta->flags & kMetaUsable) == 0) {
    return plan;
  }
  const wz::MobSkillLevelData* data = meta->data;
  plan.family = meta->family;
  const auto add_target = [&](const uint32_t mob_id, const int64_t heal) {
    if (plan.mob_count < plan.mobs.size()) {
      plan.mobs[plan.mob_count++] =
          MobSkillPlanTarget{.mob_id = mob_id, .heal = heal};
    }
  };
  switch (plan.family) {
    case MobSkillFamily::kMobStat: {
      const bool immunity =
          cast.slot.skill == MobSkillIdValue(MobSkillId::kPhysicalImmune) ||
          cast.slot.skill == MobSkillIdValue(MobSkillId::kMagicImmune);
      // 140 and 141 do not stack with either immunity the caster holds
      if (immunity && (caster.temporary_flags().Test(MobStatFlag::kPImmune) ||
                       caster.temporary_flags().Test(MobStatFlag::kMImmune))) {
        return plan;
      }
      if (data->prop > 0 &&
          (rng == nullptr ||
           rng->NextInt(0, util::kPercent32 - 1) >= data->prop)) {
        return plan;
      }
      if (!TargetsMobSummoner(cast.slot.skill, *data)) {
        add_target(caster.object_id(), 0);
        break;
      }
      const std::span<const MobSkillTargetMob> in_reach = targets.mob_list();
      const auto summoner = std::ranges::find(in_reach, caster.summoner(),
                                              &MobSkillTargetMob::mob_id);
      if (caster.summoner() == 0 || summoner == in_reach.end() ||
          summoner->caster) {
        return plan;
      }
      plan.stat_target = caster.summoner();
      add_target(caster.summoner(), 0);
      break;
    }
    case MobSkillFamily::kMobStatArea:
      for (const MobSkillTargetMob& target : targets.mob_list()) {
        add_target(target.mob_id, 0);
      }
      break;
    case MobSkillFamily::kHeal:
      for (const MobSkillTargetMob& target : targets.mob_list()) {
        // Each mob heals x plus a random part below y
        const int64_t random =
            data->y > 0 && rng != nullptr ? rng->NextInt(0, data->y - 1) : 0;
        add_target(target.mob_id, std::max<int64_t>(data->x, 0) + random);
      }
      return plan;
    case MobSkillFamily::kUserDisease:
    case MobSkillFamily::kDispel:
    case MobSkillFamily::kBanMap:
    case MobSkillFamily::kUserSkillCall:
    case MobSkillFamily::kReturnTeleport: {
      const size_t limit = data->count > 0 ? static_cast<size_t>(data->count)
                                           : constants::kMaxMobDiseaseTargets;
      const uint32_t aggro_first =
          (meta->flags & kMetaTargetAggro) != 0 ? caster.controller() : 0;
      const bool rolls_where_it_lands =
          plan.family == MobSkillFamily::kUserDisease ||
          plan.family == MobSkillFamily::kReturnTeleport;
      const bool random_target = data->random_target != 0 ||
                                 plan.family == MobSkillFamily::kReturnTeleport;
      MobSkillUserIds selected{};
      const size_t picked =
          SelectMobSkillUsers(targets.user_list(), limit, random_target, rng,
                              selected, aggro_first);
      for (size_t index = 0; index < picked; ++index) {
        if (rolls_where_it_lands || RollMobSkillProp(*data, rng)) {
          plan.users[plan.user_count++] = selected[index];
        }
      }
      return plan;
    }
    case MobSkillFamily::kCounter:
      if (!RollMobSkillProp(*data, rng)) {
        return plan;
      }
      add_target(caster.object_id(), 0);
      break;
    case MobSkillFamily::kSummon: {
      const int64_t room =
          EffectiveMobSummonLimit(caster, cast.slot.index, *data) -
          static_cast<int64_t>(targets.summoned_alive);
      const MobRect rect = MakeMobSkillRect(*data, cast.x, cast.y, cast.left);
      const int32_t except_range = meta->except_range;
      plan.summon_effect = meta->summon_effect;
      plan.link_hp = data->link_hp != 0;
      plan.exchange_attack = data->exchange_attack != 0;
      const auto add_summon = [&](const int32_t template_id,
                                  const std::optional<size_t> list_index) {
        if (std::cmp_greater_equal(plan.summon_count, room) ||
            plan.summon_count == plan.summons.size()) {
          return false;
        }
        if (const std::optional<MobSummonFixedPoint> fixed =
                list_index ? FindMobSummonFixedPoint(*data, *list_index)
                           : std::nullopt) {
          plan.summons[plan.summon_count++] = MobSkillPlanSummon{
              .template_id = template_id,
              .x = fixed->x,
              .y = fixed->y,
              .fallback_x = fixed->x,
              .fallback_y = fixed->y,
              .fixed_position = true,
              .fixed_facing = fixed->facing_left.has_value(),
              .fixed_facing_left = fixed->facing_left.value_or(false)};
          return true;
        }
        const int32_t x =
            except_range > 0
                ? PickSummonXOutsideExceptRange(rect, cast.x, except_range, rng)
                : PickSummonXInRect(rect, cast.x, rng);
        plan.summons[plan.summon_count++] =
            MobSkillPlanSummon{.template_id = template_id,
                               .x = x,
                               .y = PickSummonYInRect(rect, cast.y, rng),
                               .fallback_x = (2 * cast.x) - x,
                               .fallback_y = cast.y};
        return true;
      };
      if (data->summon_group_count > 0) {
        const uint16_t uses = cast.slot.index < constants::kMaxMobSkillSlots
                                  ? caster.skill_state().uses(cast.slot.index)
                                  : 0;
        const size_t cast_number = uses > 0 ? size_t{uses} - 1 : 0;
        if (const int32_t template_id =
                PickMobSummonGroupMember(*data, cast_number);
            template_id != 0) {
          static_cast<void>(add_summon(template_id, std::nullopt));
        }
        return plan;
      }
      for (size_t index = 0; index < data->summons.size(); ++index) {
        if (!add_summon(data->summons[index], index)) {
          break;
        }
      }
      return plan;
    }
    case MobSkillFamily::kTeleport:
    case MobSkillFamily::kAreaPoison:
    case MobSkillFamily::kMobConsume:
    case MobSkillFamily::kScreenDamage:
    case MobSkillFamily::kAreaForce:
    case MobSkillFamily::kScriptedOnly:
    case MobSkillFamily::kAreaTimeZone:
    case MobSkillFamily::kCureFireBomb:
    case MobSkillFamily::kLaser:
    case MobSkillFamily::kEncounterEffect:
    case MobSkillFamily::kUnsupported:
      return plan;
  }
  const auto add_stat = [&](const MobStatFlag stat) {
    MobSkillStatEffect effect{
        .stat = stat,
        .value = data->x,
        .reason = MobSkillReason(cast.slot.skill, cast.slot.level),
        .duration = Seconds(data->time)};
    if (plan.family == MobSkillFamily::kCounter) {
      effect.extra[kCounterSpreadExtra] = data->y;
    }
    plan.stats[plan.stat_count++] = effect;
  };
  if (plan.family == MobSkillFamily::kCounter) {
    // 145 PMCounter sets both counters, 143 and 144 one each
    if (cast.slot.skill != MobSkillIdValue(MobSkillId::kMCounter)) {
      add_stat(MobStatFlag::kPCounter);
    }
    if (cast.slot.skill != MobSkillIdValue(MobSkillId::kPCounter)) {
      add_stat(MobStatFlag::kMCounter);
    }
  } else if (const std::optional<MobStatFlag> stat =
                 GetMobSkillStat(cast.slot.skill)) {
    add_stat(*stat);
  }
  return plan;
}

namespace {

void LogRefusedVampDeathLevels() {
  const wz::MobSkillEntry* vamp_death =
      wz::SkillInfo::Get().GetMobSkill(MobSkillIdValue(MobSkillId::kVampDeath));
  if (vamp_death == nullptr) {
    return;
  }
  const std::span<const wz::MobSkillLevelData> levels = vamp_death->levels();
  for (size_t index = 0; index < levels.size(); ++index) {
    if (!FitsRemoteVampDeathGauge(levels[index])) {
      util::LogWarn(
          "[MobSkill] VampDeath level {} refused: time {} s is past the {} ms "
          "a remote client's u16 gauge holds",
          index + 1, levels[index].time, constants::kMaxVampDeathGaugeMillis);
    }
  }
}

}  // namespace

namespace {

void LogEmptyCounterLevels() {
  for (const MobSkillId counter : kCounterSkills) {
    const wz::MobSkillEntry* skill =
        wz::SkillInfo::Get().GetMobSkill(MobSkillIdValue(counter));
    if (skill == nullptr) {
      continue;
    }
    const std::span<const wz::MobSkillLevelData> levels = skill->levels();
    for (size_t index = 0; index < levels.size(); ++index) {
      if (IsCounterLevelEmpty(levels[index])) {
        util::LogInfo(
            "[MobSkill] counter {}/{} has no x and no time: never commanded",
            MobSkillIdValue(counter), index + 1);
      }
    }
  }
}

}  // namespace

void LogMobSkillCoverage(const wz::MobInfo& mobs) {
  LogRefusedVampDeathLevels();
  LogEmptyCounterLevels();
  LogMobPoisonOptions();
  LogMobCastingBarPlans(mobs);
  size_t templates = 0;
  size_t losing = 0;
  size_t entries = 0;
  size_t commandable = 0;
  size_t missing_level = 0;
  size_t over_cap = 0;
  size_t scripted_only = 0;
  size_t unknown_stat_casts = 0;
  size_t call_skills = 0;
  size_t call_skills_applied = 0;
  std::array<MissingMobSkillLevel, kMissingLevelCoverageIds> refused_calls{};
  size_t refused_call_kinds = 0;
  std::array<size_t, std::to_underlying(MobSkillFamily::kUnsupported) + 1>
      lost{};
  size_t attack_diseases = 0;
  size_t attack_diseases_applied = 0;
  std::array<std::pair<int32_t, size_t>, kDiseaseCoverageIds> skipped{};
  size_t skipped_kinds = 0;
  std::array<MissingMobSkillLevel, kMissingLevelCoverageIds> missing{};
  size_t missing_kinds = 0;
  for (const wz::MobTemplate& mob_template : mobs.mobs()) {
    for (const wz::MobAttackInfo& attack : mob_template.attacks()) {
      for (const wz::MobAttackCallSkill& call : attack.call_skill_list()) {
        ++call_skills;
        if (IsMobCallSkillApplicable(call.skill, call.level)) {
          ++call_skills_applied;
          continue;
        }
        const std::span<MissingMobSkillLevel> seen =
            std::span(refused_calls).first(refused_call_kinds);
        const auto kind =
            std::ranges::find_if(seen, [&](const MissingMobSkillLevel& pair) {
              return std::cmp_equal(pair.skill, call.skill) &&
                     std::cmp_equal(pair.level, call.level);
            });
        if (kind != seen.end()) {
          ++kind->templates;
        } else if (refused_call_kinds < refused_calls.size()) {
          refused_calls[refused_call_kinds++] = {
              .skill = call.skill,
              .level = call.level,
              .first_template = mob_template.template_id(),
              .templates = 1};
        }
      }
      if (attack.disease <= 0) {
        continue;
      }
      ++attack_diseases;
      if (GetUsableDiseaseLevel(attack.disease, attack.level) != nullptr ||
          GetFireBombCureStacks(attack.disease, attack.level).has_value()) {
        ++attack_diseases_applied;
        continue;
      }
      const std::span<std::pair<int32_t, size_t>> seen =
          std::span(skipped).first(skipped_kinds);
      const auto kind = std::ranges::find(seen, attack.disease,
                                          &std::pair<int32_t, size_t>::first);
      if (kind != seen.end()) {
        ++kind->second;
      } else if (skipped_kinds < skipped.size()) {
        skipped[skipped_kinds++] = {attack.disease, 1};
      }
    }
    const std::span<const wz::MobSkillInfo> skills = mob_template.skills();
    if (skills.empty()) {
      continue;
    }
    ++templates;
    bool lost_one = false;
    if (skills.size() > constants::kMaxMobSkillSlots) {
      ++over_cap;
      lost_one = true;
      util::LogWarn("[MobSkill] {} has {} skills, past the {} slot cap",
                    mob_template.template_id(), skills.size(),
                    constants::kMaxMobSkillSlots);
    }
    for (size_t index = 0; index < skills.size(); ++index) {
      const wz::MobSkillInfo& entry = skills[index];
      ++entries;
      if (entry.skill == MobSkillIdValue(MobSkillId::kUnknownMobSkill229)) {
        ++unknown_stat_casts;
      }
      if (index < constants::kMaxMobSkillSlots &&
          MakeMobSkillSlot(mob_template, index).has_value()) {
        ++commandable;
        continue;
      }
      if (index < constants::kMaxMobSkillSlots &&
          MakeMobSkillSlot(mob_template, index, true).has_value()) {
        ++scripted_only;
        continue;
      }
      lost_one = true;
      if (wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level) ==
          nullptr) {
        ++missing_level;
        const std::span<MissingMobSkillLevel> seen =
            std::span(missing).first(missing_kinds);
        const auto kind =
            std::ranges::find_if(seen, [&](const MissingMobSkillLevel& pair) {
              return pair.skill == entry.skill && pair.level == entry.level;
            });
        if (kind != seen.end()) {
          ++kind->templates;
        } else if (missing_kinds < missing.size()) {
          missing[missing_kinds++] = {
              .skill = entry.skill,
              .level = entry.level,
              .first_template = mob_template.template_id(),
              .templates = 1};
        }
        continue;
      }
      ++lost[std::to_underlying(GetMobSkillFamily(entry.skill))];
    }
    if (lost_one) {
      ++losing;
    }
  }
  util::LogInfo(
      "[MobSkill] Coverage: {} of {} Mob.wz skill entries can be commanded, "
      "{} only by an encounter ({} templates with skills, {} lose at least "
      "one)",
      commandable, entries, scripted_only, templates, losing);
  util::LogInfo(
      "[MobSkill] Not commanded: mob stat {}, mob stat area {}, heal {}, "
      "counter {}, user disease {}, dispel {}, ban map {}, summon {}, "
      "teleport {}, area poison {}, mob consume {}, screen damage {}, "
      "area force {}, scripted only {}, area time zone {}, return teleport "
      "{}, cure fire bomb {}, user skill call {}, laser {}, encounter effect "
      "{}, unsupported {}, missing level {}, past the cap {}",
      lost[std::to_underlying(MobSkillFamily::kMobStat)],
      lost[std::to_underlying(MobSkillFamily::kMobStatArea)],
      lost[std::to_underlying(MobSkillFamily::kHeal)],
      lost[std::to_underlying(MobSkillFamily::kCounter)],
      lost[std::to_underlying(MobSkillFamily::kUserDisease)],
      lost[std::to_underlying(MobSkillFamily::kDispel)],
      lost[std::to_underlying(MobSkillFamily::kBanMap)],
      lost[std::to_underlying(MobSkillFamily::kSummon)],
      lost[std::to_underlying(MobSkillFamily::kTeleport)],
      lost[std::to_underlying(MobSkillFamily::kAreaPoison)],
      lost[std::to_underlying(MobSkillFamily::kMobConsume)],
      lost[std::to_underlying(MobSkillFamily::kScreenDamage)],
      lost[std::to_underlying(MobSkillFamily::kAreaForce)],
      lost[std::to_underlying(MobSkillFamily::kScriptedOnly)],
      lost[std::to_underlying(MobSkillFamily::kAreaTimeZone)],
      lost[std::to_underlying(MobSkillFamily::kReturnTeleport)],
      lost[std::to_underlying(MobSkillFamily::kCureFireBomb)],
      lost[std::to_underlying(MobSkillFamily::kUserSkillCall)],
      lost[std::to_underlying(MobSkillFamily::kLaser)],
      lost[std::to_underlying(MobSkillFamily::kEncounterEffect)],
      lost[std::to_underlying(MobSkillFamily::kUnsupported)], missing_level,
      over_cap);
  if (unknown_stat_casts > 0) {
    util::LogInfo(
        "[MobSkill] {} Mob.wz entries of MobSkill {} are cast with no server "
        "effect: its stat is not known",
        unknown_stat_casts, MobSkillIdValue(MobSkillId::kUnknownMobSkill229));
  }
  for (const MissingMobSkillLevel& pair :
       std::span(missing).first(missing_kinds)) {
    util::LogInfo(
        "[MobSkill] MobSkill.img lacks ({}, {}), named by {} templates "
        "(first {})",
        pair.skill, pair.level, pair.templates, pair.first_template);
  }
  util::LogInfo("[MobSkill] Mob.wz attack callSkills: {} of {} applied",
                call_skills_applied, call_skills);
  for (const MissingMobSkillLevel& pair :
       std::span(refused_calls).first(refused_call_kinds)) {
    util::LogWarn(
        "[MobSkill] attack callSkill ({}, {}) refused: the server cannot apply "
        "it ({} templates, first {})",
        pair.skill, pair.level, pair.templates, pair.first_template);
  }
  std::string skipped_text;
  for (const auto& [disease, count] : std::span(skipped).first(skipped_kinds)) {
    skipped_text += std::format(" {} x{}", disease, count);
  }
  util::LogInfo(
      "[MobSkill] Mob.wz attack diseases: {} of {} applied, skipped:{}",
      attack_diseases_applied, attack_diseases,
      skipped_text.empty() ? std::string(" none") : skipped_text);
}

bool HoldsMobSkillDisease(const stat::TemporaryStats& temporary,
                          const stat::CharacterTemporaryStat stat,
                          const MobSkillId skill,
                          const MobStatClock::time_point now) {
  const stat::TemporaryStatEntry* entry = temporary.Get(stat);
  return entry != nullptr && IsMobSkillReason(entry->reason, skill) &&
         IsMobDiseaseActive(temporary, stat, now);
}

bool IsRestrainedByMobSkill(const stat::TemporaryStats& temporary) {
  const stat::TemporaryStatEntry* entry =
      temporary.Get(stat::CharacterTemporaryStat::kStun);
  return entry != nullptr &&
         IsMobSkillReason(entry->reason, MobSkillId::kRestraint);
}

bool IsMobSkillMorphed(const stat::TemporaryStats& temporary,
                       const MobStatClock::time_point now) {
  return HoldsMobSkillDisease(temporary, stat::CharacterTemporaryStat::kMorph,
                              MobSkillId::kUserMorph, now);
}

bool IsInMobDarkTornado(const stat::TemporaryStats& temporary,
                        const MobStatClock::time_point now) {
  return HoldsMobSkillDisease(temporary,
                              stat::CharacterTemporaryStat::kDarkTornado,
                              MobSkillId::kDarkTornado, now);
}

}  // namespace lonems::game::mob
