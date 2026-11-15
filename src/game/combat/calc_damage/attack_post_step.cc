#include "game/combat/calc_damage/attack_post_step.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

using skill::SkillId;

// dbl_1E023A0: the share of the damage each target index keeps under a5
constexpr std::array<double, 16> kDecRateByTarget = {
    0.666667, 0.222222, 0.074074, 0.024691, 0.00823, 0.002743,
    0.000914, 0.000305, 0.000102, 3.3e-05,  1.1e-05, 4e-06,
    1e-06,    0.0,      0.0,      1.0};
// dbl_1E02508: the piercing skills gain 20% per target passed
constexpr std::array<double, 16> kPierceRateByTarget = {
    1.0,      1.2,       1.44,       1.728,       2.0736,       2.48832,
    2.985984, 3.5831808, 4.29981696, 5.159780352, 6.1917364224, 0.0,
    0.0,      0.0,       0.0,        1.0};

// The melee final attacks pass AdjustDamageDecRate a5 0 (0x14E5AA2)
constexpr std::array kNoDecRateByTargetSkills = {
    SkillId::kFighterFinalAttack, SkillId::kHeroAdvancedFinalAttack,
    SkillId::kMichael2FinalAttack, SkillId::kMichael4AdvancedFinalAttack};

// SKILLENTRY::IsFinalAttack 0xC6E930: +20 of the skills a5 scales by target
constexpr int32_t kDecRateByTargetSkillType = 3;

// dbl_1AC79A8: the attacker's level counts a tenth in the basic attack share
constexpr double kShareLevelDivisor = 10.0;
// dbl_1AC81E0: the percent each extra target adds to the share
constexpr double kSharePerTarget = 20.0;

// CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 reads only this formula type
constexpr int32_t kEquipUpgradeLinearFormula = 1;
// CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 replaces only lines above 0
constexpr int32_t kAnyPositiveLine = 1;

// is_fire_magic_skill 0x1486B30
constexpr std::array kFireMagicSkills = {
    SkillId::kWizardFirePoisonFlameOrb,
    SkillId::kMageFirePoisonExplosion,
    SkillId::kArchmageFirePoisonMeteorShower13,
    SkillId::kArchmageFirePoisonParalyze,
    SkillId::kArchmageFirePoisonMeteorShower1007,
    SkillId::kArchmageFirePoisonFlameHaze,
};

// TryDoingMeleeAttack 0x14E01E7: the LP 672 sources that keep a5 on
constexpr std::array kDecRateByTargetSources = {SkillId::kHeroRagingBlow1008,
                                                SkillId::kHeroRagingBlow17};

// No sender line count passes 15
constexpr int32_t kMaxLines = static_cast<int32_t>(kMaxAttackHits);
// CUserLocal +0x7DC whose basic attack sends two lines (0x14E499B)
constexpr int32_t kDoubleStabAttackActionType = 10;
constexpr int32_t kDoubleStabLines = 2;
// The field type where neither sender copies for Shadow Partner (0x14E0270)
constexpr int32_t kNoShadowPartnerFieldType = 32;
// Shadow Partner, Larkness and the mech shots send each line twice
constexpr int32_t kDoubledCopies = 2;
// TryDoingMeleeAttack 0x14E2904: an Aran polearm basic attack's targets
constexpr int32_t kAranBasicAttackLevelStep = 20;
constexpr int32_t kAranBasicAttackTargets = 2;
// CField::FieldFactory case 56 builds CVoyageField, where 0x14E1B3B adds
constexpr int32_t kVoyageFieldType = 56;
// CVoyageField +6460, OnInitVoyageData 0x84BBBB's second u32, never sent
constexpr int32_t kUnsentVoyageMobCountBonus = 0;
// 0x14E1BC6: in field type 57 Fire Cannon counts targets at level 10
constexpr int32_t kFireCannonFixedLevelFieldType = 57;
constexpr int32_t kFireCannonFixedLevel = 10;

// is_weapon_charge_skill 0xC696C0
constexpr std::array kWeaponChargeSkills = {
    SkillId::kPageFlameCharge, SkillId::kPageBlizzardCharge,
    SkillId::kKnightLightningCharge, SkillId::kPaladinDivineCharge};
// is_Trinity_skill 0x4A19E0
constexpr std::array kTrinitySkills = {SkillId::kABurster4Trinity2Hits,
                                       SkillId::kABurster4Trinity3Hits,
                                       SkillId::kABurster4Trinity};
// CSkillInfo::IsIncAttackCountByEquipSkill 0xCD7A90 refuses these skills
constexpr std::array kNoIncAttackCountSkills = {
    SkillId::kHunterFinalAttackBow,
    SkillId::kBowMasterAdvancedFinalAttack,
    SkillId::kCrossbowmanFinalAttackCrossbow,
    SkillId::kMercedes2FinalAttackDualBowguns,
    SkillId::kMercedes4AdvancedFinalAttack,
    SkillId::kWildHunter2FinalAttack,
    SkillId::kWildHunter4AdvancedFinalAttack,
    SkillId::kCrossbowMasterSnipe,
    SkillId::kCaptainBrainScrambler,
    SkillId::kMercedes3AerialBarrage,
    SkillId::kKaiser4DragonBarrage,
    SkillId::kKaiser4DragonBarrageTransfiguration,
    SkillId::kZero4AdvancedEarthBreak,
    SkillId::kZero4AdvancedStormBreak,
    SkillId::kWizardFirePoisonIgnite,
    SkillId::kWizardThunderColdChillingStep,
    SkillId::kPhantom4RoseCarteFinale,
    SkillId::kPhantom4CarteRoseFinale,
    SkillId::kWildHunter3HuntingAssistantUnit,
    SkillId::kWildHunter4DrillSalvo,
    SkillId::kMechanic4DistortionBomb,
    SkillId::kKaiser4InfernoBreathTile,
    SkillId::kKaiser4InfernoBreath1105,
    SkillId::kKaiser4InfernoBreath1222,
    SkillId::kZero4MegaGroundbreakerElectricField,
    SkillId::kZero4SevereStormBreakShockField,
    SkillId::kBeastTamerMajesticTrumpet,
    SkillId::kBeastTamer2ThunderTrail,
    // CSkillInfo::IsIncAttackCountByEquipSkill+0x49 checks these three ids
    SkillId::kBMage3DarkShock20,
    SkillId::kWildHunterAnotherBite,
    SkillId::kMechanic4ApSalvoPlus1019,
};

