#include "game/combat/calc_damage/set_damaged.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_mob.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/constants/skill/skill_constants.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/real_equip.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {
namespace {

using job::IsJobBranch;
using job::Job;
using job::JobId;
using skill::SkillId;
using skill::SkillIdValue;
using stat::CharacterTemporaryStat;
using util::MulWrapped;
using util::SubWrapped;

// DiffZMap<long, long, long> starts with 31 buckets (ApplyDefenseOption)
constexpr uint32_t kDefenseOptionBuckets = 31;
// ZMap<long, long, long> hashes a key with ror(key, 5) (0x5B5A4B)
constexpr int kDefenseOptionHashRotate = 5;
// The CRand32 rolls of ApplyDefenseOption: Random() % 101 <= prop
constexpr uint32_t kDefenseOptionRollRange = 101;
// Normal parts ApplyDefenseOption / ApplyNebuliteDefenseOption 0x14A4610 walk
constexpr std::array<int16_t, 9> kDefenseOptionParts = {1, 5,  6,  7, 8,
                                                        9, 10, 50, 51};
// CRand32 values SetDamaged compares as value % 100
constexpr uint32_t kPercentRoll = 100;
constexpr int32_t kPercentScale = 100;
// dbl_1AC7C30, the divisor of the PowerTransferGauge share
constexpr double kPercentDouble = 100.0;
// dbl_1B0B070, the float 0.01 Blossom Barrier's x is scaled by (0x14AA350)
constexpr double kBlossomBarrierRate = 0.009999999776482582;
// ComboBarrier n and the Achilles x are permille of the damage kept
constexpr int32_t kPermilleScale = 1000;
// 5120011 takes this percent of the damage when its roll passes
constexpr int32_t kViperRevengeShare = 70;
// SecondaryStat::_ZtlSecureGet_zElementalCharge_ 0x14880F0 reads +0x60C
constexpr size_t kElementalChargeAbsorbExtra = 3;
// SecondaryStat::_ZtlSecureGet_bKnightsAura_ 0x1488110 +0x26C4 set: guard mode
constexpr size_t kKnightsAuraModeExtra = 0;
// is_adventurer_warrior 0x63DB20
constexpr std::array<Job, 10> kAdventurerWarriorJobs = {
    Job::kSwordman,     Job::kFighter,   Job::kCrusader, Job::kHero,
    Job::kPage,         Job::kKnight,    Job::kPaladin,  Job::kSpearman,
    Job::kDragonKnight, Job::kDarkKnight};

// The SetDamaged value[] index each roll reads
constexpr size_t kAddEvasionRandom = 1;
constexpr size_t kBlindRandom = 2;
constexpr size_t kViperRevengeRandom = 3;
constexpr size_t kGuardRandom = 4;
constexpr size_t kHowlingEvasionRandom = 5;
constexpr size_t kOnyxShroudRandom = 6;
constexpr size_t kPageGuardRandom = 7;

// CField +860 bit 0x2 (KMST FIELDOPT_SKILLLIMIT): no dodge or Shield Mastery
constexpr uint32_t kFieldOptSkillLimit = 0x2;
// CheckMissByEtc 0x14989C0 reads CUserLocal state in this field type
constexpr int32_t kDojangCheckMissFieldType = 19;
// Judgement n 3 (Phantom Carte Blanche) adds its extra 0 / 100 to TER
constexpr int32_t kJudgementTerState = 3;
// FinalJudgement n 1 adds 24121054's x to TER
constexpr int32_t kFinalJudgementTerState = 1;
// CheckMissByEtc: Unknown163 r names Onyx Shroud's dodge
constexpr int32_t kOnyxShroudReason = SkillIdValue(SkillId::kEvan8OnyxShroud);
// The miss value CheckMissByAddEvasionSkill and the Page guard write
constexpr int32_t kEvadedDamage = -1;
// CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0: defend type 1, linear in nCUC
constexpr int32_t kEquipUpgradeLinearFormula = 1;
// CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0: defend rate, 1/100000 max HP
constexpr int64_t kEquipUpgradeDefendScale = 100'000;
// get_magic_attack_element_attribute 0xAF89B0 element values
constexpr int32_t kElementNone = 0;
constexpr int32_t kElementIce = 1;
constexpr int32_t kElementFire = 2;
constexpr int32_t kElementLight = 3;
constexpr int32_t kElementPoison = 4;
// get_resistance 0xC744C0: elements past this resist nothing
constexpr int32_t kLastResistedElement = 8;
// CalcBuffDefenseAttr 0x14884F0: the cDefenseAtt char of each element
constexpr uint8_t kDefenseAttIce = 'I';
constexpr uint8_t kDefenseAttFire = 'F';
constexpr uint8_t kDefenseAttLight = 'L';
constexpr uint8_t kDefenseAttPoison = 'S';

[[nodiscard]] uint32_t DefenseOptionBucket(const int32_t prop) {
  return std::rotr(static_cast<uint32_t>(prop), kDefenseOptionHashRotate) %
         kDefenseOptionBuckets;
}

[[nodiscard]] int32_t Value(const stat::TemporaryStats* temporary,
                            const CharacterTemporaryStat stat) {
  return temporary == nullptr ? 0 : temporary->GetValue(stat);
}

[[nodiscard]] int32_t Reason(const stat::TemporaryStats* temporary,
                             const CharacterTemporaryStat stat) {
  return temporary == nullptr ? 0 : temporary->GetReason(stat);
}

[[nodiscard]] LearnedSkill Skill(const SetDamagedUser& user,
                                 const int32_t skill_id) {
  return user.skills == nullptr ? LearnedSkill{}
                                : user.skills->GetSkill(skill_id);
}

[[nodiscard]] LearnedSkill Skill(const SetDamagedUser& user,
                                 const SkillId skill_id) {
  return Skill(user, SkillIdValue(skill_id));
}

// SKILLENTRY::GetLevelData 0xCBE7A0 of any level, learned or not
[[nodiscard]] wz::SkillLevelData LevelData(const int32_t skill_id,
                                           const int32_t level) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr) {
    return {};
  }
  return LearnedSkill{.level = level, .entry = entry}.data();
}

// SecondaryStat::GetIndieTempStatValueByReson 0xD07D90: a nonzero reason entry
[[nodiscard]] bool HasIndieEntry(const stat::TemporaryStats* temporary,
                                 const SkillId reason) {
  if (temporary == nullptr) {
    return false;
  }
  return std::ranges::any_of(
      temporary->entries(), [reason](const stat::TemporaryStatEntry& entry) {
        return stat::IsIndieTempStat(entry.stat) &&
               entry.reason == SkillIdValue(reason) && entry.value != 0;
      });
}