struct HyperSkill {
  SkillId skill;
  SkillId hyper;
};
// CSkillInfo::GetAdvancedAttackCountHyperSkill 0xC6CDD0, emulated on every id
constexpr std::array kAttackCountHyperSkills = {
    HyperSkill{.skill = SkillId::kHeroRagingBlow17,
               .hyper = SkillId::kHeroRagingBlowExtraStrike},
    HyperSkill{.skill = SkillId::kHeroRagingBlow1008,
               .hyper = SkillId::kHeroRagingBlowExtraStrike},
    HyperSkill{.skill = SkillId::kPaladinBlast,
               .hyper = SkillId::kPaladinBlastExtraStrike},
    HyperSkill{.skill = SkillId::kPaladinHeavenHammer,
               .hyper = SkillId::kPaladinHeavenHammerExtraStrike},
    HyperSkill{.skill = SkillId::kArchmageFirePoisonMystEruption,
               .hyper = SkillId::kArchmageFirePoisonMistEruptionExtraStrike},
    HyperSkill{.skill = SkillId::kArchmageFirePoisonParalyze,
               .hyper = SkillId::kArchmageFirePoisonParalyzeExtraStrike},
    HyperSkill{.skill = SkillId::kArchmageThunderColdChainLightning,
               .hyper = SkillId::kArchmageThunderColdChainLightningExtraStrike},
    HyperSkill{.skill = SkillId::kBowMasterArrowStream,
               .hyper = SkillId::kBowMasterArrowStreamExtraStrike},
    HyperSkill{.skill = SkillId::kBowMasterHurricane1020,
               .hyper = SkillId::kBowMasterHurricaneSplitAttack},
    HyperSkill{.skill = SkillId::kCrossbowMasterPiercingArrow,
               .hyper = SkillId::kCrossbowMasterPiercingArrowExtraStrike},
    HyperSkill{.skill = SkillId::kShadowerBoomerangStab,
               .hyper = SkillId::kShadowerBoomerangStabExtraStrike},
    HyperSkill{.skill = SkillId::kDual4BloodyStorm,
               .hyper = SkillId::kDual5BloodyStormExtraStrike},
    HyperSkill{.skill = SkillId::kDual5PhantomBlow,
               .hyper = SkillId::kDual5PhantomBlowExtraStrike},
    HyperSkill{.skill = SkillId::kViperOctopunch,
               .hyper = SkillId::kViperOctopunchExtraStrike},
    HyperSkill{.skill = SkillId::kViperBuccaneerBlast,
               .hyper = SkillId::kViperBuccaneerBlastExtraStrike},
    HyperSkill{.skill = SkillId::kViperDoubleBlast,
               .hyper = SkillId::kViperBuccaneerBlastExtraStrike},
    HyperSkill{.skill = SkillId::kViperOctopunchOutrage,
               .hyper = SkillId::kViperOctopunchExtraStrike},
    HyperSkill{.skill = SkillId::kCaptainBrainScrambler,
               .hyper = SkillId::kCaptainBrainScramblerExtraStrike},
    HyperSkill{.skill = SkillId::kUnknownCannonShooter4Skill11,
               .hyper = SkillId::kCannonShooter4MonkeyMilitiaSplitter},
    HyperSkill{.skill = SkillId::kCannonShooter4CannonBazooka,
               .hyper = SkillId::kCannonShooter4CannonBazookaExtraStrike},
    HyperSkill{.skill = SkillId::kCannonShooter4MonkeyMilitia,
               .hyper = SkillId::kCannonShooter4MonkeyMilitiaSplitter},
    HyperSkill{.skill = SkillId::kJett4BackupBeatdown,
               .hyper = SkillId::kJett4BackupBeatdownExtraStrike},
    HyperSkill{.skill = SkillId::kJett4PlanetBuster,
               .hyper = SkillId::kJett4PlanetBusterExtraStrike},
    HyperSkill{.skill = SkillId::kSoulFighter4CrescentDivide,
               .hyper = SkillId::kSoulFighter4DivideAndPierceExtraStrike},
    HyperSkill{.skill = SkillId::kSoulFighter4SolarPierce,
               .hyper = SkillId::kSoulFighter4DivideAndPierceExtraStrike},
    HyperSkill{.skill = SkillId::kFlameWizardOrbitalFlame26,
               .hyper = SkillId::kFlameWizard4OrbitalFlameSplitAttack},
    HyperSkill{.skill = SkillId::kUnknownFlameWizard2Skill28,
               .hyper = SkillId::kFlameWizard4OrbitalFlameSplitAttack},
    HyperSkill{.skill = SkillId::kUnknownFlameWizard3Skill28,
               .hyper = SkillId::kFlameWizard4OrbitalFlameSplitAttack},
    HyperSkill{.skill = SkillId::kFlameWizard4FinalOrbitalFlame10,
               .hyper = SkillId::kFlameWizard4OrbitalFlameSplitAttack},
    HyperSkill{.skill = SkillId::kFlameWizard4BlazingExtinction11,
               .hyper = SkillId::kFlameWizard4BlazingExtinctionAddAttack},
    HyperSkill{.skill = SkillId::kWindBreaker4SpiralingVortex1002,
               .hyper = SkillId::kWindBreaker4SpiralingVortexExtraStrike},
    HyperSkill{.skill = SkillId::kNightWalker4QuintupleStar1002,
               .hyper = SkillId::kNightWalker4QuintupleStarCriticalChance},
    HyperSkill{.skill = SkillId::kStriker3Gale,
               .hyper = SkillId::kStriker4GaleExtraStrike},
    HyperSkill{.skill = SkillId::kStriker4Typhoon,
               .hyper = SkillId::kStriker4GaleExtraStrike},
    HyperSkill{.skill = SkillId::kStriker4Thunderbolt,
               .hyper = SkillId::kStriker4ThunderboltExtraStrike},
    HyperSkill{.skill = SkillId::kAran4FinalBlow5,
               .hyper = SkillId::kAran4FinalBlowBonus},
    HyperSkill{.skill = SkillId::kAran4ComboTempest,
               .hyper = SkillId::kAran4ComboTempestBonus},
    HyperSkill{.skill = SkillId::kAran4FinalBlow1013,
               .hyper = SkillId::kAran4FinalBlowBonus},
    HyperSkill{.skill = SkillId::kEvan10DarkFog,
               .hyper = SkillId::kEvan9DarkFogDamageSplit},
    HyperSkill{.skill = SkillId::kHidden4SpiritClaw,
               .hyper = SkillId::kHidden4SpiritClawExtraStrike},
    HyperSkill{.skill = SkillId::kDSlayer3CarrionBreath,
               .hyper = SkillId::kDSlayer4CarrionBreathExtraStrike},
    HyperSkill{.skill = SkillId::kDSlayer4DemonImpact,
               .hyper = SkillId::kDSlayer4DemonImpactExtraStrike},
    HyperSkill{.skill = SkillId::kMechanic4ApSalvoPlus1016,
               .hyper = SkillId::kMechanic4ApSalvoPlusExtraStrike},
    HyperSkill{.skill = SkillId::kHayato4Shinsoku,
               .hyper = SkillId::kHayato4ShinsokuExtraStrike},
    HyperSkill{.skill = SkillId::kHayato4HitokiriStrike,
               .hyper = SkillId::kHayato4HitokiriStrikeExtraStrike},
    HyperSkill{.skill = SkillId::kHayato4FalconDive,
               .hyper = SkillId::kHayato4FalconDiveExtraStrike},
    HyperSkill{.skill = SkillId::kKanna4VanquisherCharm,
               .hyper = SkillId::kKanna4VanquisherCharmExtraStrike},
    HyperSkill{.skill = SkillId::kMichael4FourPointAssault,
               .hyper = SkillId::kMichael4FourPointAssaultExtraStrike},
    HyperSkill{.skill = SkillId::kMichael4RadiantBlast,
               .hyper = SkillId::kMichael4RadiantBlastExtraStrike},
    HyperSkill{.skill = SkillId::kKaiser4GigasWave,
               .hyper = SkillId::kKaiser4GigasWaveBonusAttack},
    HyperSkill{.skill = SkillId::kKaiser4GigasWaveTransfiguration,
               .hyper = SkillId::kKaiser4GigasWaveBonusAttack},
    HyperSkill{.skill = SkillId::kABurster4Trinity2Hits,
               .hyper = SkillId::kABurster4TrinityExtraStrike},
    HyperSkill{.skill = SkillId::kABurster4Trinity3Hits,
               .hyper = SkillId::kABurster4TrinityExtraStrike},
    HyperSkill{.skill = SkillId::kABurster4Trinity,
               .hyper = SkillId::kABurster4TrinityExtraStrike},
    HyperSkill{.skill = SkillId::kBeastTamer2ThreePointPounce,
               .hyper = SkillId::kBeastTamer4ThreePointPounceExtraStrike},
    HyperSkill{.skill = SkillId::kBeastTamer3BabyBombers,
               .hyper = SkillId::kBeastTamer4FormationAttackSpread},
    HyperSkill{.skill = SkillId::kBeastTamer4FriendLauncher,
               .hyper = SkillId::kBeastTamer4FriendLauncherSpread},
    HyperSkill{.skill = SkillId::kBeastTamer4FriendLauncher2,
               .hyper = SkillId::kBeastTamer4FriendLauncherSpread},
    HyperSkill{.skill = SkillId::kBeastTamer4FriendLauncher3,
               .hyper = SkillId::kBeastTamer4FriendLauncherSpread},
    HyperSkill{.skill = SkillId::kBeastTamer4FriendLauncher4,
               .hyper = SkillId::kBeastTamer4FriendLauncherSpread},
};
// CSkillInfo::GetAdvancedBulletCountHyperSkill 0xC6CDA0
constexpr std::array kBulletCountHyperSkills = {
    HyperSkill{.skill = SkillId::kNightLordQuadStar,
               .hyper = SkillId::kNightLordQuadStarExtraStrike},
    HyperSkill{.skill = SkillId::kCannonShooter4CannonBarrage,
               .hyper = SkillId::kCannonShooter4CannonBarrageExtraStrike},
};

// BuckShot cast by these takes Master of the Sword's x (0x14E4D2C)
constexpr std::array kMasterOfTheSwordBuckShots = {
    SkillId::kSoulFighter2FallingMoon,
    SkillId::kSoulFighter4EquinoxCycleFallingMoon};
// TryDoingShootAttack 0x14F2838: no Shadow Partner copy for these
constexpr std::array kNoShadowPartnerShootSkills = {
    SkillId::kNightWalker2Vampire, SkillId::kNoviceEckhartVampire};
// TryDoingShootAttack 0x14F6074: the mech shots always send two copies
constexpr std::array kDoubledShootSkills = {SkillId::kMechanicHumanoidMech,
                                            SkillId::kMechanic3TankMech};

template <size_t N>
bool HasSkill(const std::array<SkillId, N>& ids, const int32_t skill_id) {
  return std::ranges::any_of(
      ids, [skill_id](const SkillId id) { return IsSkill(skill_id, id); });
}

template <size_t N>
const HyperSkill* FindHyperSkill(const std::array<HyperSkill, N>& table,
                                 const int32_t skill_id) {
  const auto found =
      std::ranges::find_if(table, [skill_id](const HyperSkill& hyper) {
        return IsSkill(skill_id, hyper.skill);
      });
  return found == table.end() ? nullptr : &*found;
}