[[nodiscard]] bool IsLuminousJob(const int32_t job) {
  return IsJobBranch(job, Job::kLuminous) || job == JobId(Job::kLuminousJr);
}

[[nodiscard]] bool IsResWarriorJob(const int32_t job) {
  return IsJobBranch(job, Job::kHayato) || job == JobId(Job::kHayatoJr);
}

[[nodiscard]] bool IsDemonGuardJob(const int32_t job) {
  return IsJobBranch(job, Job::kDSlayer) || job == JobId(Job::kDSlayerJr);
}

// The rolls of one map in its iteration order, rate maps apply in turn
void ApplyDefenseRolls(const DefenseOptionMap& map, const bool rate,
                       const uint32_t fired, int32_t& damage) {
  std::array<DefenseOptionEntry, kMaxDefenseOptionEntries> ordered{};
  const size_t count = map.Ordered(ordered);
  for (size_t i = 0; i < count; ++i) {
    if ((fired & (1U << i)) == 0) {
      continue;
    }
    damage = rate ? SubWrapped(damage, MulWrapped(ordered[i].value, damage) /
                                           kPercentScale)
                  : SubWrapped(damage, ordered[i].value);
  }
}

// ApplyDefenseOption 0x149B1C0 / ApplyNebuliteDefenseOption 0x14A4610, one roll
void ApplyDefensePass(const DefenseOptionMap& flat,
                      const DefenseOptionMap& rate, const uint32_t fired,
                      int32_t& damage) {
  ApplyDefenseRolls(flat, false, fired, damage);
  ApplyDefenseRolls(rate, true, fired >> flat.size(), damage);
  if ((flat.size() != 0 || rate.size() != 0) && damage <= 0) {
    damage = 1;
  }
}

// CheckMissByGuardSkill 0x1498740
void CheckMissByGuardSkill(const SetDamagedUser& user,
                           const MobHitRandoms& randoms, int32_t& damage,
                           bool& missed, bool& guard) {
  const uint32_t roll = randoms[kGuardRandom] % kPercentRoll;
  int32_t chance = 0;
  if (IsJobBranch(user.job, Job::kMechanic) && user.temporary != nullptr &&
      stat::IsMechanicVehicle(*user.temporary)) {
    const LearnedSkill armor = Skill(user, SkillId::kMechanic2PerfectArmor);
    if (!armor.learned()) {
      return;
    }
    chance = armor.data().prop();
  } else if (IsDemonGuardJob(user.job)) {
    const LearnedSkill aegis = Skill(user, SkillId::kDSlayer3PossessedAegis);
    if (!aegis.learned()) {
      return;
    }
    chance = aegis.data().x();
  } else {
    const int32_t aura =
        Value(user.temporary, CharacterTemporaryStat::kKnightsAura);
    if (aura <= 0 || user.temporary->GetExtra(
                         CharacterTemporaryStat::kKnightsAura, 0) != 0) {
      return;
    }
    chance =
        LevelData(Reason(user.temporary, CharacterTemporaryStat::kKnightsAura),
                  aura)
            .x();
  }
  const auto threshold = static_cast<uint32_t>(chance);
  if (roll < threshold) {
    damage = 0;
    guard = true;
    missed = true;
  }
}

// CheckMissByEtc 0x14989C0, false for the field type it reads state in
[[nodiscard]] bool CheckMissByEtc(const SetDamagedUser& user,
                                  const SetDamagedMob& mob,
                                  const MobHitRandoms& randoms, int32_t& damage,
                                  bool& missed) {
  const stat::TemporaryStats* temporary = user.temporary;
  const auto miss = [&damage, &missed] {
    damage = 0;
    missed = true;
  };
  if (randoms[kBlindRandom] % kPercentRoll < static_cast<uint32_t>(mob.blind)) {
    miss();
  }
  if (randoms[kHowlingEvasionRandom] % kPercentRoll <
      static_cast<uint32_t>(
          Value(temporary, CharacterTemporaryStat::kHowlingEvasion))) {
    miss();
  }
  if (Reason(temporary, CharacterTemporaryStat::kUnknown163) ==
          kOnyxShroudReason &&
      randoms[kOnyxShroudRandom] % kPercentRoll <
          static_cast<uint32_t>(
              Value(temporary, CharacterTemporaryStat::kUnknown163))) {
    miss();
  }
  if (Value(temporary, CharacterTemporaryStat::kDojangInvincible) != 0 ||
      Value(temporary, CharacterTemporaryStat::kCyclone) != 0 ||
      Value(temporary, CharacterTemporaryStat::kAsura) != 0 ||
      Value(temporary, CharacterTemporaryStat::kItemInvincible) != 0) {
    miss();
  }
  if (Value(temporary, CharacterTemporaryStat::kGiveMeHeal) != 0 && mob.boss) {
    miss();
  }
  return user.field_type != kDojangCheckMissFieldType;
}

// The Page line's Shield Mastery block (SetDamaged 0x150B6B0)
[[nodiscard]] bool RollPageGuard(const SetDamagedUser& user,
                                 const MobHitAttack& attack,
                                 const MobHitRandoms& randoms) {
  if ((user.job != JobId(Job::kKnight) && user.job != JobId(Job::kPaladin)) ||
      attack.not_miss_attack || user.riding_vehicle || !user.shield_slot_item) {
    return false;
  }
  const LearnedSkill mastery = Skill(user, SkillId::kKnightShieldMastery);
  if (!mastery.learned()) {
    return false;
  }
  int32_t chance = mastery.data().prop();
  const int32_t aura =
      Value(user.temporary, CharacterTemporaryStat::kKnightsAura);
  if (aura > 0 &&
      user.temporary->GetExtra(CharacterTemporaryStat::kKnightsAura, 0) != 0) {
    const int32_t cut =
        LevelData(Reason(user.temporary, CharacterTemporaryStat::kKnightsAura),
                  aura)
            .x();
    chance = std::max(SubWrapped(chance, cut), 0);
  }
  return randoms[kPageGuardRandom] % kPercentRoll <
             static_cast<uint32_t>(chance) &&
         (user.field_limit & kFieldOptSkillLimit) == 0;
}