// The learned level data of a skill, level 0 when not learned
LearnedSkill GetSkill(const CalcDamageSkillSource& skills, const SkillId id) {
  return skills.GetSkill(skill::SkillIdValue(id));
}

// CSkillInfo::IsIncAttackCountByEquipSkill 0xCD7A90: BasicStat incAttackCount
bool TakesIncAttackCount(const int32_t skill_id) {
  if (HasSkill(kNoIncAttackCountSkills, skill_id)) {
    return false;
  }
  if (skill_id == 0) {
    return true;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  return entry == nullptr || entry->skill_type() != kFinalAttackSkillType;
}

// CSkillInfo::GetAdvancedAttackCountByHyper 0xCE13C0
int32_t GetAdvancedAttackCountByHyper(const CalcDamageSkillSource& skills,
                                      const int32_t skill_id,
                                      const int32_t count) {
  const HyperSkill* hyper = FindHyperSkill(kAttackCountHyperSkills, skill_id);
  if (hyper == nullptr || skills.GetSkill(skill_id).level <= 0) {
    return count;
  }
  const LearnedSkill bonus = GetSkill(skills, hyper->hyper);
  if (!bonus.learned()) {
    return count;
  }
  return std::clamp(
      util::AddWrapped(count, std::max(bonus.data().attack_count(), 0)), 0,
      kMaxLines);
}

// CSkillInfo::GetBulletCount 0xCBF490, then GetAdvancedBulletCountByHyper
int32_t GetBulletCount(const CalcDamageSkillSource& skills,
                       const AttackCountInput& input) {
  if (input.entry == nullptr) {
    return 1;
  }
  const int32_t count =
      std::max(DamageBranchContext::LevelData(input.entry, input.skill_level)
                   .bullet_count(),
               1);
  const HyperSkill* hyper =
      FindHyperSkill(kBulletCountHyperSkills, input.skill_id);
  if (hyper == nullptr || skills.GetSkill(input.skill_id).level <= 0) {
    return count;
  }
  const LearnedSkill bonus = GetSkill(skills, hyper->hyper);
  if (!bonus.learned()) {
    return count;
  }
  return std::min(
      util::AddWrapped(count, std::max(bonus.data().bullet_count(), 0)),
      kMaxLines);
}

// The Crossbow Master Bolt Surplus step of all three senders (0x14E4A99)
int32_t AddBoltSurplus(const CalcDamageSkillSource& skills, const int32_t job,
                       const int32_t count) {
  if (job != job::JobId(job::Job::kCrossbowMaster) || count <= 1) {
    return count;
  }
  const LearnedSkill surplus =
      GetSkill(skills, SkillId::kCrossbowMasterBoltSurplus);
  if (!surplus.learned()) {
    return count;
  }
  return std::min(util::AddWrapped(count, surplus.data().x()), kMaxLines);
}

// TryDoingBox2DAttack 0x1549DDE: nX of rBuckShot at least 1, 1 without it
int32_t GetBuckShotX(const stat::TemporaryStats& temporary) {
  using stat::CharacterTemporaryStat;
  const int32_t level = temporary.GetValue(CharacterTemporaryStat::kBuckShot);
  const wz::SkillEntry* entry =
      level > 0 ? wz::SkillInfo::Get().GetSkill(
                      temporary.GetReason(CharacterTemporaryStat::kBuckShot))
                : nullptr;
  if (entry == nullptr) {
    return 1;
  }
  return std::max(DamageBranchContext::LevelData(entry, level).x(), 1);
}

// The BuckShot step of the melee and shoot senders (0x14E4CEC)
int32_t ApplyBuckShot(const CalcDamageSkillSource& skills,
                      const stat::TemporaryStats& temporary,
                      const int32_t count) {
  using stat::CharacterTemporaryStat;
  const int32_t level = temporary.GetValue(CharacterTemporaryStat::kBuckShot);
  if (level <= 0) {
    return count;
  }
  const int32_t reason = temporary.GetReason(CharacterTemporaryStat::kBuckShot);
  if (wz::SkillInfo::Get().GetSkill(reason) == nullptr) {
    return count;
  }
  int32_t times = GetBuckShotX(temporary);
  if (HasSkill(kMasterOfTheSwordBuckShots, reason)) {
    const LearnedSkill master =
        GetSkill(skills, SkillId::kSoulFighter4MasterOfTheSword);
    if (master.learned()) {
      times = std::max(master.data().x(), 1);
    }
  }
  return util::MulWrapped(count, times);
}

// TryDoingMeleeAttack 0x14E4E20: Finishing Blow under Battle Master
int32_t AddAttackCountX(const AttackCountInput& input, const int32_t count) {
  using stat::CharacterTemporaryStat;
  const stat::TemporaryStats& temporary = *input.temporary;
  const int32_t lines =
      temporary.GetValue(CharacterTemporaryStat::kAttackCountX);
  if (!job::IsJobBranch(input.job, job::Job::kBMage) ||
      !IsSkill(input.skill_id, SkillId::kBMage4FinishingBlow) || lines <= 0 ||
      !IsSkill(temporary.GetReason(CharacterTemporaryStat::kAttackCountX),
               SkillId::kBMage4BattleMaster)) {
    return count;
  }
  return util::AddWrapped(count, lines);
}

int32_t GetMeleeAttackCount(const AttackCountInput& input) {
  const CalcDamageSkillSource& skills = *input.skills;
  int32_t count = 1;
  if (input.entry == nullptr) {
    if (input.attack_action_type == kDoubleStabAttackActionType) {
      count = kDoubleStabLines;
    }
  } else {
    count =
        std::max(DamageBranchContext::LevelData(input.entry, input.skill_level)
                     .attack_count(),
                 1);
  }
  if (IsReflectBombSkill(input.skill_id)) {
    count = 1;
  }
  if (HasSkill(kWeaponChargeSkills, input.skill_id) ||
      IsSkill(input.skill_id, SkillId::kPaladinBlast)) {
    const LearnedSkill charge =
        GetSkill(skills, SkillId::kPaladinAdvancedCharge);
    if (charge.learned()) {
      count = std::min(util::AddWrapped(count, charge.data().attack_count()),
                       kMaxLines);
    }
  } else if (IsSkill(input.skill_id, SkillId::kStriker4Annihilate)) {
    // SecondaryStat::_ZtlSecureGet_mIgnoreTargetDEF_ 0xC73240 reads SS +7956
    count = util::AddWrapped(
        count, input.temporary->GetExtra(
                   stat::CharacterTemporaryStat::kIgnoreTargetDEF, 0));
  }
  count = AddBoltSurplus(skills, input.job, count);
  if (input.skill_level > 0) {
    count = GetAdvancedAttackCountByHyper(skills, input.skill_id, count);
  }
  count = ApplyBuckShot(skills, *input.temporary, count);
  return AddAttackCountX(input, count);
}

int32_t GetShootAttackCount(const AttackCountInput& input) {
  const CalcDamageSkillSource& skills = *input.skills;
  int32_t count = 1;
  if (input.entry != nullptr) {
    count =
        std::max(DamageBranchContext::LevelData(input.entry, input.skill_level)
                     .attack_count(),
                 1);
  }
  if (input.skill_level > 0) {
    count = GetAdvancedAttackCountByHyper(skills, input.skill_id, count);
  }
  count = ApplyBuckShot(skills, *input.temporary, count);
  return AddBoltSurplus(skills, input.job, count);
}

int32_t GetMagicAttackCount(const AttackCountInput& input) {
  const CalcDamageSkillSource& skills = *input.skills;
  const wz::SkillLevelData data =
      DamageBranchContext::LevelData(input.entry, input.skill_level);
  int32_t count = std::clamp(data.attack_count(), 1, kMaxLines);
  if (IsSkill(input.skill_id, SkillId::kLuminous2SylvanLance)) {
    count = data.bullet_count();
  }
  const int32_t vengeance = input.temporary->GetValue(
      stat::CharacterTemporaryStat::kVengeanceOfAngel);
  if (vengeance != 0 && IsSkill(input.skill_id, SkillId::kBishopAngelRay)) {
    if (const wz::SkillEntry* indignant = wz::SkillInfo::Get().GetSkill(
            skill::SkillIdValue(SkillId::kBishopRighteouslyIndignant))) {
      count = util::AddWrapped(
          count, DamageBranchContext::LevelData(indignant, vengeance).y());
    }
  }
  if (input.skill_level > 0) {
    count = GetAdvancedAttackCountByHyper(skills, input.skill_id, count);
  }
  return AddBoltSurplus(skills, input.job, count);
}

// TryDoingBodyAttack 0x151BCCD: max(attackCount, 1) with no other step
int32_t GetBodyAttackCount(const AttackCountInput& input) {
  if (input.entry == nullptr) {
    return 1;
  }
  return std::max(DamageBranchContext::LevelData(input.entry, input.skill_level)
                      .attack_count(),
                  1);
}

// The Shadow Partner flag each sender reads before its copies
bool HasShadowPartner(const AttackCountInput& input) {
  if (input.temporary->GetValue(stat::CharacterTemporaryStat::kShadowPartner) ==
          0 ||
      input.field_type == kNoShadowPartnerFieldType) {
    return false;
  }
  return input.type != AttackType::kShoot ||
         !HasSkill(kNoShadowPartnerShootSkills, input.skill_id);
}

int32_t GetCopies(const AttackCountInput& input, const bool shadow_partner) {
  switch (input.type) {
    case AttackType::kShoot:
      return (shadow_partner && !IsMirrorExceptedSkill(input.skill_id)) ||
                     HasSkill(kDoubledShootSkills, input.skill_id)
                 ? kDoubledCopies
                 : 1;
    case AttackType::kMagic:
      return IsLarknessMultiple(input.skill_id, input.job, *input.temporary)
                 ? kDoubledCopies
                 : 1;
    case AttackType::kBody:
      // TryDoingBodyAttack 0x151BD01 copies for Shadow Partner alone
      return shadow_partner && !IsMirrorExceptedSkill(input.skill_id)
                 ? kDoubledCopies
                 : 1;
    default:
      return (shadow_partner && !IsMirrorExceptedSkill(input.skill_id)) ||
                     IsLarknessMultiple(input.skill_id, input.job,
                                        *input.temporary)
                 ? kDoubledCopies
                 : 1;
  }
}

// get_max_mob_count 0xCC8CB0 at least 1, as each sender clamps it
int32_t GetSkillTargets(const wz::SkillEntry& entry, const int32_t level,
                        const int32_t target_plus) {
  return std::clamp(GetMaxMobCount(entry, level, target_plus), 1, kMaxLines);
}

int32_t GetMaxTargets(const AttackCountInput& input) {
  if (input.entry == nullptr) {
    // TryDoingMeleeAttack 0x14E2904: only an Aran polearm basic attack
    if (input.type != AttackType::kShoot && input.type != AttackType::kMagic &&
        job::IsAranJob(input.job) &&
        input.weapon_type == static_cast<int32_t>(item::WeaponType::kPolearm)) {
      return std::min(
          input.level / kAranBasicAttackLevelStep + kAranBasicAttackTargets,
          kMaxLines);
    }
    return 1;
  }
  const wz::SkillLevelData data =
      DamageBranchContext::LevelData(input.entry, input.skill_level);
  switch (input.type) {
    case AttackType::kShoot:
      return GetSkillTargets(*input.entry, input.skill_level,
                             input.target_plus);
    case AttackType::kMagic: {
      const int32_t vengeance = input.temporary->GetValue(
          stat::CharacterTemporaryStat::kVengeanceOfAngel);
      if (vengeance != 0 && IsSkill(input.skill_id, SkillId::kBishopAngelRay)) {
        if (const wz::SkillEntry* indignant = wz::SkillInfo::Get().GetSkill(
                skill::SkillIdValue(SkillId::kBishopRighteouslyIndignant))) {
          return GetSkillTargets(*indignant, vengeance, input.target_plus);
        }
      }
      return GetSkillTargets(*input.entry, input.skill_level,
                             input.target_plus);
    }
    default:
      break;
  }
  if (IsSkill(input.skill_id, SkillId::kCommon2FireCannon)) {
    if (input.field_type == kFireCannonFixedLevelFieldType) {
      return GetSkillTargets(*input.entry, kFireCannonFixedLevel,
                             input.target_plus);
    }
    const int32_t targets =
        GetSkillTargets(*input.entry, input.skill_level, input.target_plus);
    return input.field_type == kVoyageFieldType
               ? std::min(targets + kUnsentVoyageMobCountBonus, kMaxLines)
               : targets;
  }
  // TryDoingMeleeAttack 0x14E0E82: the skills with a rect use get_max_mob_count
  const bool has_rect = data.lt_x() < data.rb_x() && data.lt_y() < data.rb_y();
  if (!has_rect) {
    return std::clamp(data.mob_count(), 1, kMaxLines);
  }
  if (HasSkill(kTrinitySkills, input.skill_id)) {
    return 1;
  }
  return GetSkillTargets(*input.entry, input.skill_level, input.target_plus);
}

// TryDoingMagicAttack 0x14FD8BA: zmin(found mobs, Enrage n % 100)
int32_t GetEnrageMaxTargets(const AttackCountInput& input) {
  const int32_t targets = GetMaxTargets(input);
  const int32_t enrage =
      input.temporary->GetValue(stat::CharacterTemporaryStat::kEnrage);
  return enrage == 0 ? targets : std::min(targets, enrage % kEnrageRateScale);
}

}  // namespace

bool AdjustDamageDecRate(const int32_t skill_id, const int32_t x,
                         const size_t target_index, const bool by_target_rate,
                         const std::span<int32_t, kMaxAttackHits> lines) {
  if (target_index >= kDecRateByTarget.size()) {
    return false;
  }
  const auto target = static_cast<int32_t>(target_index);
  double rate = 0.0;
  bool stop = false;
  if (by_target_rate) {
    rate = kDecRateByTarget[target_index];
  } else if (IsAnySkill(skill_id, {SkillId::kCrossbowMasterPiercingArrow,
                                   SkillId::kSniperDragonBreath,
                                   SkillId::kWildHunter2Ricochet})) {
    rate = kPierceRateByTarget[target_index];
  } else if (IsSkill(skill_id, SkillId::kSniperExplosiveBolt)) {
    rate = target == 0 ? static_cast<double>(x) / kPercent : 1.0;
    stop = target == 0 && lines[0] == 0;
  } else if (IsSkill(skill_id, SkillId::kHunterArrowBomb)) {
    rate = static_cast<double>(x) / kPercent;
    stop = target == 0 && lines[0] == 0;
  } else if (IsAnySkill(skill_id, {SkillId::kArchmageThunderColdChainLightning,
                                   SkillId::kEvan10Blaze,
                                   SkillId::kLuminous4Reflection})) {
    const int32_t left =
        util::SubWrapped(kPercentRate, util::MulWrapped(target, x));
    rate = static_cast<double>(std::min(left, kPercentRate)) / kPercent;
  } else {
    return false;
  }
  for (int32_t& line : lines) {
    line = util::TruncateToInt32(static_cast<double>(line) * rate);
  }
  return stop;
}