// The magic branch of SetDamaged (0x150B2D0 .. 0x150B5D0)
[[nodiscard]] int32_t ApplyMagicResistance(const int32_t damage,
                                           const int32_t element,
                                           const SetDamagedUser& user) {
  const stat::TemporaryStats* temporary = user.temporary;
  int32_t ter = user.psd_ter_r;
  if (Value(temporary, CharacterTemporaryStat::kJudgement) ==
      kJudgementTerState) {
    ter += temporary->GetExtra(CharacterTemporaryStat::kJudgement, 0) /
           kPercentScale;
  }
  if (Value(temporary, CharacterTemporaryStat::kFinalJudgement) ==
      kFinalJudgementTerState) {
    const LearnedSkill draw = Skill(user, SkillId::kPhantom4FinalJudgmentDraw);
    if (draw.learned()) {
      ter += std::clamp(draw.data().x(), 0, kPercentScale);
    }
  }
  const int32_t resistance = GetResistance(
      Value(temporary, CharacterTemporaryStat::kMagicResistance), element);
  const int32_t rate =
      kPercentScale - user.multilateral_resistance - ter - resistance -
      Value(temporary, CharacterTemporaryStat::kTerR) - user.inc_ter_r -
      Value(temporary, CharacterTemporaryStat::kIndieTerR);
  return MulWrapped(damage, rate) / kPercentScale;
}

// The IMDr and IgnoreMobDamR cut of SetDamaged (0x150B640)
[[nodiscard]] int32_t ApplyIgnoreMobDamR(const int32_t before,
                                         const int32_t damage,
                                         const SetDamagedUser& user) {
  int32_t rate =
      std::min(user.psd_imd_r > 0 ? user.psd_imd_r : 0, kPercentScale);
  const int32_t ignore =
      Value(user.temporary, CharacterTemporaryStat::kIgnoreMobDamR);
  if (ignore > 0) {
    rate = std::min(rate + ignore, kPercentScale);
  }
  if (rate <= 0) {
    return damage;
  }
  const int32_t cut = MulWrapped(before, rate) / kPercentScale;
  return damage - cut < 1 ? 1 : damage - cut;
}

void InsertSorted(SetDamagedResult& result, const int32_t damage,
                  const int32_t before_attr) {
  const std::span<int32_t> held =
      std::span(result.damages).first(result.damage_count);
  const auto at = std::ranges::lower_bound(held, damage);
  if (at != held.end() && *at == damage) {
    return;
  }
  const auto index = static_cast<size_t>(at - held.begin());
  for (size_t i = result.damage_count; i > index; --i) {
    result.damages[i] = result.damages[i - 1];
    result.before_attr[i] = result.before_attr[i - 1];
  }
  result.damages[index] = damage;
  result.before_attr[index] = before_attr;
  ++result.damage_count;
}

[[nodiscard]] int32_t PercentOf(const int32_t damage, const int32_t rate) {
  return MulWrapped(damage, rate) / kPercentScale;
}

[[nodiscard]] int32_t PermilleLeftOf(const int32_t damage, const int32_t rate) {
  return MulWrapped(damage, kPermilleScale - rate) / kPermilleScale;
}

// is_adventurer_warrior 0x63DB20
[[nodiscard]] bool IsAdventurerWarriorJob(const int32_t job) {
  return std::ranges::any_of(kAdventurerWarriorJobs, [job](const Job warrior) {
    return JobId(warrior) == job;
  });
}

// 0x5B15E0, named is_kinesis_job in the IDB, tests for Kanna in v162.4
[[nodiscard]] bool IsKannaJob(const int32_t job) {
  return IsJobBranch(job, Job::kKanna) || job == JobId(Job::kKannaJr);
}

// The Achilles skill GetAchillesReduce 0x149A050 reads for the job
struct AchillesSkill {
  int32_t skill_id = 0;
  // These three take x% of the damage, the rest keep (1000 - x) permille
  bool percent = false;
};

[[nodiscard]] std::optional<AchillesSkill> GetAchillesSkill(const int32_t job) {
  if (job == JobId(Job::kSoulFighter3) || job == JobId(Job::kSoulFighter4)) {
    return AchillesSkill{
        .skill_id = SkillIdValue(SkillId::kSoulFighter3WillOfSteel),
        .percent = true};
  }
  if (job == JobId(Job::kKnight) || job == JobId(Job::kPaladin)) {
    return AchillesSkill{.skill_id = SkillIdValue(SkillId::kKnightAchilles)};
  }
  if (job == JobId(Job::kWindBreaker3) || job == JobId(Job::kWindBreaker4)) {
    return AchillesSkill{
        .skill_id = SkillIdValue(SkillId::kWindBreaker3Featherweight),
        .percent = true};
  }
  if (job == JobId(Job::kAran4)) {
    return AchillesSkill{.skill_id = SkillIdValue(SkillId::kAran4HighDefense)};
  }
  if (job == JobId(Job::kDSlayer4)) {
    return AchillesSkill{.skill_id =
                             SkillIdValue(SkillId::kDSlayer4ObsidianSkin)};
  }
  if (job == JobId(Job::kMichael4)) {
    return AchillesSkill{.skill_id =
                             SkillIdValue(SkillId::kMichael4SoulAsylum)};
  }
  if (IsKannaJob(job)) {
    return AchillesSkill{
        .skill_id = SkillIdValue(SkillId::kKannaJrElementalBlessing),
        .percent = true};
  }
  return std::nullopt;
}

}  // namespace

void DefenseOptionMap::Add(const int32_t prop, const int32_t value) {
  for (size_t i = 0; i < count_; ++i) {
    if (entries_[i].prop == prop) {
      entries_[i].value = util::AddWrapped(entries_[i].value, value);
      return;
    }
  }
  if (count_ == entries_.size()) {
    overflow_ = true;
    return;
  }
  entries_[count_++] = DefenseOptionEntry{.prop = prop, .value = value};
}

size_t DefenseOptionMap::Ordered(
    const std::span<DefenseOptionEntry, kMaxDefenseOptionEntries> out) const {
  size_t written = 0;
  for (uint32_t bucket = 0; bucket < kDefenseOptionBuckets; ++bucket) {
    for (size_t i = count_; i > 0; --i) {
      if (DefenseOptionBucket(entries_[i - 1].prop) == bucket) {
        out[written++] = entries_[i - 1];
      }
    }
  }
  return written;
}

size_t DefenseOptions::roll_count() const {
  return line_flat.size() + line_rate.size() + socket_flat.size() +
         socket_rate.size();
}

bool DefenseOptions::overflow() const {
  return line_flat.overflow() || line_rate.overflow() ||
         socket_flat.overflow() || socket_rate.overflow();
}