bool IsMeleeDamageDecRateByTarget(const int32_t skill_id,
                                  const int32_t skill_type, const int32_t job,
                                  const int32_t final_attack_source_skill) {
  if (HasSkill(kNoDecRateByTargetSkills, skill_id)) {
    return false;
  }
  return skill_type == kDecRateByTargetSkillType &&
         (HasSkill(kDecRateByTargetSources, final_attack_source_skill) ||
          job::IsMichaelJob(job) || job::IsDualJob(job));
}

bool IsDamageSharedSkillForAran(const int32_t skill_id, const int32_t job) {
  return skill_id == 0 && !job::IsAranJob(job);
}

double GetSharedDamageRate(const int32_t level, const int32_t target_count,
                           const int32_t cleaving_blows_x) {
  const double others = static_cast<double>(util::SubWrapped(target_count, 1));
  const double shared =
      ((static_cast<double>(level) / kShareLevelDivisor + kSharePerTarget) *
           others / kPercent +
       1.0) /
      static_cast<double>(target_count);
  return (1.0 - shared) * static_cast<double>(cleaving_blows_x) / kPercent +
         shared;
}

int32_t GetMobTemplateFixedDamage(const int32_t fixed_damage,
                                  const int32_t fixed_damage_r,
                                  const int32_t max_hp) {
  if (fixed_damage_r <= 0 || max_hp <= 0) {
    return fixed_damage;
  }
  return util::TruncateToInt32(std::ceil(static_cast<double>(fixed_damage_r) *
                                         static_cast<double>(max_hp) /
                                         kPercent));
}

int32_t GetMobFixedDamage(const wz::MobTemplate& mob,
                          const int32_t client_max_hp) {
  return GetMobTemplateFixedDamage(mob.fixed_damage(), mob.fixed_damage_r(),
                                   client_max_hp);
}

bool IsVulnerableTo(const bool only_normal_attack,
                    const std::span<const int32_t> selected_skills,
                    const int32_t skill_id) {
  if (only_normal_attack && skill_id > 0) {
    return false;
  }
  return selected_skills.empty() ||
         std::ranges::contains(selected_skills, skill_id);
}

bool IsVulnerableTo(const wz::MobTemplate& mob, const int32_t skill_id) {
  return IsVulnerableTo(mob.only_normal_attack() != 0,
                        mob.damaged_by_selected_skills(), skill_id);
}

std::optional<int32_t> GetEquipUpgradeAttackLine(
    const wz::EquipUpgradeFormula& attack, const std::optional<int32_t> count,
    const int32_t line) {
  if (line <= 0 || attack.type != kEquipUpgradeLinearFormula) {
    return std::nullopt;
  }
  if (!count || *count < 0) {
    return 0;
  }
  const int32_t value =
      util::AddWrapped(attack.arg1, util::MulWrapped(*count, attack.arg2));
  if (value < attack.arg3) {
    return attack.arg3;
  }
  return value > attack.arg4 ? attack.arg4 : value;
}

bool IsFireMagicSkill(const int32_t skill_id) {
  return std::ranges::any_of(kFireMagicSkills, [skill_id](const SkillId id) {
    return IsSkill(skill_id, id);
  });
}

std::optional<ManaBurn> GetManaBurn(const CalcDamageSkillSource& skills,
                                    const AttackType type, const int32_t job,
                                    const int32_t skill_id) {
  if (type != AttackType::kMagic || !job::IsMage1Job(job) || skill_id == 0 ||
      !IsFireMagicSkill(skill_id)) {
    return std::nullopt;
  }
  const LearnedSkill burn =
      skills.GetSkill(skill::SkillIdValue(SkillId::kMageFirePoisonManaBurn));
  if (!burn.learned()) {
    return std::nullopt;
  }
  const wz::SkillLevelData data = burn.data();
  // get_rand_range(100, 0) < nProp arms it, and a line needs nX above 0
  if (data.prop() <= 0 || data.x() <= 0) {
    return std::nullopt;
  }
  return ManaBurn{.x = data.x(),
                  .z = std::clamp(data.z(), 0, kPercentRate),
                  .w = std::max(data.w(), 0)};
}

std::optional<int32_t> GetManaBurnLine(const ManaBurn& burn, const int32_t mp,
                                       const int32_t max_mp) {
  // fcompp at 0x150075B: mp / 0 passes only as +inf, never as NaN or -inf
  if (max_mp == 0) {
    if (mp <= 0) {
      return std::nullopt;
    }
  } else if (static_cast<double>(burn.z) >=
             static_cast<double>(mp) / static_cast<double>(max_mp) * kPercent) {
    return std::nullopt;
  }
  return util::TruncateToInt32(
      static_cast<double>(util::MulWrapped(mp, burn.x)) / kPercent *
      static_cast<double>(burn.w));
}

AttackCount GetAttackCount(const AttackCountInput& input) {
  AttackCount count;
  // 0x15178D0: max(attackCount, 1) with the hyper, the atom's whole hit list
  if (input.non_target_force_atom) {
    count.attack_count = input.entry == nullptr
                             ? 1
                             : std::max(DamageBranchContext::LevelData(
                                            input.entry, input.skill_level)
                                            .attack_count(),
                                        1);
    if (input.skill_level > 0 && input.skills != nullptr) {
      count.attack_count = GetAdvancedAttackCountByHyper(
          *input.skills, input.skill_id, count.attack_count);
    }
    count.lines = std::min(count.attack_count, kMaxLines);
    count.max_targets = kMaxLines;
    return count;
  }
  // 0x1516350 and 0x15420C0: max(attackCount, 1), no copies, no other step
  if (IsForceAtomAttackSkill(input.skill_id) || input.area_dot) {
    if (input.area_dot) {
      count.max_targets = GetEnrageMaxTargets(input);
    }
    count.attack_count = input.entry == nullptr
                             ? 1
                             : std::max(DamageBranchContext::LevelData(
                                            input.entry, input.skill_level)
                                            .attack_count(),
                                        1);
    count.lines = std::min(count.attack_count, kMaxLines);
    return count;
  }
  // OnSoulBombAttack 0x1544B25: max(attackCount, 1) min 15, mobCount in all
  if (IsSkill(input.skill_id, SkillId::kKanna2SoulBomb) &&
      input.entry != nullptr) {
    const wz::SkillLevelData data =
        DamageBranchContext::LevelData(input.entry, input.skill_level);
    count.attack_count = std::clamp(data.attack_count(), 1, kMaxLines);
    count.lines = count.attack_count;
    count.max_targets = std::clamp(data.mob_count(), 0, kMaxLines);
    return count;
  }
  // TryDoingDropTargetAttack 0x1522C1E: attackCount [1, 20], mobCount [1, 15]
  if (IsSoulShearSkill(input.skill_id) && input.entry != nullptr) {
    const wz::SkillLevelData data =
        DamageBranchContext::LevelData(input.entry, input.skill_level);
    count.attack_count = std::clamp(data.attack_count(), 1,
                                    static_cast<int32_t>(kMaxSoulShearDrops));
    count.lines = std::min(count.attack_count, kMaxLines);
    count.max_targets = std::clamp(data.mob_count(), 1, kMaxLines);
    return count;
  }
  // TryDoingMeleeAttackOnMob 0x1520DF7: raw attackCount, mobCount, cut at 15
  if (IsBeastTamerHawkAttackSkill(input.skill_id) && input.entry != nullptr) {
    const wz::SkillLevelData data =
        DamageBranchContext::LevelData(input.entry, input.skill_level);
    count.attack_count = data.attack_count();
    count.lines = std::clamp(count.attack_count, 0, kMaxLines);
    count.max_targets = std::clamp(data.mob_count(), 0, kMaxLines);
    return count;
  }
  const int32_t inc_attack_count =
      TakesIncAttackCount(input.skill_id) && !input.zero_sub
          ? input.inc_attack_count
          : 0;
  // 0x1549DBC: (inc + attackCount) x BuckShot, no bullets or copies
  if (input.box_attack) {
    int32_t attack_count = input.entry == nullptr
                               ? 1
                               : std::max(DamageBranchContext::LevelData(
                                              input.entry, input.skill_level)
                                              .attack_count(),
                                          1);
    if (input.skill_level > 0) {
      attack_count = GetAdvancedAttackCountByHyper(
          *input.skills, input.skill_id, attack_count);
    }
    count.attack_count =
        util::MulWrapped(util::AddWrapped(inc_attack_count, attack_count),
                         GetBuckShotX(*input.temporary));
    count.lines = GetAttackCountLines(count, count.attack_count);
    count.max_targets = GetMaxTargets(input);
    return count;
  }
  count.shadow_partner = HasShadowPartner(input);
  count.copies = GetCopies(input, count.shadow_partner);
  count.inc_attack_count = inc_attack_count;
  switch (input.type) {
    case AttackType::kShoot:
      count.attack_count = util::MulWrapped(
          GetBulletCount(*input.skills, input), GetShootAttackCount(input));
      break;
    case AttackType::kMagic:
      count.attack_count = GetMagicAttackCount(input);
      break;
    case AttackType::kBody:
      count.attack_count = GetBodyAttackCount(input);
      break;
    default:
      count.attack_count = GetMeleeAttackCount(input);
      break;
  }
  count.lines = GetAttackCountLines(count, count.attack_count);
  count.max_targets = GetEnrageMaxTargets(input);
  return count;
}