DefenseOptions MakeDefenseOptions(const stat::EquippedItems& equipped,
                                  const int32_t field_type) {
  DefenseOptions options;
  const auto add = [](const wz::ItemOptionLevelData* data,
                      DefenseOptionMap& flat, DefenseOptionMap& rate) {
    if (data == nullptr) {
      return;
    }
    if (data->ignore_dam() > 0) {
      flat.Add(data->prop(), data->ignore_dam());
    }
    if (data->ignore_dam_r() > 0) {
      rate.Add(data->prop(), data->ignore_dam_r());
    }
  };
  for (const int16_t part : kDefenseOptionParts) {
    const stat::EquippedItem* worn = equipped.Find(part, false);
    if (worn == nullptr || worn->item == nullptr ||
        stat::IsNoPotentialFieldtype(worn->item, field_type)) {
      continue;
    }
    for (size_t line = worn->options.first_line; line < worn->options.last_line;
         ++line) {
      add(worn->options.lines[line], options.line_flat, options.line_rate);
    }
  }
  for (const int16_t part : kDefenseOptionParts) {
    const stat::EquippedItem* worn = equipped.Find(part, false);
    if (worn == nullptr || worn->item == nullptr ||
        stat::IsNoPotentialFieldtype(worn->item, field_type)) {
      continue;
    }
    for (const wz::ItemOptionLevelData* socket : worn->options.sockets) {
      add(socket, options.socket_flat, options.socket_rate);
    }
  }
  return options;
}

std::string_view SetDamagedSupportName(const SetDamagedSupport support) {
  switch (support) {
    case SetDamagedSupport::kExact:
      return "exact";
    case SetDamagedSupport::kMvP:
      return "MvP input";
    case SetDamagedSupport::kDojangField:
      return "Dojang field miss state";
    case SetDamagedSupport::kDefenseOptions:
      return "too many defense option rolls";
    case SetDamagedSupport::kPhantomIllusionStep:
      return "Phantom IllusionStep";
  }
  return "unknown";
}

bool SetDamagedResult::Allows(const int32_t damage) const {
  return std::ranges::binary_search(view(), damage);
}

int32_t SetDamagedResult::lowest() const {
  return damage_count == 0 ? 0 : damages[0];
}

int32_t SetDamagedResult::highest() const {
  return damage_count == 0 ? 0 : damages[damage_count - 1];
}

int32_t GetResistance(const int32_t magic_resistance, const int32_t element) {
  if (element == kElementNone) {
    return magic_resistance;
  }
  if (element < kElementNone || element > kLastResistedElement) {
    return 0;
  }
  return std::max(magic_resistance, 0);
}

int32_t GetMobAttackElement(const std::string_view elem_attr) {
  if (elem_attr.empty()) {
    return kElementNone;
  }
  switch (elem_attr.front()) {
    case 'F':
    case 'f':
      return kElementFire;
    case 'I':
    case 'i':
      return kElementIce;
    case 'L':
    case 'l':
      return kElementLight;
    case 'S':
    case 's':
      return kElementPoison;
    default:
      return kElementNone;
  }
}

int32_t GetAddEvasionBySkill(const SetDamagedUser& user, int32_t& skill_id,
                             bool& unsupported) {
  const stat::TemporaryStats* temporary = user.temporary;
  const bool limited = (user.field_limit & kFieldOptSkillLimit) != 0;
  const int32_t job = user.job;
  int32_t evasion = 0;
  const auto prop_of = [&user, &skill_id](const SkillId id) {
    skill_id = SkillIdValue(id);
    const LearnedSkill learned = Skill(user, id);
    return learned.learned() ? std::optional(learned.data()) : std::nullopt;
  };
  if (job == JobId(Job::kNightLord) || job == JobId(Job::kShadower)) {
    const std::optional<wz::SkillLevelData> data = prop_of(
        job == JobId(Job::kNightLord) ? SkillId::kNightLordShadowShifter
                                      : SkillId::kShadowerShadowShifter);
    if (data && !limited) {
      evasion = data->prop();
    }
  } else if (job == JobId(Job::kNightWalker4)) {
    const std::optional<wz::SkillLevelData> data =
        prop_of(SkillId::kNightWalker4ShadowSlip);
    if (data && !limited) {
      evasion = data->prop();
    }
  } else if (job == JobId(Job::kPhantom3) || job == JobId(Job::kPhantom4)) {
    if (const std::optional<wz::SkillLevelData> mask =
            prop_of(SkillId::kPhantom3MistMask)) {
      int32_t prop = mask->prop();
      const LearnedSkill noir = Skill(user, SkillId::kPhantom4CarteNoir);
      if (noir.learned()) {
        prop += noir.data().sub_prop();
      }
      if (!limited) {
        evasion = prop;
      }
    }
  } else if (job::IsXenonJob(job)) {
    int32_t value = 0;
    if (Value(temporary, CharacterTemporaryStat::kStackBuff) <= 0 ||
        temporary->GetExtra(CharacterTemporaryStat::kStackBuff, 0) <= 0) {
      if (const std::optional<wz::SkillLevelData> data =
              prop_of(SkillId::kResHybrid4InstantShock)) {
        value = data->prop();
      }
    } else {
      skill_id = SkillIdValue(SkillId::kResHybrid3HybridDefenses);
      if (Skill(user, SkillId::kResHybrid3HybridDefenses).learned()) {
        value = Value(temporary, CharacterTemporaryStat::kStackBuff);
      }
    }
    if (!limited) {
      evasion = value;
    }
  } else if (IsLuminousJob(job) &&
             HasIndieEntry(temporary, SkillId::kLuminous3DuskGuard)) {
    skill_id = SkillIdValue(SkillId::kLuminous3DuskGuard);
    const LearnedSkill guard = Skill(user, SkillId::kLuminous3DuskGuard);
    if (!limited) {
      evasion = guard.data().prop();
    }
  } else if (job::IsMercedesJob(job)) {
    int32_t prop = 0;
    const LearnedSkill roar = Skill(user, SkillId::kMercedes3IgnisRoar);
    if (roar.learned()) {
      prop = roar.data().prop();
      skill_id = SkillIdValue(SkillId::kMercedes3IgnisRoar);
    }
    const LearnedSkill warding = Skill(user, SkillId::kMercedes4AncientWarding);
    if (warding.learned()) {
      prop += warding.data().prop();
      skill_id = SkillIdValue(SkillId::kMercedes4AncientWarding);
    }
    if (!limited) {
      evasion = prop;
    }
  } else if (IsJobBranch(job, Job::kMechanic) && temporary != nullptr &&
             stat::IsMechanicVehicle(*temporary)) {
    const LearnedSkill research =
        Skill(user, SkillId::kMechanic4MechAlloyResearch);
    if (research.learned()) {
      evasion = research.data().prop();
      skill_id = SkillIdValue(SkillId::kMechanic4MechAlloyResearch);
    }
  } else if (IsResWarriorJob(job)) {
    skill_id = SkillIdValue(SkillId::kHayato3WillowDodge);
    const LearnedSkill dodge = Skill(user, SkillId::kHayato3WillowDodge);
    if (dodge.learned()) {
      int32_t value = dodge.data().y();
      const LearnedSkill jinsoku = Skill(user, SkillId::kHayato4Jinsoku);
      if (jinsoku.learned()) {
        value += jinsoku.data().prop();
      }
      if (!limited) {
        evasion = value;
      }
    }
  }
  if (Value(temporary, CharacterTemporaryStat::kIllusionStep) == 0) {
    return evasion;
  }
  const bool step_job = job == JobId(Job::kBowMaster) ||
                        job == JobId(Job::kCrossbowMaster) ||
                        job == JobId(Job::kWindBreaker4) ||
                        job == JobId(Job::kJett3) || job == JobId(Job::kJett4);
  if (IsPhantomJob(job)) {
    unsupported = true;
    return evasion;
  }
  if (!step_job) {
    return evasion;
  }
  const int32_t step_skill =
      job == JobId(Job::kBowMaster)
          ? SkillIdValue(SkillId::kBowMasterIllusionStep)
          : Reason(temporary, CharacterTemporaryStat::kIllusionStep);
  skill_id = step_skill;
  const LearnedSkill step = Skill(user, step_skill);
  if (!step.learned()) {
    return evasion;
  }
  const wz::SkillLevelData data = step.data();
  const int32_t value =
      step_skill == SkillIdValue(SkillId::kWindBreaker4TouchOfTheWind) ||
              step_skill == SkillIdValue(SkillId::kJett3SlipstreamSuit)
          ? data.prop()
          : data.x();
  if (limited) {
    return evasion;
  }
  return value;
}