int32_t GetForceAtomBatchAtoms(const AttackCount& count,
                               const int32_t hit_count) {
  const int32_t per_atom = std::max(count.attack_count, 1);
  if (hit_count <= 0 || hit_count > kMaxLines) {
    return 0;
  }
  if (hit_count % per_atom == 0) {
    return hit_count / per_atom;
  }
  return hit_count == kMaxLines ? (hit_count + per_atom - 1) / per_atom : 0;
}

int32_t GetAttackCountLines(const AttackCount& count,
                            const int32_t attack_count) {
  return std::clamp(
      util::AddWrapped(count.inc_attack_count,
                       util::MulWrapped(count.copies, attack_count)),
      0, kMaxLines);
}

SummonedAttackCount GetSummonedAttackCount(
    const SummonedAttackCountInput& input) {
  SummonedAttackCount count;
  // LoadAttackInfo 0xD65110 or is_diff_attack_info_skill_level's nMobCount
  const int32_t mob_count =
      std::max({1, input.level_mob_count, input.info_mob_count});
  count.max_targets =
      std::clamp(util::AddWrapped(mob_count, std::max(input.target_plus, 0)), 1,
                 kMaxLines);
  // A summon with no attack info keeps its level data's attackCount
  int32_t lines = input.info_attack_count > 0
                      ? input.info_attack_count
                      : std::max(input.level_attack_count, 1);
  if (input.skill_level > 0) {
    lines = GetAdvancedAttackCountByHyper(*input.skills, input.skill_id, lines);
  }
  // 0xD5619F: Rolling Rainbow under BuckShot multiplies its lines
  if (IsSkill(input.skill_id, SkillId::kCannonShooter4RollingRainbow)) {
    lines = ApplyBuckShot(*input.skills, *input.temporary, lines);
  }
  count.lines = std::clamp(lines, 1, kMaxLines);
  return count;
}

bool HasAdvancedCountHyperSkill(const int32_t skill_id) {
  return FindHyperSkill(kAttackCountHyperSkills, skill_id) != nullptr ||
         FindHyperSkill(kBulletCountHyperSkills, skill_id) != nullptr;
}

bool IsSingleCountOnNonBoss(const AttackType type, const int32_t skill_id) {
  return type != AttackType::kShoot && type != AttackType::kMagic &&
         IsSkill(skill_id, SkillId::kPaladinHeavenHammer);
}

bool IsSingleLineOnNonBossFirst(const AttackType type, const int32_t skill_id) {
  return type == AttackType::kShoot &&
         IsAnySkill(skill_id, {SkillId::kCrossbowMasterSnipe,
                               SkillId::kCaptainBrainScrambler});
}

bool IsBeastTamerHawkAttackSkill(const int32_t skill_id) {
  return IsAnySkill(skill_id, {SkillId::kBeastTamer3BabyBombers,
                               SkillId::kBeastTamer3DefensiveFormation});
}

size_t GetMaxSentAttackHits(const AttackCount& count,
                            const CalcDamageSkillSource& skills,
                            const AttackType type, const int32_t skill_id,
                            const int32_t job) {
  const auto hits = static_cast<size_t>(std::max(count.lines, 1));
  // 0x15006E2: no line past the 15th
  if (hits < kMaxAttackHits && GetManaBurn(skills, type, job, skill_id)) {
    return hits + 1;
  }
  return hits;
}

void ApplyAttackPostStep(const AttackPostStep& step,
                         const std::span<int32_t, kMaxAttackHits> lines) {
  const size_t hit_count = std::min(step.hit_count, lines.size());
  if (step.mana_burn_line && hit_count > 0) {
    lines[hit_count - 1] = step.mana_burn_damage;
  }
  if (step.dec_rate) {
    // The sender's target loop already ended where this returns true
    static_cast<void>(AdjustDamageDecRate(step.skill_id, step.skill_x,
                                          step.target_index,
                                          step.by_target_rate, lines));
  }
  if (step.shared_rate) {
    for (int32_t& line :
         lines.first(std::min(step.shared_lines, lines.size()))) {
      line =
          util::TruncateToInt32(static_cast<double>(line) * *step.shared_rate);
    }
  }
  for (size_t index = 0; index < hit_count; ++index) {
    int32_t& line = lines[index];
    if (step.fixed_damage > 0 && line > 0) {
      line = step.fixed_damage;
    }
    if (!step.vulnerable) {
      line = 0;
    }
    // 0x1501518: Mana Burn's line at 0 or below skips the upgrade and weapon
    if (step.mana_burn_line && index + 1 == hit_count && line <= 0) {
      continue;
    }
    if (step.equip_upgrade) {
      if (const std::optional<int32_t> upgraded = GetEquipUpgradeAttackLine(
              *step.equip_upgrade, step.equip_upgrade_count, line)) {
        line = *upgraded;
      }
    }
    if (step.weapon_refused) {
      line = 0;
    }
  }
}

int32_t GetForcedAttackLine(const AttackPostStep& step) {
  if (!step.vulnerable || step.weapon_refused) {
    return 0;
  }
  const int32_t line = step.fixed_damage > 0 ? step.fixed_damage : 0;
  if (step.equip_upgrade) {
    if (const std::optional<int32_t> upgraded = GetEquipUpgradeAttackLine(
            *step.equip_upgrade, step.equip_upgrade_count, kAnyPositiveLine)) {
      return *upgraded;
    }
  }
  return line;
}

}  // namespace lonems::game::combat