int32_t CalcBuffDefenseAttr(const int32_t element, const int32_t damage,
                            const uint8_t defense_att,
                            const int32_t defense_att_n) {
  uint8_t matched = 0;
  switch (element) {
    case kElementIce:
      matched = kDefenseAttIce;
      break;
    case kElementFire:
      matched = kDefenseAttFire;
      break;
    case kElementLight:
      matched = kDefenseAttLight;
      break;
    case kElementPoison:
      matched = kDefenseAttPoison;
      break;
    default:
      return damage;
  }
  if (defense_att != matched) {
    return damage;
  }
  return MulWrapped(damage, defense_att_n) / -kPercentScale + damage;
}

std::optional<int32_t> GetEquipUpgradeDefendDamage(
    const int32_t template_id, const stat::EquipUpgradeCounts* counts,
    const int32_t damage, const int32_t max_hp) {
  if (damage <= 0 || max_hp < 0) {
    return std::nullopt;
  }
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const std::optional<uint8_t> group =
      items.FindDamageByEquipUpgrade(template_id);
  if (!group) {
    return std::nullopt;
  }
  const wz::EquipUpgradeFormula& defend =
      items.damage_by_equip_upgrades()[*group].defend;
  if (defend.type != kEquipUpgradeLinearFormula) {
    return std::nullopt;
  }
  const std::optional<int32_t> count =
      counts == nullptr ? std::nullopt : counts->Find(*group);
  int32_t rate = defend.arg1;
  if (count && *count >= 0) {
    rate = util::AddWrapped(defend.arg1, MulWrapped(*count, defend.arg2));
    if (rate > defend.arg3) {
      rate = defend.arg3;
    } else if (rate < defend.arg4) {
      rate = defend.arg4;
    }
  }
  return static_cast<int32_t>(static_cast<int64_t>(max_hp) * rate /
                              kEquipUpgradeDefendScale);
}

namespace {

// CUserLocal::CheckMissByAddEvasionSkill 0x1498630, nullopt when not ported
[[nodiscard]] std::optional<bool> RollAddEvasion(const SetDamagedUser& user,
                                                 const MobHitAttack& attack,
                                                 const MobHitRandoms& randoms,
                                                 int32_t& evasion_skill_id) {
  bool unsupported = false;
  int32_t evasion = GetAddEvasionBySkill(user, evasion_skill_id, unsupported);
  if (unsupported) {
    return std::nullopt;
  }
  evasion = CalcEvaByIgnoreEvasion(evasion, attack.ignore_evasion);
  return randoms[kAddEvasionRandom] % kPercentRoll <
         static_cast<uint32_t>(evasion);
}

}  // namespace

SetDamagedResult SetDamaged(const MobDamage& mvp, const MobHitRandoms& randoms,
                            const MobHitAttack& attack,
                            const wz::MobAttackInfo* const attack_info,
                            const SetDamagedUser& user,
                            const SetDamagedMob& mob) {
  SetDamagedResult result;
  const bool evadable = mob.mob_template != nullptr &&
                        mob.mob_template->cannot_evade() == 0 &&
                        !attack.not_miss_attack;
  // The roll reads no MvP output, so a hit the MvP port refuses still has it
  result.add_evasion_rolled =
      evadable ? RollAddEvasion(user, attack, randoms, result.evasion_skill_id)
               : std::optional<bool>(false);
  if (mvp.unsupported) {
    result.support = SetDamagedSupport::kMvP;
    return result;
  }
  const bool magic = attack.has_attack_info && attack.magic;
  const int32_t element = !magic || attack_info == nullptr
                              ? kElementNone
                              : GetMobAttackElement(attack_info->elem_attr);
  result.element = element;
  int32_t damage = mvp.damage;
  if (magic) {
    int32_t shared = mvp.damage;
    if (attack_info != nullptr && attack_info->damage_sharing_time != 0 &&
        mob.damage_share_count > 0) {
      shared /= mob.damage_share_count;
    }
    damage = ApplyMagicResistance(shared, element, user);
    if (mvp.damage != 0 && damage <= 1) {
      damage = 1;
    }
  }
  bool missed = damage <= 0;
  if (attack.has_attack_info) {
    if (attack.deadly_attack && damage > 0) {
      damage = std::max(user.hp - 1, 1);
    }
    if (attack.mp_burn != 0 && !missed) {
      damage = 1;
    }
  }
  if (evadable) {
    if (!result.add_evasion_rolled.has_value()) {
      result.support = SetDamagedSupport::kPhantomIllusionStep;
      return result;
    }
    if (*result.add_evasion_rolled) {
      damage = kEvadedDamage;
      missed = true;
    }
    CheckMissByGuardSkill(user, randoms, damage, missed, result.guard);
    if (!CheckMissByEtc(user, mob, randoms, damage, missed)) {
      result.support = SetDamagedSupport::kDojangField;
      return result;
    }
  }
  const DefenseOptions empty;
  const DefenseOptions& defense =
      user.defense == nullptr ? empty : *user.defense;
  const bool dispelled =
      Value(user.temporary, CharacterTemporaryStat::kDispelItemOption) > 0 ||
      Value(user.temporary, CharacterTemporaryStat::kDispelItemOptionByField) >
          0;
  const bool rolls_options = damage > 0 && !dispelled;
  const size_t line_rolls =
      rolls_options ? defense.line_flat.size() + defense.line_rate.size() : 0;
  const size_t socket_rolls =
      rolls_options ? defense.socket_flat.size() + defense.socket_rate.size()
                    : 0;
  if (rolls_options && (defense.overflow() ||
                        line_rolls + socket_rolls > kMaxDefenseOptionRolls)) {
    result.support = SetDamagedSupport::kDefenseOptions;
    return result;
  }
  const bool page_guard =
      damage > 0 && RollPageGuard(user, attack, randoms) &&
      (mob.mob_template == nullptr || mob.mob_template->cannot_evade() == 0);
  result.page_guard = page_guard;
  result.missed = missed || page_guard;
  const uint32_t outcomes = 1U << (line_rolls + socket_rolls);
  for (uint32_t fired = 0; fired < outcomes; ++fired) {
    int32_t value = damage;
    if (value > 0) {
      const int32_t before = value;
      if (rolls_options) {
        ApplyDefensePass(defense.line_flat, defense.line_rate, fired, value);
        ApplyDefensePass(defense.socket_flat, defense.socket_rate,
                         fired >> line_rolls, value);
      }
      value = ApplyIgnoreMobDamR(before, value, user);
    }
    if (value > 0 && page_guard) {
      value = kEvadedDamage;
    } else if (!missed && value <= 1) {
      value = 1;
    }
    const int32_t before_attr = value;
    value = CalcBuffDefenseAttr(
        element, value, user.defense_att,
        Value(user.temporary, CharacterTemporaryStat::kDefenseAtt));
    if (const std::optional<int32_t> defended = GetEquipUpgradeDefendDamage(
            mob.template_id, user.equip_upgrade, value, user.max_hp)) {
      value = *defended;
    }
    InsertSorted(result, value, before_attr);
  }
  return result;
}

int32_t SetDamagedResult::BeforeAttrOf(const int32_t damage) const {
  const std::span<const int32_t> held = view();
  const auto at = std::ranges::lower_bound(held, damage);
  if (at == held.end() || *at != damage) {
    return damage;
  }
  return before_attr[static_cast<size_t>(at - held.begin())];
}

std::string_view MobHitLossSupportName(const MobHitLossSupport support) {
  switch (support) {
    case MobHitLossSupport::kExact:
      return "exact";
    case MobHitLossSupport::kPowerGuard:
      return "PowerGuard share";
    case MobHitLossSupport::kViperRevenge:
      return "Pirate's Revenge share";
    case MobHitLossSupport::kSsfShootingAttack:
      return "SSFShootingAttack share";
  }
  return "unknown";
}

namespace {

// get_powerguard_skill_id 0xCDA220 names 1101006 for these jobs
[[nodiscard]] bool IsRageJob(const int32_t job) {
  return job >= job::JobId(Job::kFighter) && job <= job::JobId(Job::kHero);
}

// get_damage_reduce_by_powerguard 0xCE0A50: hit share, at most mob max HP / 2
[[nodiscard]] int32_t GetPowerGuardAbsorb(const SetDamagedUser& user,
                                          const SetDamagedMob& mob,
                                          const int32_t damage,
                                          const int32_t skill_id) {
  if (!Skill(user, skill_id).learned()) {
    return 0;
  }
  if (Value(user.temporary, CharacterTemporaryStat::kFireBarrier) != 0) {
    return damage;
  }
  const int64_t absorbed =
      int64_t{std::min(damage, user.hp)} *
      Value(user.temporary, CharacterTemporaryStat::kPowerGuard) / 100;
  return static_cast<int32_t>(
      std::min<int64_t>(absorbed, mob.mob_template->max_hp() / 2));
}

// get_powerguard_skill_id 0xCDA220: a Phantom's PowerGuard reason, if stolen
[[nodiscard]] int32_t GetPhantomPowerGuardSkill(const SetDamagedUser& user) {
  const int32_t reason =
      Reason(user.temporary, CharacterTemporaryStat::kPowerGuard);
  if (skill::IsUseableStealedSkill(reason) ||
      reason == SkillIdValue(SkillId::kPhantom4VolDAme)) {
    return reason;
  }
  return 0;
}

// get_damage_reduce_by_powerguard 0xCE0B0B: 31101003 absorbs none of the hit
[[nodiscard]] int32_t GetVengeanceAbsorb(const SetDamagedUser& user,
                                         const int32_t damage) {
  if (!Skill(user, SkillId::kDSlayer2Vengeance).learned()) {
    return 0;
  }
  return Value(user.temporary, CharacterTemporaryStat::kFireBarrier) != 0
             ? damage
             : 0;
}

// is_powerguard_applied 0xCDFF80 outside PvP for 53x / 501 and 41xx / 4001
[[nodiscard]] bool IsCounterGuardApplied(const SetDamagedUser& user,
                                         const MobHitRandoms& randoms) {
  const bool cannon = job::IsCannonShooterJob(user.job);
  if (!cannon && !IsResWarriorJob(user.job)) {
    return false;
  }
  const LearnedSkill counter =
      Skill(user, cannon ? SkillId::kCannonShooter3CounterCrush
                         : SkillId::kHayato4Counterattack);
  if (!counter.learned() ||
      !skill::IsCorrectWeaponType(*counter.entry, user.weapon_type,
                                  user.sub_weapon_type)) {
    return false;
  }
  int32_t chance = counter.data().prop();
  if (cannon) {
    for (const SkillId add : {SkillId::kCannonShooter4PirateSpirit,
                              SkillId::kCannonShooter3ReinforcedCannon}) {
      if (const LearnedSkill learned = Skill(user, add); learned.learned()) {
        chance = util::AddWrapped(chance, learned.data().prop());
      }
    }
  }
  return randoms[kGuardRandom] % kPercentRoll < static_cast<uint32_t>(chance);
}

}  // namespace

bool IsCounterGuardSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kHayato4Counterattack);
}

int32_t GetAchillesReduce(const SetDamagedUser& user, const int32_t damage) {
  const std::optional<AchillesSkill> achilles = GetAchillesSkill(user.job);
  if (!achilles) {
    return 0;
  }
  const LearnedSkill learned = Skill(user, achilles->skill_id);
  if (!learned.learned()) {
    return 0;
  }
  const int32_t x = learned.data().x();
  return achilles->percent ? PercentOf(damage, x) : PermilleLeftOf(damage, x);
}

int32_t ClientTickDamReduce(const ClientTickUser& user, const int32_t damage) {
  const SetDamagedUser achilles_user{
      .job = user.job, .temporary = user.temporary, .skills = user.skills};
  const stat::TemporaryStats* temporary = user.temporary;
  int32_t reduce = 0;
  if (user.job == JobId(Job::kDual5) && user.mirrored_target_out) {
    if (const LearnedSkill mirrored =
            Skill(achilles_user, SkillId::kDual5MirroredTarget);
        mirrored.learned()) {
      reduce += PercentOf(damage, mirrored.data().y());
    }
  }
  reduce += GetAchillesReduce(achilles_user, damage);
  if (const int32_t combo =
          Value(temporary, CharacterTemporaryStat::kComboBarrier);
      combo > 0) {
    reduce += PermilleLeftOf(damage, combo);
  }
  if (const int32_t barrier =
          Value(temporary, CharacterTemporaryStat::kPartyBarrier);
      barrier > 0) {
    reduce += PercentOf(damage, kPercentScale - barrier);
  }
  if (const int32_t ice = Value(temporary, CharacterTemporaryStat::kIceAura);
      ice > 0) {
    reduce += PercentOf(
        damage,
        LevelData(Reason(temporary, CharacterTemporaryStat::kIceAura), ice)
            .y());
  }
  return std::max(reduce, 0);
}

MobHitLoss ClientTickHitLoss(const ClientTickUser& user, const int32_t damage) {
  MobHitLoss loss;
  const int32_t shown = std::max(damage, 0);
  loss.reduced = std::min(ClientTickDamReduce(user, shown), shown);
  loss.hp = shown - loss.reduced;
  return loss;
}

// SetDamaged 0x150A9F0 lines from GetAchillesReduce to the 12000024 MP share
MobHitLoss GetMobHitLoss(const SetDamagedUser& user, const SetDamagedMob& mob,
                         const MobHitLossInput& input) {
  MobHitLoss loss;
  const stat::TemporaryStats* temporary = user.temporary;
  const int32_t base = input.before_attr;
  const auto level_data_y = [temporary, base](const CharacterTemporaryStat stat,
                                              const int32_t level) {
    return PercentOf(base, LevelData(Reason(temporary, stat), level).y());
  };
  int32_t reduced = GetAchillesReduce(user, base);
  if (const int32_t combo =
          Value(temporary, CharacterTemporaryStat::kComboBarrier);
      combo > 0) {
    reduced += PermilleLeftOf(base, combo);
  }
  if (const int32_t barrier =
          Value(temporary, CharacterTemporaryStat::kPartyBarrier);
      barrier > 0) {
    reduced += PercentOf(base, kPercentScale - barrier);
  }
  if (const int32_t shield =
          Value(temporary, CharacterTemporaryStat::kMagicShield);
      shield > 0) {
    reduced += PercentOf(base, shield);
  }
  if (const int32_t onix =
          Value(temporary, CharacterTemporaryStat::kOnixDivineProtection);
      onix != 0) {
    reduced += PercentOf(base, onix);
  }
  if (const int32_t ice = Value(temporary, CharacterTemporaryStat::kIceAura);
      ice > 0) {
    reduced += level_data_y(CharacterTemporaryStat::kIceAura, ice);
  }
  if (const int32_t absorb =
          Value(temporary, CharacterTemporaryStat::kDamAbsorbShield);
      absorb > 0) {
    reduced += PercentOf(base, absorb);
  }
  if (user.psd_dam_absorb_shield_r > 0) {
    reduced += PercentOf(base, user.psd_dam_absorb_shield_r);
  }
  if (temporary != nullptr) {
    if (const int32_t charge =
            temporary->GetExtra(CharacterTemporaryStat::kElementalCharge,
                                kElementalChargeAbsorbExtra);
        charge > 0) {
      reduced += PercentOf(base, charge);
    }
  }
  if (const int32_t aura =
          Value(temporary, CharacterTemporaryStat::kKnightsAura);
      aura > 0 && temporary->GetExtra(CharacterTemporaryStat::kKnightsAura,
                                      kKnightsAuraModeExtra) == 0) {
    reduced += level_data_y(CharacterTemporaryStat::kKnightsAura, aura);
  }
  // SetDamaged 0x150D009: only a Blue Aura reason absorbs, at its level n
  if (const int32_t aura = Value(temporary, CharacterTemporaryStat::kBMageAura);
      aura > 0 && Reason(temporary, CharacterTemporaryStat::kBMageAura) ==
                      SkillIdValue(SkillId::kBMage3BlueAura)) {
    reduced += level_data_y(CharacterTemporaryStat::kBMageAura, aura);
  }
  if (Value(temporary, CharacterTemporaryStat::kSSFShootingAttack) > 0) {
    loss.support = MobHitLossSupport::kSsfShootingAttack;
  }
  if (Value(temporary, CharacterTemporaryStat::kPowerTransferGauge) > 0) {
    const int32_t reason =
        Reason(temporary, CharacterTemporaryStat::kPowerTransferGauge);
    if (reason == SkillIdValue(SkillId::kABurster2PowerTransfer) ||
        reason == SkillIdValue(SkillId::kSniperAggressiveResistance)) {
      if (const LearnedSkill transfer = Skill(user, reason);
          transfer.learned()) {
        const auto share =
            static_cast<int32_t>(static_cast<double>(transfer.data().x()) *
                                 (static_cast<double>(base) / kPercentDouble));
        loss.power_transfer = std::max(share, 1);
        reduced += loss.power_transfer;
      }
    }
  }
  if (Value(temporary, CharacterTemporaryStat::kBlessOfDarkness) > 0) {
    if (const LearnedSkill blessing =
            Skill(user, SkillId::kLuminous2BlackBlessing);
        blessing.learned()) {
      reduced += PercentOf(base, blessing.data().x());
    }
  }
  // SetDamaged reads _ZtlSecureGet_nDamageReduce_ 0x40B420, SS+0x31D4
  if (const int32_t reduce_rate =
          Value(temporary, CharacterTemporaryStat::kDamageReduce);
      reduce_rate > 0) {
    reduced += PercentOf(base, reduce_rate);
  }
  if (IsJobBranch(user.job, Job::kMechanic) && temporary != nullptr &&
      stat::IsMechanicVehicle(*temporary)) {
    if (const LearnedSkill alloy =
            Skill(user, SkillId::kMechanic4MechAlloyResearch);
        alloy.learned()) {
      reduced += PercentOf(base, alloy.data().x());
    }
  }
  // 0x150D2ED: dword_1E3CAD8 holds the next time the share may apply
  const int64_t revenge_ready =
      user.skill_values == nullptr
          ? 0
          : user.skill_values->Get(SkillIdValue(SkillId::kViperPirateRevenge),
                                   constants::kViperRevengeReadyValue);
  if (user.job == JobId(Job::kViper) && input.randoms != nullptr &&
      (user.field_limit & kFieldOptSkillLimit) == 0 &&
      (revenge_ready == 0 || user.steady_ms >= revenge_ready)) {
    const LearnedSkill revenge = Skill(user, SkillId::kViperPirateRevenge);
    if (revenge.learned() &&
        (*input.randoms)[kViperRevengeRandom] % kPercentRoll <=
            static_cast<uint32_t>(revenge.data().prop())) {
      if (user.skill_values == nullptr) {
        loss.support = MobHitLossSupport::kViperRevenge;
      } else {
        reduced += PercentOf(base, kViperRevengeShare);
        loss.viper_revenge = true;
      }
    }
  }
  if (IsAdventurerWarriorJob(user.job) && mob.has_position) {
    if (const LearnedSkill iron = Skill(user, SkillId::kSwordmanIronBody);
        iron.learned()) {
      const auto dx = static_cast<double>(SubWrapped(user.x, mob.x));
      const auto dy = static_cast<double>(SubWrapped(user.y, mob.y));
      const auto distance = static_cast<int32_t>(std::sqrt(dx * dx + dy * dy));
      if (iron.data().range() > distance) {
        reduced += PercentOf(base, iron.data().x());
      }
    }
  }
  if (Value(temporary, CharacterTemporaryStat::kPowerGuard) > 0) {
    if (IsRageJob(user.job) && mob.mob_template != nullptr) {
      reduced = util::AddWrapped(
          reduced, GetPowerGuardAbsorb(user, mob, base,
                                       SkillIdValue(SkillId::kFighterRage)));
    } else if (IsPhantomJob(user.job) && mob.mob_template != nullptr) {
      const int32_t guard = GetPhantomPowerGuardSkill(user);
      if (guard != 0) {
        reduced = util::AddWrapped(reduced,
                                   GetPowerGuardAbsorb(user, mob, base, guard));
      }
    } else if (job::IsDSlayerJob(user.job)) {
      reduced = util::AddWrapped(reduced, GetVengeanceAbsorb(user, base));
    } else {
      loss.support = MobHitLossSupport::kPowerGuard;
    }
  } else if (input.randoms != nullptr &&
             IsCounterGuardApplied(user, *input.randoms)) {
    reduced = util::AddWrapped(reduced, base);
    loss.counter = true;
  }
  reduced = util::AddWrapped(reduced, input.meso_guard);
  const int32_t after_attr = CalcBuffDefenseAttr(
      input.element, base, user.defense_att,
      Value(temporary, CharacterTemporaryStat::kDefenseAtt));
  loss.reduced = std::min(reduced, after_attr);
  loss.power_transfer = std::min(loss.power_transfer, loss.reduced);
  const int32_t left = std::max(after_attr - loss.reduced, 0);
  if (const int32_t guard =
          Value(temporary, CharacterTemporaryStat::kMagicGuard);
      guard != 0) {
    const int32_t share = PercentOf(left, guard);
    loss.mp = Value(temporary, CharacterTemporaryStat::kInfinity) != 0
                  ? share
                  : std::min(user.mp, share);
  }
  const auto own_guard = [&user, &loss, left](const SkillId id) {
    const LearnedSkill guard = Skill(user, id);
    if (guard.learned()) {
      loss.mp = std::min(user.mp, PercentOf(left, guard.data().x()));
    }
  };
  if (IsLuminousJob(user.job)) {
    own_guard(SkillId::kLuminousStandardMagicGuard);
  }
  if (IsJobBranch(user.job, Job::kFlameWizard)) {
    own_guard(SkillId::kFlameWizardFireRepulsion);
  }
  // CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 after the split keeps v247
  const int32_t lost = std::max(SubWrapped(input.damage, loss.reduced), 0);
  loss.hp = std::max(lost - loss.mp, 0);
  // GetBlossomBarrierDamageReduce at 0x150CED8: x % of the base, shown as cut
  if (user.blossom_barrier_x > 0) {
    const auto blossom =
        static_cast<int32_t>(static_cast<double>(user.blossom_barrier_x) *
                             kBlossomBarrierRate * static_cast<double>(base));
    loss.hp = std::max(loss.hp - blossom, 0);
  }
  if (input.mp_burn > 0) {
    loss.mp_burned = std::min(input.mp_burn, std::max(user.mp - loss.mp, 0));
  }
  if (input.meso_guard > 0 && user.skills != nullptr) {
    loss.meso_cost = GetMesoGuardCost(*user.skills, input.meso_guard);
  }
  return loss;
}

MobHitLoss GetUnreplayedMobHitLoss(const SetDamagedUser& user,
                                   const SetDamagedMob& mob,
                                   const int32_t damage,
                                   const int32_t mp_burn) {
  MobHitLossInput input{.damage = damage,
                        .before_attr = damage,
                        .element = kElementNone,
                        .meso_guard = 0,
                        .mp_burn = damage > 0 ? mp_burn : 0,
                        .randoms = nullptr};
  if (damage > 0 && user.skills != nullptr &&
      Value(user.temporary, CharacterTemporaryStat::kMesoGuard) != 0) {
    input.meso_guard = GetMesoGuardReduce(*user.skills, user.money,
                                          static_cast<double>(damage));
  }
  return GetMobHitLoss(user, mob, input);
}

}  // namespace lonems::game::combat
