#include "game/combat/combat.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/new_character.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/grenade.h"
#include "game/constants/skill/combat_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

// The Larkness skill kind is the hundreds digit of the id
constexpr int32_t kLarknessDigitDivisor = 100;
constexpr int32_t kLarknessDigitModulo = 10;
// is_larkness_light_skill 0xC6DF10: the hundreds digit of the id is 1
constexpr int32_t kLarknessLightDigit = 1;
// is_larkness_dark_skill 0xC6DF80: the hundreds digit of the id is 2
constexpr int32_t kLarknessDarkDigit = 2;
// is_larkness_mix_skill 0xC6DFF0: the hundreds digit of the id is 3
constexpr int32_t kLarknessMixDigit = 3;

// A Luminous skill (root 27xx or 2004) whose hundreds digit is digit
bool IsLarknessDigitSkill(const int32_t skill_id, const int32_t digit) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return (job::IsJobBranch(root, job::Job::kLuminous) ||
          root == job::JobId(job::Job::kLuminousJr)) &&
         skill_id / kLarknessDigitDivisor % kLarknessDigitModulo == digit;
}

// is_super_nova_skill 0xC6CB90
constexpr std::array kSuperNovaSkills = {4221052, 65121052};

// CUser::OnEffect 0x14659E0 case 1 reads a field after the skill level for
// these (0x1466A48 to 0x1466F96), which no CP 143 sender writes
constexpr auto kSkillUseExtraFieldSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kEvan8DragonFury,
    skill::SkillId::kDarkKnightFinalPact16,
    skill::SkillId::kDual4ChainsOfHell,
    skill::SkillId::kSniperHookshot,
    skill::SkillId::kRangerHookshot,
    skill::SkillId::kCitizenCallOfTheHunter,
    skill::SkillId::kCitizenCapture,
});
// 0x14659E0 case 1 shows these at 0x1466BC2 before is_unregisterd_skill
constexpr auto kSkillUseGuildSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kGuildRiseMinions,
    skill::SkillId::kGuildMorePartyPlay,
    skill::SkillId::kGuildISummonThee,
    skill::SkillId::kGuildGuildMeetUp,
});
// get_ropeconnect_skill_id 0xC6EC30, read back at 0x14670C9
constexpr auto kRopeConnectSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kKaiserJrVerticalGrapple,
    skill::SkillId::kABursterJrGrapplingHeart,
});
// SendBlinkLgihtEffectRequest 0x1532A10 senders, read back at 0x14670DF
constexpr auto kBlinkSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kLuminousJrFlashBlink,
    skill::SkillId::kStrikerFlash,
    skill::SkillId::kHiddenJrFoxTrot,
    skill::SkillId::kJettVortexJump,
});
// SendRopeConnectEffectRequest 0x1532B00: the start y, then the rope's x, y
constexpr size_t kRopeConnectPoints = 3;
// CUserLocal::SendBlinkLgihtEffectRequest 0x1532A10: origin and destination
constexpr size_t kBlinkPoints = 4;
// DoActiveSkill_RepeatSkill 0x1548436: the repeat point
constexpr size_t kSuperNovaPoints = 2;
// is_unregisterd_skill 0xC6E760: root 9xxx, except the event root 9500
constexpr int32_t kUnregisterdSkillDivisor = 10'000'000;
constexpr int32_t kUnregisterdSkillDigit = 9;
constexpr int32_t kEventSkillRoot = 9500;

template <size_t N>
bool ContainsSkill(const std::array<skill::SkillId, N>& ids,
                   const int32_t skill_id) {
  return std::ranges::contains(ids, static_cast<skill::SkillId>(skill_id));
}

// is_unregisterd_skill 0xC6E760, the client's spelling
bool IsUnregisterdSkill(const int32_t skill_id) {
  return (skill_id <= 0 || skill::GetSkillRoot(skill_id) != kEventSkillRoot) &&
         skill_id / kUnregisterdSkillDivisor == kUnregisterdSkillDigit;
}

size_t GetSkillEffectPointCount(const SkillEffectLayout layout) {
  switch (layout) {
    case SkillEffectLayout::kRopeConnect:
      return kRopeConnectPoints;
    case SkillEffectLayout::kBlink:
    case SkillEffectLayout::kDarkShock:
      return kBlinkPoints;
    case SkillEffectLayout::kSuperNova:
      return kSuperNovaPoints;
    case SkillEffectLayout::kSkillUse:
    case SkillEffectLayout::kRadiantDriverRush:
    case SkillEffectLayout::kUnsupported:
      return 0;
  }
  return 0;
}

// A skill TryDoingRepeatSkill 0x15565A0 attacks with while a stat's n is set
struct TemporaryStatRepeat {
  skill::SkillId skill;
  stat::CharacterTemporaryStat stat;
};
// 0x15565A0 cases, 80010019 left out since Skill.wz lacks it
constexpr std::array<TemporaryStatRepeat, 5> kTemporaryStatRepeats = {{
    {.skill = skill::SkillId::kDSlayer4DarkMetamorphosis,
     .stat = stat::CharacterTemporaryStat::kDevilishPower},
    {.skill = skill::SkillId::kArchmageFirePoisonInfernoAura,
     .stat = stat::CharacterTemporaryStat::kFireAura},
    {.skill = skill::SkillId::kKanna4BlackheartedCurse,
     .stat = stat::CharacterTemporaryStat::kNautilusFinalAttack},
    {.skill = skill::SkillId::kUnknownHayatoJrSkill1186,
     .stat = stat::CharacterTemporaryStat::kHiddenPossession},
    {.skill = skill::SkillId::kHayato3BattoujutsuSoul,
     .stat = stat::CharacterTemporaryStat::kHiddenPossession},
}};

// TryDoingSiegeMelee 0x154B1AA: a 42111007 key waits 210 ms after the last
constexpr std::chrono::milliseconds kDemonFuryAttackInterval{210};

// tSubTime (SKILLLEVELDATA +492), the gap between two repeat attacks
std::chrono::milliseconds GetRepeatSubTime(const int32_t skill_id,
                                           const wz::SkillLevelData& level) {
  if (IsSkill(skill_id, skill::SkillId::kKanna3DemonFury)) {
    return kDemonFuryAttackInterval;
  }
  return std::chrono::milliseconds{std::max<int64_t>(
      level.sub_time(), constants::kMinRepeatAttackInterval.count())};
}

// is_rush_bomb_skill 0xC6B140 compares these (immediates 0xC6B144-0xC6B1A9)
constexpr std::array<int32_t, 17> kRushBombSkills = {
    2221012,  5101012,  5101014,   5301001,   12121001, 14111022,
    27121201, 31201001, 40021186,  42120003,  61111100, 61111111,
    61111113, 61111218, 101120200, 101120203, 101120205};

struct MaxKeydownHoldTime {
  int32_t skill_id = 0;
  std::chrono::milliseconds max_hold{0};
};
// get_max_keydownhold_time 0x15305C0: TryDoingPreparedSkill ends the hold
constexpr std::array kMaxKeydownHoldTimes = {
    MaxKeydownHoldTime{
        .skill_id = skill::SkillIdValue(skill::SkillId::kDAvenger3VitalityVeil),
        .max_hold = std::chrono::milliseconds{8000}},
};

// is_reflect_bomb_skill 0xC6B1D0
constexpr std::array kReflectBombSkills = {
    skill::SkillIdValue(skill::SkillId::kDAvenger2BatSwarm),
    skill::SkillIdValue(skill::SkillId::kKaiser3WingBeat1100),
    skill::SkillIdValue(skill::SkillId::kKaiser3WingBeatTransfiguration),
    skill::SkillIdValue(skill::SkillId::kKaiser3WingBeat1113),
    skill::SkillIdValue(skill::SkillId::kKaiser3WingBeat1218)};

// is_keydown_skill_rect_move_xy 0xC6B800
constexpr std::array<int32_t, 2> kKeydownRectMoveSkills = {13111020, 112111016};

// is_zero_skill 0xC6D5E0 compares skill id / 10000 with these jobs
constexpr std::array<int32_t, 5> kZeroSkillJobs = {10000, 10100, 10110, 10111,
                                                   10112};
constexpr int32_t kSkillJobDivisor = 10000;

// The sender writes this point after the targets in place of GetPos (0x157F4D1)
constexpr int32_t kZeroAirRiotShockWave = 101000102;
// CUserRemote::OnAttack 0x1577640 reads two u32 after the targets for these
constexpr int32_t kZeroShadowStrikeBlade = 101000202;
// CUserRemote::OnAttack 0x1577640 reads a u8 count per target, not a crit
constexpr std::array<int32_t, 2> kSoulShearSkills = {
    skill::SkillIdValue(skill::SkillId::kKanna3SoulShear),
    skill::SkillIdValue(skill::SkillId::kCommon2SoulShear)};

// CUserLocal::DoActiveSkill_Prepare 0x153C6E0 sends a position for this
constexpr int32_t kPreparePositionSkill = 14121004;

// is_use_bullet_melee_attack 0x1486C30
constexpr auto kUseBulletMeleeAttackSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kNightWalker3ShadowSpark1022,
    skill::SkillId::kNightWalker3ShadowSpark1023,
    skill::SkillId::kNightWalker4ShadowStitch,
    skill::SkillId::kNightWalker4Dominion,
    skill::SkillId::kUnknownNightWalkerSkill28,
    skill::SkillId::kUnknownNightWalkerSkill29,
});
// is_noconsume_usebullet_melee_attack 0x1486C70
constexpr auto kNoconsumeUsebulletMeleeAttackSkills =
    std::to_array<skill::SkillId>({
        skill::SkillId::kUnknownNightWalkerSkill28,
        skill::SkillId::kUnknownNightWalkerSkill29,
        skill::SkillId::kNightWalker4Dominion,
    });
constexpr size_t kAttackPointBytes = 4;

bool IsUseBulletMeleeAttack(const AttackRequest& request) {
  return request.type == AttackType::kMelee &&
         ContainsSkill(kUseBulletMeleeAttackSkills, request.skill_id);
}

// Option bit 6 is NoBulletConsume (0x154A87B, 0x15840F3, VM 0x14E998E)
constexpr uint8_t kOptionNoBulletConsume = 0x40;

// is_correct_bullet_item 0xD026F0: arrows 2060xxx, bolts 2061xxx
constexpr int32_t kBulletGroupDivisor = 1000;
constexpr int32_t kArrowGroup = 2060;
constexpr int32_t kBoltGroup = 2061;
// 0xD026F0: stars 207xxxx for a claw, bullets 233xxxx for a gun
constexpr int32_t kBulletCategoryDivisor = 10000;
constexpr int32_t kThrowingStarCategory = 207;
constexpr int32_t kGunBulletCategory = 233;
// 0xD026F0 lets this claw shoot arrows like a bow
constexpr int32_t kArrowClawItemId = 1472063;

// The attacks only a server LP 411 starts: arrows, marks, mesos, blades, orbs
constexpr std::array<int32_t, 30> kServerForceAtomSkills = {
    skill::SkillIdValue(skill::SkillId::kPhantom2CarteBlanche),
    skill::SkillIdValue(skill::SkillId::kPhantom4CarteNoir),
    skill::SkillIdValue(skill::SkillId::kUnknownHunterSkill10),
    skill::SkillIdValue(skill::SkillId::kBowMasterEnchantedQuiver17),
    skill::SkillIdValue(skill::SkillId::kArchmageFirePoisonMegiddoFlameDummy),
    skill::SkillIdValue(skill::SkillId::kAssassinAssassinMark12),
    skill::SkillIdValue(skill::SkillId::kNightLordNightLordMark19),
    skill::SkillIdValue(skill::SkillId::kUnknownThiefMasterSkill14),
    skill::SkillIdValue(skill::SkillId::kUnknownDAvenger4Skill1014),
    skill::SkillIdValue(skill::SkillId::kUnknownNightWalkerSkill28),
    skill::SkillIdValue(skill::SkillId::kUnknownNightWalkerSkill29),
    skill::SkillIdValue(skill::SkillId::kWindBreaker2TriflingWindI22),
    skill::SkillIdValue(skill::SkillId::kWindBreaker2TriflingWindI27),
    skill::SkillIdValue(skill::SkillId::kWindBreaker3TriflingWindIi22),
    skill::SkillIdValue(skill::SkillId::kWindBreaker3TriflingWindIi27),
    skill::SkillIdValue(skill::SkillId::kWindBreaker4TriflingWindIii3),
    skill::SkillIdValue(skill::SkillId::kWindBreaker4TriflingWindIii10),
    skill::SkillIdValue(skill::SkillId::kWindBreaker4StormBringer),
    skill::SkillIdValue(skill::SkillId::kKaiser2TempestBlades),
    skill::SkillIdValue(skill::SkillId::kKaiser3TempestBladesTransfiguration),
    skill::SkillIdValue(skill::SkillId::kKaiser4AdvancedTempestBlades),
    skill::SkillIdValue(
        skill::SkillId::kKaiser4AdvancedTempestBladesTransfiguration),
    skill::SkillIdValue(skill::SkillId::kABurster3SoulSeeker1007),
    skill::SkillIdValue(skill::SkillId::kABurster4SoulSeekerExpert),
    skill::SkillIdValue(skill::SkillId::kHidden2FoxSpirits10),
    skill::SkillIdValue(skill::SkillId::kHidden4FireFoxSpirits115),
    skill::SkillIdValue(skill::SkillId::kMechanic2HomingBeacon),
    skill::SkillIdValue(skill::SkillId::kMechanic3AdvancedHomingBeacon),
    skill::SkillIdValue(skill::SkillId::kResHybridPinpointSalvo),
    skill::SkillIdValue(skill::SkillId::kResHybrid3AegisSystem)};

constexpr auto kNewFlyingAttackSkills = std::to_array<int32_t>({
    skill::SkillIdValue(skill::SkillId::kBeastTamer3Fly),
    skill::SkillIdValue(skill::SkillId::kBeastTamer3BabyBombers),
    skill::SkillIdValue(skill::SkillId::kBeastTamer3TornadoFlight),
    skill::SkillIdValue(skill::SkillId::kEventFlyingBattleChairMount),
});

// 0xC70100's thief shoots, less the 4111015 CheckApplyExJablin allows
constexpr std::array<int32_t, 4> kExJablinUnshownBulletSkills = {
    skill::SkillIdValue(skill::SkillId::kHermitShadowWeb),
    skill::SkillIdValue(skill::SkillId::kNightLordSuddenRaid),
    skill::SkillIdValue(skill::SkillId::kNightLordShowdown),
    skill::SkillIdValue(skill::SkillId::kNightLordDeathStar)};

// is_shoot_skill_not_consuming_bullet 0xCDA5F0 compares these
constexpr std::array<int32_t, 10> kNotConsumingBulletSkills = {
    1078,     5701010,  5721055,  13101020, 14101006,
    33101002, 33121052, 80001279, 80001629, 112111016};
// is_guided_bullet_skill 0xC697F0
constexpr std::array<int32_t, 3> kGuidedBulletSkills = {
    skill::SkillIdValue(skill::SkillId::kSniperExplosiveBolt),
    skill::SkillIdValue(skill::SkillId::kCaptainParrotargetting),
    skill::SkillIdValue(skill::SkillId::kEvan7KillerWings)};
// TryDoingShootAttack 0x14F6A17 draws these as a magic bullet, not the item
constexpr std::array<int32_t, 8> kMagicBulletShootSkills = {
    skill::SkillIdValue(skill::SkillId::kWindBreaker4SongOfHeaven),
    skill::SkillIdValue(skill::SkillId::kNoviceIrenaWindPiercing),
    skill::SkillIdValue(skill::SkillId::kWildHunter4WildArrowBlast1009),
    skill::SkillIdValue(skill::SkillId::kMercedes4IshtarRing),
    skill::SkillIdValue(skill::SkillId::kABursterJrSoulBuster),
    skill::SkillIdValue(skill::SkillId::kBowMasterHurricane1020),
    skill::SkillIdValue(skill::SkillId::kWildHunter4WildArrowBlast1114),
    skill::SkillIdValue(skill::SkillId::kWildHunter4WildArrowBlast1214)};
// CAnimationDisplayer::NormalBullet 0x51FE60 adds no item frames for 0
constexpr int32_t kNoRemoteShootBulletItem = 0;
// is_shoot_skill_not_using_shooting_weapon 0xC6FF40 compares these
constexpr std::array<int32_t, 37> kNotUsingShootingWeaponSkills = {
    1078,      1079,     5121013,  5121016,  5121017,  21000004, 21100007,
    21120006,  31001000, 31101000, 31111005, 36101009, 36111010, 36121001,
    40021183,  40021184, 40021185, 42001000, 42001005, 42001006, 42121002,
    51001004,  51111007, 51121008, 61001101, 61111215, 80001279, 80001387,
    80001418,  80001587, 80001629, 80011053, 80011087, 95001001, 101000202,
    101100202, 101110201};
// The rest of 0xC6FF40's ids, past the sorted list above
constexpr std::array<int32_t, 3> kNotUsingShootingWeaponHighSkills = {
    101110204, 112110003, 112111016};
// 0xC6FF40 also takes 80011065-80011067 and 80011073-80011077
constexpr int32_t kNotUsingShootingWeaponRange1First = 80011065;
constexpr int32_t kNotUsingShootingWeaponRange1Last = 80011067;
constexpr int32_t kNotUsingShootingWeaponRange2First = 80011073;
constexpr int32_t kNotUsingShootingWeaponRange2Last = 80011077;
// is_field_attack_obj_skill 0x5B1610: skill id / 10000 is 9500
constexpr int32_t kFieldAttackObjRoot = 9500;
// Job_GetDummyBulletItemId 0xCDA150 gives a job 0-999 Cannoneer the cannon ball
constexpr int32_t kCannonShooterSubJob = 2;
constexpr int32_t kJobsPerRace = 1000;
// Job_GetJettDummyBulletItemId 0xC6C400: the Jett jobs given a dummy bullet
constexpr std::array<int32_t, 4> kJettDummyBulletJobs = {
    job::JobId(job::Job::kJett), job::JobId(job::Job::kJett2),
    job::JobId(job::Job::kJett3), job::JobId(job::Job::kJett4)};
// TryDoingBonusAttack 0x1513D20 writes LP 723's attack count for this skill
constexpr int32_t kAnotherBiteSkill =
    skill::SkillIdValue(skill::SkillId::kWildHunterAnotherBite);
constexpr std::array<int32_t, 2> kBonusAttackSkills = {
    kAnotherBiteSkill, skill::SkillIdValue(skill::SkillId::kBMage3DarkShock20)};
// is_wildhunter_riding_shot_skill 0xAA8540
constexpr std::array<int32_t, 4> kWildhunterRidingShotSkills = {
    skill::SkillIdValue(skill::SkillId::kWildHunterDoubleShot1205),
    skill::SkillIdValue(skill::SkillId::kWildHunter2TripleShot1213),
    skill::SkillIdValue(skill::SkillId::kWildHunter3EnduringFire1212),
    skill::SkillIdValue(skill::SkillId::kWildHunter4WildArrowBlast1214)};

// UpdateAboutBodyAttack 0x151EBA0 starts a body attack with these
constexpr int32_t kBodyPressureSkill =
    skill::SkillIdValue(skill::SkillId::kAran2BodyPressure);
constexpr int32_t kShieldAttackSkill =
    skill::SkillIdValue(skill::SkillId::kCommonAirshipLv4);
constexpr int32_t kGiantRobotSkill =
    skill::SkillIdValue(skill::SkillId::kMechanic4GiantRobotSg88);
// CUserLocal::TryDoingAsura 0x1526270 sends one every subTime while Asura
constexpr int32_t kAsuraSkill =
    skill::SkillIdValue(skill::SkillId::kDual5AsuraAnger);

// is_davenger_job 0x471810
constexpr std::array<job::Job, 4> kDavengerJobs = {
    job::Job::kDAvenger, job::Job::kDAvenger2, job::Job::kDAvenger3,
    job::Job::kDAvenger4};

// The action word keeps the facing in bit 15
constexpr uint16_t kActionMask = 0x7FFF;
constexpr int kLeftShift = 15;
// The target byte keeps bDoomed in bit 7 and the force action below it
constexpr uint8_t kDoomedBit = 0x80;
constexpr uint8_t kLowSevenBits = 0x7F;
constexpr int kTargetCountShift = 4;
constexpr uint8_t kCountMask = 0x0F;

constexpr int64_t kPrimaryStatFactor = 4;

constexpr std::array<stat::CharacterTemporaryStat, 3> kPadBuffs = {
    stat::CharacterTemporaryStat::kPAD, stat::CharacterTemporaryStat::kIndiePAD,
    stat::CharacterTemporaryStat::kEPAD};
constexpr std::array<stat::CharacterTemporaryStat, 3> kMadBuffs = {
    stat::CharacterTemporaryStat::kMAD, stat::CharacterTemporaryStat::kIndieMAD,
    stat::CharacterTemporaryStat::kEMAD};
constexpr std::array<stat::CharacterTemporaryStat, 2> kDamageRateBuffs = {
    stat::CharacterTemporaryStat::kDamR,
    stat::CharacterTemporaryStat::kIndieDamR};

template <size_t N>
bool Contains(const std::array<int32_t, N>& ids, const int32_t skill_id) {
  return skill_id != 0 && std::ranges::contains(ids, skill_id);
}

struct KeydownInterval {
  int32_t skill_id;
  int32_t milliseconds;
};
// get_interval_storm_arrow_skill 0xCE0CC0 returns these constants
constexpr auto kKeydownIntervals = std::to_array<KeydownInterval>({
    {.skill_id = 3101008, .milliseconds = 210},
    {.skill_id = 27101202, .milliseconds = 210},
    {.skill_id = 13111020, .milliseconds = 210},
    {.skill_id = 112111016, .milliseconds = 210},
    {.skill_id = 3121020, .milliseconds = 100},
    {.skill_id = 5721001, .milliseconds = 100},
    {.skill_id = 5081010, .milliseconds = 100},
    {.skill_id = 5221004, .milliseconds = 100},
    {.skill_id = 5711021, .milliseconds = 100},
    {.skill_id = 23121000, .milliseconds = 100},
    {.skill_id = 13121001, .milliseconds = 100},
    {.skill_id = 30021238, .milliseconds = 100},
    {.skill_id = 33121009, .milliseconds = 100},
    {.skill_id = 33121114, .milliseconds = 100},
    {.skill_id = 35121015, .milliseconds = 100},
    {.skill_id = 36121000, .milliseconds = 100},
    {.skill_id = 101110101, .milliseconds = 100},
    {.skill_id = 101110102, .milliseconds = 100},
    {.skill_id = 1311011, .milliseconds = 240},
    {.skill_id = 2221052, .milliseconds = 240},
    {.skill_id = 5721061, .milliseconds = 240},
    {.skill_id = 31211001, .milliseconds = 240},
    {.skill_id = 65121003, .milliseconds = 240},
    {.skill_id = 5081002, .milliseconds = 200},
    {.skill_id = 5700010, .milliseconds = 150},
    {.skill_id = 24121000, .milliseconds = 150},
    {.skill_id = 24121005, .milliseconds = 150},
    {.skill_id = 25111005, .milliseconds = 150},
    {.skill_id = 32121003, .milliseconds = 150},
    {.skill_id = 36101001, .milliseconds = 150},
    {.skill_id = 112001008, .milliseconds = 150},
    {.skill_id = 20041226, .milliseconds = 510},
    {.skill_id = 27111100, .milliseconds = 510},
    {.skill_id = 31001000, .milliseconds = 300},
    {.skill_id = 31101000, .milliseconds = 500},
    {.skill_id = 31111005, .milliseconds = 500},
    {.skill_id = 60011216, .milliseconds = 180},
    {.skill_id = 112110003, .milliseconds = 180},
});
// 0xCE0F5A: these take the subTime of the user's level of the skill
constexpr std::array<int32_t, 9> kSubTimeKeydownSkills = {
    3111013,  5221022,  12121054, 25121030, 33121214,
    80001587, 80001629, 95001000, 95001001};
// 0xCE0FAD: 120 ms for this range
constexpr int32_t kUnknownCommonKeydownFirst = 80001389;
constexpr int32_t kUnknownCommonKeydownLast = 80001392;
constexpr std::chrono::milliseconds kUnknownCommonKeydownInterval{120};

bool DecodeTarget(net::InPacket& packet, const uint8_t hit_count,
                  const bool line_counts, AttackTarget& target) {
  target.mob_id = packet.Decode4();
  target.hit_action = packet.Decode1();
  target.foreground_action = packet.Decode1();
  target.alone = packet.Decode1();
  const uint8_t force = packet.Decode1();
  target.doomed = (force & kDoomedBit) != 0;
  target.force_action = force & kLowSevenBits;
  target.frame_index = packet.Decode1();
  target.template_id = static_cast<int32_t>(packet.Decode4());
  target.calc_damage_stat_index = packet.Decode1() & kLowSevenBits;
  target.x = static_cast<int16_t>(packet.Decode2());
  target.y = static_cast<int16_t>(packet.Decode2());
  target.prev_x = static_cast<int16_t>(packet.Decode2());
  target.prev_y = static_cast<int16_t>(packet.Decode2());
  // A Soul Shear target sends a u8 line count where the u16 delay goes
  if (line_counts) {
    target.line_count = packet.Decode1();
  } else {
    target.delay = packet.Decode2();
    target.line_count = hit_count;
  }
  if (target.line_count > hit_count) {
    return false;
  }
  for (uint8_t hit = 0; hit < target.line_count; ++hit) {
    target.damage[hit] = static_cast<int32_t>(packet.Decode4());
  }
  target.up_down_y_range = packet.Decode4();
  target.mob_crc = packet.Decode4();
  return true;
}

}  // namespace

int32_t WornWeaponItemId(const character::CharacterData& character) {
  const inventory::InventoryItem* weapon =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(-static_cast<int16_t>(
              std::to_underlying(item::BodyPart::kWeapon))));
  return weapon == nullptr ? 0 : item::Base(weapon->item).item_id;
}

bool IsScreenCenterAttackSkill(const int32_t skill_id) {
  constexpr std::array<int32_t, 6> kScreenCenterSkills = {
      80001429, 80001431, 100001283, 13121052, 14121052, 15121052};
  return Contains(kScreenCenterSkills, skill_id);
}

bool IsSuperNovaSkill(const int32_t skill_id) {
  return Contains(kSuperNovaSkills, skill_id);
}

bool IsRepeatCastSkill(const int32_t skill_id) {
  return IsSuperNovaSkill(skill_id) ||
         IsSkill(skill_id, skill::SkillId::kKanna3DemonFury);
}

// CUser::OnEffect 0x14659E0 checks these in this order. Dark Shock's sender
// writes the SkillSpecial body (case 9, 0x1467C4C), not a case 1 one
SkillEffectLayout GetSkillEffectLayout(const int32_t skill_id) {
  if (IsSkill(skill_id, skill::SkillId::kMichael2RadiantDriverRush)) {
    return SkillEffectLayout::kRadiantDriverRush;
  }
  if (IsSkill(skill_id, skill::SkillId::kBMage3DarkShock1016)) {
    return SkillEffectLayout::kDarkShock;
  }
  if (ContainsSkill(kSkillUseExtraFieldSkills, skill_id)) {
    return SkillEffectLayout::kUnsupported;
  }
  if (ContainsSkill(kSkillUseGuildSkills, skill_id)) {
    return SkillEffectLayout::kSkillUse;
  }
  if (ContainsSkill(kRopeConnectSkills, skill_id)) {
    return SkillEffectLayout::kRopeConnect;
  }
  if (ContainsSkill(kBlinkSkills, skill_id)) {
    return SkillEffectLayout::kBlink;
  }
  if (IsSuperNovaSkill(skill_id)) {
    return SkillEffectLayout::kSuperNova;
  }
  if (IsUnregisterdSkill(skill_id)) {
    return SkillEffectLayout::kUnsupported;
  }
  return SkillEffectLayout::kSkillUse;
}

bool IsWingsSkill(const int32_t skill_id) {
  return IsSkill(skill_id, skill::SkillId::kBeastTamer3EkaGlider);
}

// CUser::TryDoingRush 0x142A2F4 sends 51100006 for Radiant Driver, and
// TryDoingRocketBoosterEnd 0x1549325 the level of Rocket Booster
int32_t GetSkillEffectSource(const int32_t skill_id) {
  if (IsSkill(skill_id, skill::SkillId::kMichael2RadiantDriverRush)) {
    return skill::SkillIdValue(skill::SkillId::kMichael2RadiantDriver);
  }
  if (IsSkill(skill_id, skill::SkillId::kMechanicRocketBoosterLanding)) {
    return skill::SkillIdValue(skill::SkillId::kMechanicRocketBooster);
  }
  // TryRegisterTeleport 0x14D2436 sends the teleport's level with Dark Shock
  if (IsSkill(skill_id, skill::SkillId::kBMage3DarkShock1016)) {
    return skill::SkillIdValue(skill::SkillId::kBMageCombatTeleport);
  }
  return skill_id;
}

bool IsZeroSkill(const int32_t skill_id) {
  return skill_id != 0 &&
         std::ranges::contains(kZeroSkillJobs, skill_id / kSkillJobDivisor);
}

bool IsRushBombSkill(const int32_t skill_id) {
  return Contains(kRushBombSkills, skill_id);
}

bool IsProcRushBombSkill(const int32_t skill_id) {
  return skill_id == skill::SkillIdValue(skill::SkillId::kKanna4MonkeySpirits);
}

bool IsReflectBombSkill(const int32_t skill_id) {
  return Contains(kReflectBombSkills, skill_id);
}

bool IsKeydownRectMoveSkill(const int32_t skill_id) {
  return Contains(kKeydownRectMoveSkills, skill_id);
}

std::chrono::milliseconds GetKeydownAttackInterval(
    const int32_t skill_id, const wz::SkillLevelData& level) {
  if (Contains(kSubTimeKeydownSkills, skill_id)) {
    return std::chrono::milliseconds(std::max(level.sub_time(), 0));
  }
  if (skill_id >= kUnknownCommonKeydownFirst &&
      skill_id <= kUnknownCommonKeydownLast) {
    return kUnknownCommonKeydownInterval;
  }
  for (const KeydownInterval& row : kKeydownIntervals) {
    if (row.skill_id == skill_id) {
      return std::chrono::milliseconds(row.milliseconds);
    }
  }
  return std::chrono::milliseconds(0);
}

int32_t MaxKeydownAttacks(const KeydownHold& hold,
                          const std::chrono::steady_clock::time_point now) {
  auto held =
      std::max(now - hold.started, std::chrono::steady_clock::duration::zero());
  if (const auto* const cap = std::ranges::find(
          kMaxKeydownHoldTimes, hold.skill_id, &MaxKeydownHoldTime::skill_id);
      cap != kMaxKeydownHoldTimes.end()) {
    held = std::min<std::chrono::steady_clock::duration>(held, cap->max_hold);
  }
  if (hold.interval <= std::chrono::milliseconds(0)) {
    return static_cast<int32_t>(held / constants::kMinKeydownAttackInterval) +
           1;
  }
  const auto slacked = held + constants::kKeydownAttackSlack;
  return static_cast<int32_t>(slacked / hold.interval) + 1;
}

bool IsFullGaugeRelease(const KeydownHold& hold, const AttackRequest& request,
                        const std::chrono::steady_clock::time_point now) {
  const int32_t full_gauge = skill::GetKeydownFullGaugeSkill(hold.skill_id);
  const int32_t max_gauge = skill::GetMaxGaugeTime(hold.skill_id);
  return full_gauge != 0 && request.skill_id == full_gauge &&
         std::cmp_equal(request.keydown, max_gauge) &&
         now - hold.started + constants::kKeydownAttackSlack >=
             std::chrono::milliseconds(max_gauge);
}

RepeatSkill MakeRepeatSkill(const int32_t skill_id,
                            const wz::SkillLevelData& level,
                            const std::chrono::steady_clock::time_point now,
                            const bool at_cast) {
  // TryDoingRepeatSkill attacks while now < start + 1000 * tTime
  const std::chrono::seconds time{std::max(level.time(), 0)};
  // DoActiveSkill_RepeatSkill 0x1547CB0 starts a super nova after its effect
  const std::chrono::milliseconds effect{
      at_cast && IsSuperNovaSkill(skill_id)
          ? constants::kRepeatCastEffectDelay.count()
          : 0};
  return RepeatSkill{.skill_id = skill_id,
                     .stat = std::nullopt,
                     .started = now,
                     .end = now + effect + time + constants::kRepeatAttackSlack,
                     .sub_time = GetRepeatSubTime(skill_id, level),
                     .attacks = at_cast ? 0 : 1,
                     .effect_relayed = false,
                     .has_point = false,
                     .point_x = 0,
                     .point_y = 0};
}

RepeatSkill MakeTemporaryStatRepeat(
    const int32_t skill_id, const stat::CharacterTemporaryStat stat,
    const wz::SkillLevelData& level,
    const std::chrono::steady_clock::time_point started) {
  return RepeatSkill{.skill_id = skill_id,
                     .stat = stat,
                     .started = started,
                     .end = std::chrono::steady_clock::time_point::max(),
                     .sub_time = GetRepeatSubTime(skill_id, level),
                     .attacks = 0,
                     .effect_relayed = false,
                     .has_point = false,
                     .point_x = 0,
                     .point_y = 0};
}

bool IsTemporaryStatRepeatSkill(const int32_t skill_id) {
  return std::ranges::any_of(kTemporaryStatRepeats,
                             [&](const TemporaryStatRepeat& repeat) {
                               return IsSkill(skill_id, repeat.skill);
                             });
}

std::optional<stat::CharacterTemporaryStat> GetRepeatSkillStat(
    const int32_t skill_id, const stat::TemporaryStats& temporary) {
  for (const TemporaryStatRepeat& repeat : kTemporaryStatRepeats) {
    if (IsSkill(skill_id, repeat.skill) &&
        temporary.GetValue(repeat.stat) != 0) {
      return repeat.stat;
    }
  }
  return std::nullopt;
}

int32_t MaxRepeatAttacks(const RepeatSkill& repeat,
                         const std::chrono::steady_clock::time_point now) {
  const auto elapsed = std::max(now - repeat.started,
                                std::chrono::steady_clock::duration::zero()) +
                       constants::kRepeatAttackSlack;
  return static_cast<int32_t>(elapsed / repeat.sub_time) + 1;
}

bool IsRemoteAttackPointSkill(const int32_t skill_id) {
  // TryDoingMeleeAttack 0x14E163C: an LP 619 splash starts at the queued point
  return IsSuperNovaSkill(skill_id) || IsScreenCenterAttackSkill(skill_id) ||
         skill_id == kZeroShadowStrikeBlade ||
         skill_id == kZeroAirRiotShockWave ||
         IsSkill(skill_id, skill::SkillId::kSoulFighter4ImpalingRaysDummy) ||
         IsSkill(skill_id, skill::SkillId::kWindBreaker4SpiralingVortex1009) ||
         IsSkill(skill_id, skill::SkillId::kUnknownABurster2Skill1006);
}

bool IsSoulShearSkill(const int32_t skill_id) {
  return Contains(kSoulShearSkills, skill_id);
}

namespace {

// Job_GetDummyBulletItemId 0xCDA150 above 0, with a3 at 0
bool HasDummyBullet(const int32_t job, const int32_t sub_job) {
  using job::Job;
  return (job / kJobsPerRace == 0 && sub_job == kCannonShooterSubJob) ||
         job::IsJobBranch(job, Job::kMechanic) ||
         job::IsJobLine(job, Job::kCannonShooter2) ||
         job == job::JobId(Job::kCannonShooter) || job::IsMercedesJob(job) ||
         job::IsAngelicBursterJob(job) ||
         std::ranges::contains(kJettDummyBulletJobs, job);
}

// is_shoot_skill_not_using_shooting_weapon 0xC6FF40 with a2 0
bool IsShootSkillNotUsingShootingWeapon(const int32_t skill_id) {
  return std::ranges::binary_search(kNotUsingShootingWeaponSkills, skill_id) ||
         Contains(kNotUsingShootingWeaponHighSkills, skill_id) ||
         (skill_id >= kNotUsingShootingWeaponRange1First &&
          skill_id <= kNotUsingShootingWeaponRange1Last) ||
         (skill_id >= kNotUsingShootingWeaponRange2First &&
          skill_id <= kNotUsingShootingWeaponRange2Last);
}

}  // namespace

bool IsShootSkillNotConsumingBullet(const int32_t skill_id) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return Contains(kNotConsumingBulletSkills, skill_id) ||
         HasDummyBullet(root, 0) ||
         IsShootSkillNotUsingShootingWeapon(skill_id) ||
         (skill_id > 0 && root == kFieldAttackObjRoot);
}

bool IsMagnumRequired(const character::CharacterData& character,
                      const stat::TemporaryStats& temporary,
                      const int32_t skill_id) {
  using stat::CharacterTemporaryStat;
  const character::CharacterStat& stat = character.character_stat();
  const bool soul_arrow =
      temporary.GetValue(CharacterTemporaryStat::kSoulArrow) != 0;
  return !HasDummyBullet(stat.job, stat.sub_job) &&
         !IsShootSkillNotConsumingBullet(skill_id) && !soul_arrow;
}

bool IsBonusAttackSkill(const int32_t skill_id) {
  return std::ranges::contains(kBonusAttackSkills, skill_id);
}

int32_t GetBonusAttackSkillLevel(const character::CharacterData& character,
                                 const int32_t skill_id) {
  const int32_t job = character.character_stat().job;
  if (job::IsJobBranch(job, job::Job::kBMage) ||
      job::IsJobBranch(job, job::Job::kMechanic)) {
    return skill::GetSkillLevel(character, skill_id).level;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (skill_id != kAnotherBiteSkill || entry == nullptr) {
    return 0;
  }
  return std::min<int32_t>(character.character_stat().level,
                           entry->max_level());
}

namespace {

// TryDoingInflationBodyAttack 0x15260D0 sends the job's novice root + 1095
[[nodiscard]] bool IsInflationBodyAttackSkill(const int32_t skill_id) {
  return skill::GetNoviceSkillFromRace(skill_id) ==
         skill::SkillIdValue(skill::SkillId::kUnknownNoviceSkill1095);
}

}  // namespace

bool IsBodyAttackSkill(const int32_t skill_id) {
  return skill_id == kBodyPressureSkill || skill_id == kShieldAttackSkill ||
         skill_id == kGiantRobotSkill || skill_id == kAsuraSkill ||
         skill::IsTeleportMasterySkill(skill_id) ||
         IsInflationBodyAttackSkill(skill_id);
}

bool CanBodyAttack(const int32_t skill_id,
                   const stat::TemporaryStats& temporary,
                   const bool has_summoned) {
  using stat::CharacterTemporaryStat;
  // TryRegisterTeleport 0x14D303D checks the toggle, not which skill set it
  if (skill::IsTeleportMasterySkill(skill_id)) {
    return temporary.GetValue(CharacterTemporaryStat::kTeleportMasteryOn) > 0;
  }
  if (IsInflationBodyAttackSkill(skill_id)) {
    return temporary.GetValue(CharacterTemporaryStat::kInflation) != 0;
  }
  switch (skill_id) {
    case kBodyPressureSkill:
      return temporary.GetValue(CharacterTemporaryStat::kBodyPressure) != 0;
    case kShieldAttackSkill:
      return temporary.GetValue(CharacterTemporaryStat::kShieldAttack) != 0;
    case kGiantRobotSkill:
      return has_summoned;
    case kAsuraSkill:
      return temporary.GetValue(CharacterTemporaryStat::kAsura) != 0;
    default:
      return false;
  }
}

bool IsLarknessMixSkill(const int32_t skill_id) {
  return IsLarknessDigitSkill(skill_id, kLarknessMixDigit);
}

bool IsLarknessLightSkill(const int32_t skill_id) {
  return !IsSkill(skill_id, skill::SkillId::kLuminousJrSpectralLight) &&
         IsLarknessDigitSkill(skill_id, kLarknessLightDigit);
}

bool IsLarknessDarkSkill(const int32_t skill_id) {
  return !IsSkill(skill_id, skill::SkillId::kLuminousJrFlashBlink) &&
         IsLarknessDigitSkill(skill_id, kLarknessDarkDigit);
}

bool IsEquilibriumSkill(const int32_t skill_id) {
  return IsSkill(skill_id, skill::SkillId::kLuminousJrEquilibrium219) ||
         IsSkill(skill_id, skill::SkillId::kLuminousJrEquilibrium220);
}

bool IsLarknessMultiple(const int32_t skill_id, const int32_t job,
                        const stat::TemporaryStats& temporary) {
  if (!job::IsJobLine(job, job::Job::kLuminous2)) {
    return false;
  }
  using stat::CharacterTemporaryStat;
  const int32_t mode = temporary.GetReason(CharacterTemporaryStat::kLarkness);
  const bool sunfire = IsSkill(mode, skill::SkillId::kLuminousJrSunfire);
  const bool eclipse = IsSkill(mode, skill::SkillId::kLuminousJrEclipse);
  const bool equilibrium = IsEquilibriumSkill(mode);
  if ((!sunfire && !eclipse && !equilibrium) ||
      temporary.GetValue(CharacterTemporaryStat::kLarkness) == 0) {
    return false;
  }
  return IsLarknessMixSkill(skill_id) ||
         ((eclipse || equilibrium) && IsLarknessDarkSkill(skill_id)) ||
         ((sunfire || equilibrium) && IsLarknessLightSkill(skill_id));
}

int64_t AttackRequest::TotalDamage(const AttackTarget& target) const {
  int64_t total = 0;
  for (uint8_t hit = 0; hit < hit_count; ++hit) {
    total += target.damage[hit];
  }
  return total;
}

std::string_view AttackDecodeResultName(const AttackDecodeResult result) {
  switch (result) {
    case AttackDecodeResult::kDecoded:
      return "decoded";
    case AttackDecodeResult::kMalformed:
      return "malformed";
  }
  return "unknown";
}

namespace {

constexpr size_t kMistPointBytes = 5;
// TryDoingMagicAttack 0x1503384: 1 while CUser+0x8DAC holds the dragon
constexpr uint8_t kNoDragon = 0;
constexpr uint8_t kHasDragon = 1;

// TryDoingMagicAttack 0x150324E: only this skill writes its teleport start
constexpr int32_t kDarkShockTeleportAttackSkill =
    skill::SkillIdValue(skill::SkillId::kBMage3DarkShock1016);

// TryDoingMagicAttack 0x1502FE2: Getcenter or the sender's point, not GetPos
constexpr auto kMagicNonUserPointSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kUnknownFlameWizard2Skill29,
    skill::SkillId::kFlameWizard4ToweringInferno,
    skill::SkillId::kLuminous3DeathScythe,
    skill::SkillId::kLuminous4Armageddon,
    skill::SkillId::kKannaJrNineTailedFury,
    skill::SkillId::kKanna4Orochi,
    skill::SkillId::kKanna4VeritablePandemonium,
    skill::SkillId::kCommon2Orochi,
});

// TryDoingMeleeAttack 0x14DE890 tail: Getcenter or ptFixedTarget, not GetPos
constexpr auto kMeleeNonUserPointSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kKaiser4AncestralProminence,
    skill::SkillId::kResHybrid4OrbitalCataclysm,
    skill::SkillId::kBeastTamerTableFlip,
    skill::SkillId::kBeastTamer2PartyTime,
    skill::SkillId::kHayatoJrSummerRain,
    skill::SkillId::kHayato3SweepingSword,
    skill::SkillId::kHayato4Counterattack,
});

// TryDoingMagicAttack VM 0x227066B / 0x227078C write keydown for only these
constexpr auto kMagicKeydownSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kBishopBigBang,
    skill::SkillId::kKanna4VanquisherCharm,
    skill::SkillId::kCommon2VanquisherCharm,
});

// TryDoingShootAttack VM 0x2267F6F: the ground y, the user's x and y, as u32s
constexpr auto kShootLeapPositionSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kMercedes3LeapTornado,
    skill::SkillId::kResHybrid3CombatSwitchFission,
});

// TryDoingShootAttack 0x14FA6AE: CUserLocal+0xBB54 for these after a hit
constexpr auto kShootFallingSakuraSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kKanna4FallingSakura,
    skill::SkillId::kCommon2FallingSakura,
});

// TryDoingMagicAttack VM 0x227106B: nAttackSpeed | nReduceCount << 4
constexpr uint8_t kMagicAttackSpeedMask = 0x0F;
constexpr int kMagicReduceCountShift = 4;

// TryDoingMagicAttack VM 0x227066B / 0x227078C, TryDoingShootAttack VM
// 0x2266693 (is_keydown_skill only) and TryDoingMeleeAttack VM 0x14E998E
bool HasKeydownTime(const AttackType type, const int32_t skill_id) {
  switch (type) {
    case AttackType::kMagic:
      return ContainsSkill(kMagicKeydownSkills, skill_id);
    case AttackType::kShoot:
      return skill::IsKeydownSkill(skill_id);
    case AttackType::kMelee:
    case AttackType::kBody:
      break;
  }
  return skill::IsKeydownSkill(skill_id) || IsSuperNovaSkill(skill_id);
}

// The shoot and magic VMs write no grenade key, Zero tag or Another Bite u32
bool IsShootOrMagic(const AttackType type) {
  return type == AttackType::kShoot || type == AttackType::kMagic;
}

// Bytes TryDoingShootAttack 0x14FA65D-0x14FA6AE writes after the body move
size_t ShootTrailingBytes(const AttackRequest& request) {
  size_t bytes = 0;
  if (IsKeydownRectMoveSkill(request.skill_id)) {
    bytes += kAttackPointBytes;
  }
  if (request.target_count > 0 &&
      ContainsSkill(kShootFallingSakuraSkills, request.skill_id)) {
    bytes += sizeof(uint32_t);
  }
  return bytes;
}

// TryDoingShootAttack 0x14FA430-0x14FA6AE, everything after the targets
bool DecodeShootTail(net::InPacket& packet, AttackRequest& request) {
  if (IsScreenCenterAttackSkill(request.skill_id)) {
    request.point_x = static_cast<int16_t>(packet.Decode2());
    request.point_y = static_cast<int16_t>(packet.Decode2());
    request.has_attack_point = !packet.failed();
  }
  const size_t trailing = ShootTrailingBytes(request);
  if (packet.failed() || packet.remaining() < trailing) {
    return false;
  }
  const size_t before_trailing = packet.remaining() - trailing;
  // 0x14FA51D: a clone's shot has its point only while GetSummoned finds it
  const bool clone = request.by_summoned_id != 0;
  const bool has_point = !clone || before_trailing == kAttackPointBytes;
  // A clone's Night Walker stars never carry the Wild Hunter body move
  const bool has_body_rel_move =
      !clone && before_trailing == 2 * kAttackPointBytes;
  const size_t expected = (has_point ? kAttackPointBytes : 0) +
                          (has_body_rel_move ? kAttackPointBytes : 0);
  if (before_trailing != expected) {
    return false;
  }
  if (has_point) {
    const auto x = static_cast<int16_t>(packet.Decode2());
    const auto y = static_cast<int16_t>(packet.Decode2());
    if (!request.has_attack_point) {
      request.point_x = x;
      request.point_y = y;
      request.has_attack_point = !packet.failed();
    }
    if (!clone) {
      request.has_user_position = !packet.failed();
      request.user_x = x;
      request.user_y = y;
    }
  }
  // TryDoingShootAttack is_wildhunter_job: m_ptBodyRelMove x, then y
  if (has_body_rel_move) {
    [[maybe_unused]] const uint16_t body_rel_move_x = packet.Decode2();
    [[maybe_unused]] const uint16_t body_rel_move_y = packet.Decode2();
  }
  if (IsKeydownRectMoveSkill(request.skill_id)) {
    request.has_rect_move = true;
    request.rect_move_x = static_cast<int16_t>(packet.Decode2());
    request.rect_move_y = static_cast<int16_t>(packet.Decode2());
  }
  if (request.target_count > 0 &&
      ContainsSkill(kShootFallingSakuraSkills, request.skill_id)) {
    [[maybe_unused]] const uint32_t unknown_user_local_bb54 = packet.Decode4();
  }
  return !packet.failed() && packet.remaining() == 0;
}

// TryDoingMagicAttack 0x150341D writes the LP 619 key for this explosion
bool IsKeyedExplosionSkill(const int32_t skill_id) {
  return skill_id ==
         skill::SkillIdValue(skill::SkillId::kUnknownFlameWizard2Skill29);
}

// 0x1503384-0x1503418: u8 has_dragon, then the dragon's GetPos when 1
bool DecodeDragonTail(net::InPacket& packet, AttackRequest& request) {
  // A sender may end at the point, whose condition is inside the VM
  if (packet.remaining() == 0) {
    return true;
  }
  const uint8_t has_dragon = packet.Decode1();
  if (has_dragon == kHasDragon) {
    const auto x = static_cast<int16_t>(packet.Decode2());
    const auto y = static_cast<int16_t>(packet.Decode2());
    request.dragon_origin = AttackPoint{.x = x, .y = y};
  }
  return !packet.failed() &&
         (has_dragon == kNoDragon || has_dragon == kHasDragon);
}

// The sender is virtualized, so each tail is read where its size fits
void DecodeMistTail(net::InPacket& packet, AttackRequest& request) {
  const bool mist =
      request.skill_id ==
      skill::SkillIdValue(skill::SkillId::kMageFirePoisonPoisonMist);
  const bool eruption =
      request.skill_id ==
      skill::SkillIdValue(skill::SkillId::kArchmageFirePoisonMystEruption);
  if ((!mist && !eruption) || packet.remaining() == 0) {
    return;
  }
  const std::span<const uint8_t> tail = packet.DecodeBuffer(packet.remaining());
  if (packet.failed()) {
    return;
  }
  const auto read_u16 = [&tail](const size_t at) {
    return static_cast<int16_t>(tail[at] | (tail[at + 1] << 8));
  };
  if (mist) {
    if (tail.size() < kMistPointBytes) {
      return;
    }
    const size_t at = tail.size() - kMistPointBytes;
    request.has_mist_point = true;
    request.mist_forced = tail[at] != 0;
    request.mist_x = read_u16(at + 1);
    request.mist_y = read_u16(at + 3);
    return;
  }
  const size_t count = tail[0];
  if (count == 0 || count > kMaxEruptedAreas ||
      tail.size() != 1 + (count * sizeof(uint32_t))) {
    return;
  }
  for (size_t index = 0; index < count; ++index) {
    const size_t at = 1 + (index * sizeof(uint32_t));
    request.erupted_areas[index] =
        static_cast<uint32_t>(tail[at]) | (uint32_t{tail[at + 1]} << 8) |
        (uint32_t{tail[at + 2]} << 16) | (uint32_t{tail[at + 3]} << 24);
  }
  request.erupted_area_count = count;
}

// TryDoingDropTargetAttack 0x15228E0: u8 n, n (u32 drop, u16 mask), u16 delay
void DecodeSoulShearTail(net::InPacket& packet, AttackRequest& request) {
  constexpr size_t kDropEntryBytes = sizeof(uint32_t) + sizeof(uint16_t);
  if (!IsSoulShearSkill(request.skill_id) || packet.remaining() == 0) {
    return;
  }
  const size_t count = packet.Decode1();
  if (packet.failed() || count > kMaxSoulShearDrops ||
      packet.remaining() != (count * kDropEntryBytes) + sizeof(uint16_t)) {
    return;
  }
  for (size_t index = 0; index < count; ++index) {
    request.soul_shear_drops[index] = packet.Decode4();
    [[maybe_unused]] const uint16_t hit_target_mask = packet.Decode2();
  }
  [[maybe_unused]] const uint16_t action_delay = packet.Decode2();
  request.soul_shear_drop_count = count;
  request.has_soul_shear_drops = !packet.failed();
}

// TryDoingForceAtomAttack 0x1517480: the GetProperBulletPosition slot and item
void DecodeUseBulletMelee(net::InPacket& packet, AttackRequest& request) {
  request.bullet_position = packet.Decode2();
  // VM 0x14E998E and 0x1517489: nNoBulletConsume (option bit 6) or no-consume
  if ((request.option & kOptionNoBulletConsume) != 0 ||
      ContainsSkill(kNoconsumeUsebulletMeleeAttackSkills, request.skill_id)) {
    request.no_consume_bullet_item_id = static_cast<int32_t>(packet.Decode4());
  }
}

}  // namespace

// TryDoingMeleeAttack 0x1520C30 and the shoot, magic, Zero and body senders
AttackDecodeResult AttackRequest::Decode(net::InPacket& packet,
                                         const AttackType attack_type) {
  type = attack_type;
  if (type == AttackType::kShoot) {
    box_attack = packet.Decode1() != 0;
  }
  field_key = packet.Decode1();
  const uint8_t mask = packet.Decode1();
  hit_count = mask & kCountMask;
  target_count = (mask >> kTargetCountShift) & kCountMask;
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  if (type == AttackType::kMelee || type == AttackType::kShoot) {
    add_attack_proc = packet.Decode1();
  }
  skill_crc = packet.Decode4();
  if (HasKeydownTime(type, skill_id)) {
    keydown = packet.Decode4();
  }
  if (!IsShootOrMagic(type) &&
      (IsRushBombSkill(skill_id) || IsKeyedGrenadeExplosionSkill(skill_id))) {
    grenade = packet.Decode4();
  }
  if (type != AttackType::kMagic && IsZeroSkill(skill_id)) {
    zero_tag = packet.Decode1();
  }
  // is_userclone_summoned_able_skill 0xD02AF0 skills send nBySummonedID here
  if (type != AttackType::kMagic && IsUserCloneSkill(skill_id)) {
    by_summoned_id = packet.Decode4();
  }
  option = packet.Decode1();
  option2 = packet.Decode1();
  if (type == AttackType::kShoot) {
    jablin = packet.Decode1();
    if (box_attack) {
      box_body_id = packet.Decode4();
      box_x = static_cast<int16_t>(packet.Decode2());
      box_y = static_cast<int16_t>(packet.Decode2());
    }
  }
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  weapon_crc = packet.Decode4();
  action_type = packet.Decode1();
  if (type == AttackType::kShoot &&
      ContainsSkill(kShootLeapPositionSkills, skill_id)) {
    [[maybe_unused]] const uint32_t leap_ground_y = packet.Decode4();
    [[maybe_unused]] const uint32_t leap_x = packet.Decode4();
    [[maybe_unused]] const uint32_t leap_y = packet.Decode4();
  }
  const uint8_t attack_speed_byte = packet.Decode1();
  if (type == AttackType::kMagic) {
    attack_speed = attack_speed_byte & kMagicAttackSpeedMask;
    reduce_count = attack_speed_byte >> kMagicReduceCountShift;
    // TryDoingMagicAttack hits min(get_max_mob_count, 15) - nReduceCount
    if (attack_speed > stat::kSlowestAttackSpeed ||
        size_t{target_count} + reduce_count > kMaxAttackTargets) {
      return AttackDecodeResult::kMalformed;
    }
  } else {
    attack_speed = attack_speed_byte;
  }
  update_time = packet.Decode4();
  if (!IsShootOrMagic(type) && skill_id == kAnotherBiteSkill) {
    bonus_attack_count = packet.Decode4();
  }
  ar01_area_id = packet.Decode4();
  if (type == AttackType::kMelee) {
    final_attack_skill_id = static_cast<int32_t>(packet.Decode4());
    if (final_attack_skill_id > 0) {
      final_attack_skill_level = packet.Decode1();
    }
    if (IsUseBulletMeleeAttack(*this)) {
      DecodeUseBulletMelee(packet, *this);
    }
  } else if (type == AttackType::kShoot) {
    final_attack_skill_id = static_cast<int32_t>(packet.Decode4());
    bullet_position = packet.Decode2();
    cash_bullet_position = packet.Decode2();
    shoot_range = packet.Decode1();
    // 0x154A8C3: the bullet id follows unless the skill fires no bullet
    if ((option & kOptionNoBulletConsume) != 0 &&
        !IsShootSkillNotConsumingBullet(skill_id)) {
      no_consume_bullet_item_id = static_cast<int32_t>(packet.Decode4());
    }
  }
  const bool line_counts = IsSoulShearSkill(skill_id);
  for (uint8_t index = 0; index < target_count; ++index) {
    if (!DecodeTarget(packet, hit_count, line_counts, targets[index])) {
      return AttackDecodeResult::kMalformed;
    }
  }
  if (type == AttackType::kShoot && !box_attack) {
    return DecodeShootTail(packet, *this) ? AttackDecodeResult::kDecoded
                                          : AttackDecodeResult::kMalformed;
  }
  // TryDoingShootAttack 0x14FA51D writes no point when the clone is gone
  const bool clone_point_missing = type == AttackType::kShoot &&
                                   by_summoned_id != 0 &&
                                   packet.remaining() < kAttackPointBytes;
  // Every sender writes a point after the targets (0x157F4D1, 0x15849BB)
  if (!clone_point_missing) {
    point_x = static_cast<int16_t>(packet.Decode2());
    point_y = static_cast<int16_t>(packet.Decode2());
    has_attack_point = !packet.failed();
  }
  // TryDoingMagicAttackByGrenade 0x1511F20 writes the grenade's point there
  const bool magic_non_user_point =
      type == AttackType::kMagic &&
      ContainsSkill(kMagicNonUserPointSkills, skill_id);
  const bool melee_non_user_point =
      type == AttackType::kMelee &&
      ContainsSkill(kMeleeNonUserPointSkills, skill_id);
  if (has_attack_point && !magic_non_user_point && !melee_non_user_point &&
      !IsScreenCenterAttackSkill(skill_id) && !IsSuperNovaSkill(skill_id) &&
      skill_id != kZeroAirRiotShockWave &&
      GetGrenadeChainSourceSkill(skill_id) == 0) {
    has_user_position = true;
    user_x = point_x;
    user_y = point_y;
  }
  if (!packet.failed() && type == AttackType::kMagic) {
    if (skill_id == kDarkShockTeleportAttackSkill) {
      const auto x = static_cast<int16_t>(packet.Decode2());
      const auto y = static_cast<int16_t>(packet.Decode2());
      teleport_start = AttackPoint{.x = x, .y = y};
    }
    if (!DecodeDragonTail(packet, *this)) {
      return AttackDecodeResult::kMalformed;
    }
    if (IsKeyedExplosionSkill(skill_id) &&
        packet.remaining() >= sizeof(uint32_t)) {
      explosion_key = packet.Decode4();
    }
    DecodeMistTail(packet, *this);
    DecodeSoulShearTail(packet, *this);
  }
  constexpr size_t kPointBytes = 4;
  // 0x1584CE0 writes the rect move last, after any job-specific point
  if (!packet.failed() && IsKeydownRectMoveSkill(skill_id) &&
      packet.remaining() >= kPointBytes) {
    [[maybe_unused]] const std::span<const uint8_t> before_rect_move =
        packet.DecodeBuffer(packet.remaining() - kPointBytes);
    has_rect_move = true;
    rect_move_x = static_cast<int16_t>(packet.Decode2());
    rect_move_y = static_cast<int16_t>(packet.Decode2());
  }
  return packet.failed() ? AttackDecodeResult::kMalformed
                         : AttackDecodeResult::kDecoded;
}

AttackDecodeResult AttackRequest::DecodeAreaDot(net::InPacket& packet) {
  type = AttackType::kMagic;
  area_dot = true;
  field_key = packet.Decode1();
  const uint8_t mask = packet.Decode1();
  hit_count = mask & kCountMask;
  target_count = (mask >> kTargetCountShift) & kCountMask;
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  skill_crc = packet.Decode4();
  if (IsZeroSkill(skill_id)) {
    zero_tag = packet.Decode1();
  }
  option = packet.Decode1();
  option2 = packet.Decode1();
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  weapon_crc = packet.Decode4();
  action_type = packet.Decode1();
  attack_speed = packet.Decode1();
  update_time = packet.Decode4();
  affected_area_id = packet.Decode4();
  unknown_after_time = packet.Decode4();
  for (uint8_t index = 0; index < target_count; ++index) {
    if (!DecodeTarget(packet, hit_count, false, targets[index])) {
      return AttackDecodeResult::kMalformed;
    }
  }
  point_x = static_cast<int16_t>(packet.Decode2());
  point_y = static_cast<int16_t>(packet.Decode2());
  has_attack_point = !packet.failed();
  has_user_position = has_attack_point;
  user_x = point_x;
  user_y = point_y;
  [[maybe_unused]] const uint32_t repeated_key = packet.Decode4();
  return packet.failed() || packet.remaining() != 0
             ? AttackDecodeResult::kMalformed
             : AttackDecodeResult::kDecoded;
}

// CUserLocal::TryDoingForceAtomAttack_NonTarget 0x15178D0
AttackDecodeResult AttackRequest::DecodeNonTargetForceAtom(
    net::InPacket& packet) {
  type = AttackType::kMagic;
  non_target_force_atom = true;
  const auto atom_skill_id = static_cast<int32_t>(packet.Decode4());
  force_atom_create_time = packet.Decode4();
  const uint32_t mob_count = packet.Decode4();
  field_key = packet.Decode1();
  const uint8_t mask = packet.Decode1();
  hit_count = mask & kCountMask;
  target_count = (mask >> kTargetCountShift) & kCountMask;
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  [[maybe_unused]] const uint8_t unknown_after_level = packet.Decode1();
  skill_crc = packet.Decode4();
  if (IsZeroSkill(skill_id)) {
    zero_tag = packet.Decode1();
  }
  option = packet.Decode1();
  option2 = packet.Decode1();
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  weapon_crc = packet.Decode4();
  action_type = packet.Decode1();
  attack_speed = packet.Decode1();
  update_time = packet.Decode4();
  unknown_after_time = packet.Decode4();
  [[maybe_unused]] const uint32_t unknown_after_area = packet.Decode4();
  if (packet.failed() || atom_skill_id != skill_id ||
      mob_count != target_count) {
    return AttackDecodeResult::kMalformed;
  }
  for (uint8_t index = 0; index < target_count; ++index) {
    if (!DecodeTarget(packet, hit_count, false, targets[index])) {
      return AttackDecodeResult::kMalformed;
    }
  }
  point_x = static_cast<int16_t>(packet.Decode2());
  point_y = static_cast<int16_t>(packet.Decode2());
  has_attack_point = !packet.failed();
  has_user_position = has_attack_point;
  user_x = point_x;
  user_y = point_y;
  return packet.failed() || packet.remaining() != 0
             ? AttackDecodeResult::kMalformed
             : AttackDecodeResult::kDecoded;
}

bool FlameOrbRequest::Decode(net::InPacket& packet) {
  // 0x153A1A0: the held arrow key or the facing, left right up down
  constexpr uint16_t kLastDirection = 3;
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  direction = packet.Decode2();
  return !packet.failed() && packet.remaining() == 0 &&
         direction <= kLastDirection;
}

int32_t GetBulletItemId(const character::CharacterData& character,
                        const AttackRequest& request) {
  const bool use_bullet_melee = IsUseBulletMeleeAttack(request);
  if (request.type != AttackType::kShoot && !use_bullet_melee) {
    return 0;
  }
  int32_t bullet_item_id = 0;
  const inventory::InventoryItem* bullet =
      character.inventory(inventory::InventoryType::kConsume)
          .Find(static_cast<int16_t>(request.bullet_position));
  if (bullet != nullptr) {
    bullet_item_id = item::Base(bullet->item).item_id;
  } else if (request.no_consume_bullet_item_id > 0 &&
             inventory::GetItemCount(character,
                                     request.no_consume_bullet_item_id) > 0) {
    bullet_item_id = request.no_consume_bullet_item_id;
  }
  // GetProperBulletPosition 0x1495FC0 picks only a bullet the weapon fires
  if (use_bullet_melee &&
      !IsCorrectBulletItem(WornWeaponItemId(character), bullet_item_id)) {
    return 0;
  }
  return bullet_item_id;
}

int32_t GetRemoteShootBulletItemId(const character::CharacterData& character,
                                   const stat::TemporaryStats& temporary,
                                   const AttackRequest& request) {
  // CUserRemote::OnAttack 0x1577640 hands the bullet only to OnShootAttack
  if (request.type != AttackType::kShoot) {
    return kNoRemoteShootBulletItem;
  }
  // CUserRemote::OnShootAttack 0x1569E20 can still draw the item for these
  if (temporary.GetValue(stat::CharacterTemporaryStat::kSoulArrow) != 0 ||
      Contains(kGuidedBulletSkills, request.skill_id) ||
      Contains(kMagicBulletShootSkills, request.skill_id)) {
    return kNoRemoteShootBulletItem;
  }
  return GetBulletItemId(character, request);
}

bool IsCorrectBulletItem(const int32_t weapon_item_id,
                         const int32_t bullet_item_id) {
  const int32_t group = bullet_item_id / kBulletGroupDivisor;
  const int32_t category = bullet_item_id / kBulletCategoryDivisor;
  if (weapon_item_id == kArrowClawItemId) {
    return group == kArrowGroup;
  }
  switch (character::GetWeaponType(weapon_item_id)) {
    case item::WeaponType::kBow:
      return group == kArrowGroup;
    case item::WeaponType::kCrossbow:
      return group == kBoltGroup;
    case item::WeaponType::kThrowingGlove:
      return category == kThrowingStarCategory;
    case item::WeaponType::kGun:
      return category == kGunBulletCategory;
    default:
      return false;
  }
}

void ForceAtomInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(key);
  packet.Encode4(static_cast<uint32_t>(inc));
  packet.Encode4(static_cast<uint32_t>(first_impact));
  packet.Encode4(static_cast<uint32_t>(second_impact));
  packet.Encode4(static_cast<uint32_t>(angle));
  packet.Encode4(static_cast<uint32_t>(start_delay));
  packet.Encode4(static_cast<uint32_t>(start_x));
  packet.Encode4(static_cast<uint32_t>(start_y));
  packet.Encode4(create_time);
  packet.Encode4(static_cast<uint32_t>(max_hit_count));
}

bool IsServerForceAtomSkill(const int32_t skill_id) {
  return Contains(kServerForceAtomSkills, skill_id);
}

bool IsNewFlyingAttackSkill(const int32_t skill_id, const AttackType type) {
  // TryDoingMeleeAttack 0x14DED72 lets the Impaling Rays explosion through
  if (type == AttackType::kMelee &&
      skill_id ==
          skill::SkillIdValue(skill::SkillId::kSoulFighter4ImpalingRaysDummy)) {
    return true;
  }
  // The hawk's 0x151F990 sends it as CP 105 on its own, during Fly
  if (type == AttackType::kMelee &&
      skill_id ==
          skill::SkillIdValue(skill::SkillId::kBeastTamer3DefensiveFormation)) {
    return true;
  }
  return Contains(kNewFlyingAttackSkills, skill_id);
}

bool CheckApplyExJablin(const character::CharacterData& character,
                        const int32_t skill_id) {
  if (skill::GetSkillLevel(
          character, skill::SkillIdValue(
                         skill::SkillId::kHermitExpertThrowingStarHandling))
          .level <= 0) {
    return false;
  }
  return skill_id == 0 || (!IsShootSkillNotConsumingBullet(skill_id) &&
                           !Contains(kExJablinUnshownBulletSkills, skill_id));
}

void ForceAtomPermits::Issue(
    const int32_t skill_id, const uint32_t target,
    const std::chrono::steady_clock::time_point expire) {
  if (count_ == permits_.size()) {
    std::ranges::rotate(permits_, permits_.begin() + 1);
    --count_;
  }
  permits_[count_++] =
      Permit{.skill_id = skill_id, .target = target, .expire = expire};
}

bool ForceAtomPermits::Take(const int32_t skill_id,
                            const std::span<const AttackTarget> targets,
                            const std::chrono::steady_clock::time_point now) {
  const std::span<Permit> held = std::span(permits_).first(count_);
  const auto [first, last] = std::ranges::remove_if(
      held, [now](const Permit& permit) { return permit.expire < now; });
  count_ -= static_cast<size_t>(last - first);
  const std::span<Permit> live = std::span(permits_).first(count_);
  auto found = std::ranges::find_if(live, [&](const Permit& permit) {
    return permit.skill_id == skill_id &&
           std::ranges::any_of(targets, [&permit](const AttackTarget& target) {
             return target.mob_id == permit.target;
           });
  });
  if (found == live.end()) {
    found = std::ranges::find(live, skill_id, &Permit::skill_id);
  }
  if (found == live.end()) {
    return false;
  }
  std::ranges::rotate(found, found + 1, live.end());
  --count_;
  return true;
}

void ForceAtomRewards::Issue(const Reward& reward) {
  if (count_ == rewards_.size()) {
    std::ranges::rotate(rewards_, rewards_.begin() + 1);
    --count_;
  }
  rewards_[count_++] = reward;
}

std::optional<ForceAtomRewards::Reward> ForceAtomRewards::Take(
    const uint32_t key, const std::chrono::steady_clock::time_point now) {
  const std::span<Reward> held = std::span(rewards_).first(count_);
  const auto found = std::ranges::find(held, key, &Reward::key);
  if (found == held.end()) {
    return std::nullopt;
  }
  const Reward reward = *found;
  std::ranges::rotate(found, found + 1, held.end());
  --count_;
  if (reward.expire < now) {
    return std::nullopt;
  }
  return reward;
}

void NonTargetForceAtomPermits::Issue(const Permit& permit) {
  if (count_ == permits_.size()) {
    std::ranges::rotate(permits_, permits_.begin() + 1);
    --count_;
  }
  permits_[count_++] = Held{.permit = permit, .mobs = {}, .mob_count = 0};
}

void NonTargetForceAtomPermits::DropExpired(
    const std::chrono::steady_clock::time_point now) {
  const std::span<Held> held = std::span(permits_).first(count_);
  const auto [first, last] = std::ranges::remove_if(
      held, [now](const Held& entry) { return entry.permit.expire < now; });
  count_ -= static_cast<size_t>(last - first);
}

size_t NonTargetForceAtomPermits::CountLive(
    const int32_t skill_id, const std::chrono::steady_clock::time_point now) {
  DropExpired(now);
  return static_cast<size_t>(std::ranges::count_if(
      std::span(permits_).first(count_), [skill_id](const Held& entry) {
        return entry.permit.skill_id == skill_id;
      }));
}

std::expected<int32_t, std::string_view> NonTargetForceAtomPermits::TakeHit(
    const int32_t skill_id, const uint32_t create_time,
    const std::span<const AttackTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  DropExpired(now);
  const std::span<Held> live = std::span(permits_).first(count_);
  const auto found = std::ranges::find_if(live, [&](const Held& entry) {
    return entry.permit.skill_id == skill_id &&
           entry.permit.create_time == create_time;
  });
  if (found == live.end()) {
    return std::unexpected(
        std::string_view("no live atom of that create time"));
  }
  Held& atom = *found;
  if (std::cmp_greater(targets.size(), atom.permit.hits_left)) {
    return std::unexpected(
        std::string_view("more hits than the atom has left"));
  }
  std::array<HitMob, constants::kMaxNonTargetForceAtomHitMobs> mobs = atom.mobs;
  size_t mob_count = atom.mob_count;
  for (const AttackTarget& target : targets) {
    const std::span<const HitMob> hit = std::span(mobs).first(mob_count);
    const auto found_mob =
        std::ranges::find(hit, target.mob_id, &HitMob::mob_id);
    auto index = static_cast<size_t>(found_mob - hit.begin());
    if (found_mob == hit.end()) {
      if (std::cmp_greater_equal(mob_count, atom.permit.max_mobs) ||
          mob_count == mobs.size()) {
        return std::unexpected(
            std::string_view("more mobs than the atom hits"));
      }
      index = mob_count++;
      mobs[index] = HitMob{.mob_id = target.mob_id, .hits = 0};
    }
    if (++mobs[index].hits > atom.permit.max_hits_per_mob) {
      return std::unexpected(std::string_view("a mob hit past its limit"));
    }
  }
  atom.mobs = mobs;
  atom.mob_count = mob_count;
  atom.permit.hits_left -= static_cast<int32_t>(targets.size());
  return atom.permit.reach;
}

void NonTargetForceAtomPermits::Drop(const uint32_t key) {
  const std::span<Held> held = std::span(permits_).first(count_);
  const auto found = std::ranges::find_if(
      held, [key](const Held& entry) { return entry.permit.key == key; });
  if (found == held.end()) {
    return;
  }
  std::ranges::rotate(found, found + 1, held.end());
  --count_;
}

void ExplosionTickets::DropExpired(
    const std::chrono::steady_clock::time_point now) {
  const std::span<Ticket> held = std::span(tickets_).first(count_);
  const auto [first, last] = std::ranges::remove_if(
      held, [now](const Ticket& ticket) { return ticket.expire < now; });
  count_ -= static_cast<size_t>(last - first);
}

void ExplosionTickets::Arm(
    const int32_t skill_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point not_before,
    const std::chrono::steady_clock::time_point expire,
    const std::chrono::steady_clock::time_point now) {
  DropExpired(now);
  const std::span<Ticket> held = std::span(tickets_).first(count_);
  const auto [first, last] =
      std::ranges::remove_if(held, [&](const Ticket& ticket) {
        return ticket.skill_id == skill_id && ticket.mob_id == mob_id &&
               ticket.key == 0;
      });
  count_ -= static_cast<size_t>(last - first);
  if (count_ == tickets_.size()) {
    const std::span<const Ticket> full = std::span(tickets_).first(count_);
    const auto armed = std::ranges::find(full, uint32_t{0}, &Ticket::key);
    std::ignore = Remove(
        armed == full.end() ? 0 : static_cast<size_t>(armed - full.begin()));
  }
  tickets_[count_++] = Ticket{.skill_id = skill_id,
                              .mob_id = mob_id,
                              .key = 0,
                              .point = {},
                              .not_before = not_before,
                              .expire = expire};
}

std::optional<uint32_t> ExplosionTickets::Issue(
    const int32_t skill_id, const uint32_t mob_id, const AttackPoint point,
    const std::chrono::steady_clock::time_point now,
    const std::chrono::steady_clock::time_point expire) {
  DropExpired(now);
  const std::span<Ticket> held = std::span(tickets_).first(count_);
  const auto found = std::ranges::find_if(held, [&](const Ticket& ticket) {
    return ticket.skill_id == skill_id && ticket.mob_id == mob_id &&
           ticket.key == 0 && now >= ticket.not_before;
  });
  if (found == held.end()) {
    return std::nullopt;
  }
  do {
    ++next_key_;
  } while (next_key_ == 0 || next_key_ == kExplosionGoneMobKey);
  found->key = next_key_;
  found->point = point;
  found->expire = expire;
  return found->key;
}

std::optional<AttackPoint> ExplosionTickets::Take(
    const int32_t skill_id, const uint32_t key,
    const std::chrono::steady_clock::time_point now) {
  DropExpired(now);
  const std::span<Ticket> held = std::span(tickets_).first(count_);
  const auto found = std::ranges::find_if(held, [&](const Ticket& ticket) {
    return ticket.key != 0 && ticket.key == key && ticket.skill_id == skill_id;
  });
  if (found == held.end()) {
    return std::nullopt;
  }
  return Remove(static_cast<size_t>(found - held.begin()));
}

std::optional<AttackPoint> ExplosionTickets::TakeOldest(
    const int32_t skill_id, const std::span<const AttackTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  DropExpired(now);
  const std::span<const Ticket> held = std::span(tickets_).first(count_);
  const auto issued = [skill_id](const Ticket& ticket) {
    return ticket.key != 0 && ticket.skill_id == skill_id;
  };
  auto found = std::ranges::find_if(held, [&](const Ticket& ticket) {
    return issued(ticket) &&
           std::ranges::contains(targets, ticket.mob_id, &AttackTarget::mob_id);
  });
  if (found == held.end()) {
    found = std::ranges::find_if(held, issued);
  }
  if (found == held.end()) {
    return std::nullopt;
  }
  return Remove(static_cast<size_t>(found - held.begin()));
}

AttackPoint ExplosionTickets::Remove(const size_t index) {
  const std::span<Ticket> held = std::span(tickets_).first(count_);
  const AttackPoint point = held[index].point;
  std::ranges::rotate(held.subspan(index),
                      held.begin() + static_cast<std::ptrdiff_t>(index + 1));
  --count_;
  return point;
}

std::string_view BulletErrorName(const BulletError error) {
  switch (error) {
    case BulletError::kNoBullet:
      return "no item in the bullet slot";
    case BulletError::kWrongBullet:
      return "the bullet slot holds no bullet for the weapon";
    case BulletError::kNotEnough:
      return "the bullet slot holds too few";
  }
  return "unknown";
}

std::expected<std::optional<BulletConsume>, BulletError> PlanBulletConsume(
    const character::CharacterData& character,
    const stat::TemporaryStats& temporary, const AttackRequest& request,
    const wz::SkillLevelData& skill) {
  using stat::CharacterTemporaryStat;
  const int32_t job = character.character_stat().job;
  const bool use_bullet_melee = IsUseBulletMeleeAttack(request);
  if ((request.type != AttackType::kShoot && !use_bullet_melee) ||
      request.box_attack ||
      !IsMagnumRequired(character, temporary, request.skill_id) ||
      temporary.GetValue(CharacterTemporaryStat::kNoBulletConsume) != 0) {
    return std::nullopt;
  }
  // 0x14E5432 still attacks with slot 0 when no stack holds enough stars
  if (use_bullet_melee &&
      (request.bullet_position == 0 ||
       ContainsSkill(kNoconsumeUsebulletMeleeAttackSkills, request.skill_id))) {
    return std::nullopt;
  }
  const inventory::InventoryItem* weapon =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(-static_cast<int16_t>(
              std::to_underlying(item::BodyPart::kWeapon))));
  if (weapon == nullptr) {
    return std::nullopt;
  }
  const int32_t weapon_item_id = item::Base(weapon->item).item_id;
  const item::WeaponType weapon_type = character::GetWeaponType(weapon_item_id);
  if (weapon_type != item::WeaponType::kBow &&
      weapon_type != item::WeaponType::kCrossbow &&
      weapon_type != item::WeaponType::kThrowingGlove &&
      weapon_type != item::WeaponType::kGun) {
    return std::nullopt;
  }
  // is_adventurer_archor 0x4A10F0 jobs with 3000002 above 0 (0x14F28C7)
  if (job::IsJobBranch(job, job::Job::kArcher) &&
      skill::GetSkillLevel(
          character, skill::SkillIdValue(skill::SkillId::kArcherArcheryMastery))
              .level > 0) {
    return std::nullopt;
  }
  int32_t needed = 1;
  if (skill.bullet_consume() > 0) {
    needed = skill.bullet_consume();
  } else if (skill.bullet_count() > 0) {
    needed = skill.bullet_count();
  }
  if (temporary.GetValue(CharacterTemporaryStat::kShadowPartner) != 0) {
    needed *= 2;
  }
  const auto position = static_cast<int16_t>(request.bullet_position);
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kConsume).Find(position);
  if (slot == nullptr) {
    return std::unexpected(BulletError::kNoBullet);
  }
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot->item);
  if (bundle == nullptr ||
      !IsCorrectBulletItem(weapon_item_id, bundle->base.item_id)) {
    return std::unexpected(BulletError::kWrongBullet);
  }
  if (std::cmp_less(bundle->number, needed)) {
    return std::unexpected(BulletError::kNotEnough);
  }
  return BulletConsume{
      .position = position, .item_id = bundle->base.item_id, .count = needed};
}

// CUserLocal::SetDamaged 0x150A9F0
bool HitRequest::Decode(net::InPacket& packet) {
  rand = packet.Decode4();
  update_time = packet.Decode4();
  attack_index = static_cast<int8_t>(packet.Decode1());
  element = packet.Decode1();
  damage = static_cast<int32_t>(packet.Decode4());
  // CUserLocal::SetDamagedByMobSkill 0x14D5870 writes two 0 bytes, then these
  if (attack_index == kHitBySkillObject) {
    [[maybe_unused]] const uint8_t zero_after_damage = packet.Decode1();
    calc_damage_stat_index = packet.Decode1();
    mob_skill_id = static_cast<int32_t>(packet.Decode4());
    mob_skill_level = static_cast<int32_t>(packet.Decode4());
    mob_skill_param = packet.Decode4();
    return !packet.failed();
  }
  if (!by_mob()) {
    const uint8_t first_after_damage = packet.Decode1();
    calc_damage_stat_index = packet.Decode1();
    if (attack_index == kHitByOnekill) {
      return !packet.failed() && packet.remaining() == 0;
    }
    if (attack_index == kHitByObstacleAtom) {
      field_object_id = packet.Decode4();
      [[maybe_unused]] const uint8_t zero_after_atom = packet.Decode1();
      return !packet.failed();
    }
    if (attack_index == kHitByHekatonFieldSkill) {
      field_object_id = packet.Decode4();
      hekaton_type = packet.Decode2();
      return !packet.failed();
    }
    obstacle = packet.Decode2();
    const uint8_t last = packet.Decode1();
    if (attack_index == kHitByClientTick) {
      tick_poison_high = first_after_damage;
      tick_value = obstacle;
      tick_source = last;
    }
    return !packet.failed();
  }
  [[maybe_unused]] const uint8_t unknown_after_damage = packet.Decode1();
  calc_damage_stat_index = packet.Decode1();
  template_id = static_cast<int32_t>(packet.Decode4());
  mob_id = packet.Decode4();
  left = packet.Decode1() != 0;
  power_guard_skill_id = static_cast<int32_t>(packet.Decode4());
  reflect_damage = static_cast<int32_t>(packet.Decode4());
  guard = packet.Decode1();
  const uint8_t guard_kind = packet.Decode1();
  if (guard_kind > std::to_underlying(PageGuard::kTouch)) {
    return false;
  }
  page_guard = static_cast<PageGuard>(guard_kind);
  if (page_guard == PageGuard::kTouch || reflect_damage > 0) {
    [[maybe_unused]] const uint8_t reflect_type = packet.Decode1();
    [[maybe_unused]] const uint32_t reflect_mob_id = packet.Decode4();
    reflect_hit_action = packet.Decode1();
    [[maybe_unused]] const uint16_t reflect_unknown_x = packet.Decode2();
    [[maybe_unused]] const uint16_t reflect_unknown_y = packet.Decode2();
    reflect_x = static_cast<int16_t>(packet.Decode2());
    reflect_y = static_cast<int16_t>(packet.Decode2());
  }
  stance = packet.Decode1();
  evasion_skill_id = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

// CUserLocal::DoActiveSkill_Prepare 0x153C6E0
bool SkillPrepareRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  attack_speed = packet.Decode1();
  has_rect_move = IsKeydownRectMoveSkill(skill_id);
  if (has_rect_move) {
    rect_move_x = static_cast<int16_t>(packet.Decode2());
    rect_move_y = static_cast<int16_t>(packet.Decode2());
  }
  unknown_53496 = packet.Decode4();
  has_position = skill_id == kPreparePositionSkill;
  if (has_position) {
    x = static_cast<int16_t>(packet.Decode2());
    y = static_cast<int16_t>(packet.Decode2());
  }
  return !packet.failed();
}

bool MovingShootAttackPrepareRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  attack_speed = packet.Decode1();
  return !packet.failed() && packet.remaining() == 0;
}

bool IsWildhunterRidingShotSkill(const int32_t skill_id) {
  return std::ranges::contains(kWildhunterRidingShotSkills, skill_id);
}

bool RepeatSkillStateRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  level = packet.Decode1();
  state = packet.Decode1();
  return !packet.failed() && packet.remaining() == 0;
}

bool SkillEffectRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  unknown_effect_byte = packet.Decode1();
  layout = GetSkillEffectLayout(skill_id);
  point_count = GetSkillEffectPointCount(layout);
  for (int32_t& point : std::span(points).first(point_count)) {
    point = static_cast<int32_t>(packet.Decode4());
  }
  return !packet.failed() &&
         (layout == SkillEffectLayout::kUnsupported || packet.remaining() == 0);
}

AttackerStat MakeAttackerStat(const character::CharacterData& character,
                              const stat::BasicStat& basic,
                              const stat::SecondaryStat& secondary,
                              const stat::TemporaryStats& temporary) {
  const character::CharacterStat& base = character.character_stat();
  const bool has_basic = basic.level > 0;
  int32_t item_pad = 0;
  int32_t item_mad = 0;
  character.inventory(inventory::InventoryType::kEquip)
      .ForEachItem([&](const inventory::InventoryItem& entry) {
        if (entry.position >= 0) {
          return;
        }
        if (const auto* equip = std::get_if<item::ItemSlotEquip>(&entry.item)) {
          const item::ItemSlotEquipBase stats = item::GetEquipStats(*equip);
          item_pad += stats.pad;
          item_mad += stats.mad;
        }
      });
  const auto buff =
      [&](const std::span<const stat::CharacterTemporaryStat> stats) {
        int32_t total = 0;
        for (const stat::CharacterTemporaryStat id : stats) {
          if (const stat::TemporaryStatEntry* entry = temporary.Get(id)) {
            total += std::max(entry->value, 0);
          }
        }
        return total;
      };
  const int64_t max_hp = has_basic ? basic.mhp : base.max_hp;
  const bool davenger =
      std::ranges::contains(kDavengerJobs, static_cast<job::Job>(base.job));
  return AttackerStat{
      .level = base.level,
      .str = has_basic ? basic.str : base.str,
      .dex = has_basic ? basic.dex : base.dex,
      .int_ = has_basic ? basic.int_ : base.int_,
      .luk = has_basic ? basic.luk : base.luk,
      .max_hp_stat = davenger
                         ? max_hp * constants::kDavengerHpPerStatNumerator /
                               constants::kDavengerHpPerStatDenominator
                         : 0,
      .pad = std::max(secondary.pad(), item_pad) + buff(kPadBuffs),
      .mad = std::max(secondary.mad(), item_mad) + buff(kMadBuffs),
      .damage_r = buff(kDamageRateBuffs)};
}

// Not CalcDamage::GetMaxDamage: every stat a line can reach, times headroom
int64_t GetProvisionalMaxDamage(const AttackerStat& attacker,
                                const wz::SkillLevelData& skill) {
  const int64_t stats = int64_t{attacker.str} + attacker.dex + attacker.int_ +
                        attacker.luk + attacker.level + attacker.max_hp_stat;
  const int64_t attack = constants::kProvisionalBareHandAttack +
                         std::max(attacker.pad, attacker.mad);
  const int64_t skill_percent =
      skill.valid() ? std::max<int64_t>(util::kPercent, skill.damage())
                    : util::kPercent;
  const int64_t bound = stats * kPrimaryStatFactor * attack / util::kPercent *
                        skill_percent / util::kPercent *
                        (util::kPercent + attacker.damage_r) / util::kPercent *
                        constants::kProvisionalDamageHeadroom;
  return std::clamp<int64_t>(bound, 1, constants::kMaxDamageLine);
}

AttackReach GetAttackReach(const wz::SkillLevelData& skill) {
  if (!skill.valid()) {
    return AttackReach{.x = constants::kAttackRangeX,
                       .y = constants::kAttackRangeY};
  }
  return AttackReach{
      .x = constants::kAttackRangeX +
           std::max(std::abs(skill.lt_x()), std::abs(skill.rb_x())),
      .y = constants::kAttackRangeY +
           std::max(std::abs(skill.lt_y()), std::abs(skill.rb_y()))};
}

std::optional<AttackReach> GetChainHopReach(const int32_t skill_id,
                                            const wz::SkillLevelData& skill) {
  // CMobPool::FindHitMobByChainMoreThanTwo 0xAF3210: x y, up y + 50 or down y
  constexpr int32_t kChainMoreThanTwoRaiseY = 50;
  // CMobPool::FindHitMobByChainlightning 0xAF3040: 150 up or down
  constexpr int32_t kChainLightningHopY = 150;
  // TryDoingMagicAttack 0x14FE6BC uses 150 when Skill.wz has no y
  constexpr int32_t kChainLightningDefaultHopX = 150;
  if (IsSkill(skill_id, skill::SkillId::kLuminous4Reflection)) {
    return AttackReach{
        .x = skill.y() + constants::kChainHopSlack,
        .y = skill.y() + kChainMoreThanTwoRaiseY + constants::kChainHopSlack};
  }
  if (IsAnySkill(skill_id, {skill::SkillId::kArchmageThunderColdChainLightning,
                            skill::SkillId::kEvan10Blaze})) {
    const int32_t hop_x =
        skill.y() > 0 ? skill.y() : kChainLightningDefaultHopX;
    return AttackReach{.x = hop_x + constants::kChainHopSlack,
                       .y = kChainLightningHopY + constants::kChainHopSlack};
  }
  return std::nullopt;
}

bool IsAngledBladeSkill(const int32_t skill_id) {
  return skill_id == skill::SkillIdValue(
                         skill::SkillId::kZero3GrandRollingCrossBlade) ||
         skill_id == skill::SkillIdValue(
                         skill::SkillId::kZero3AdvancedRollingAssaultBlade);
}

int64_t GetMaxMobDamage(const wz::MobTemplate& mob, const int8_t attack_index) {
  int64_t attack = std::max(mob.pa_damage(), mob.ma_damage());
  if (attack_index >= 0 &&
      static_cast<size_t>(attack_index) < mob.attacks().size()) {
    const wz::MobAttackInfo& info =
        mob.attacks()[static_cast<size_t>(attack_index)];
    attack = std::max<int64_t>(attack, info.fix_damage);
  }
  attack =
      std::max(attack, int64_t{mob.level()} * constants::kMobDamagePerLevel);
  return attack * constants::kMobDamageHeadroom;
}

namespace {

struct StanceJobSkill {
  int32_t job = 0;
  int32_t skill_id = 0;
};
// get_stance_skill_id 0xC715B0: the jobs whose stance skill is fixed
constexpr std::array<StanceJobSkill, 15> kStanceJobSkills = {{
    {.job = 212, .skill_id = 2121004},
    {.job = 222, .skill_id = 2221004},
    {.job = 232, .skill_id = 2321004},
    {.job = 434, .skill_id = 4341007},
    {.job = 532, .skill_id = 5321010},
    {.job = 572, .skill_id = 5721066},
    {.job = 1112, .skill_id = 11121006},
    {.job = 2112, .skill_id = 21121003},
    {.job = 2218, .skill_id = 22181004},
    {.job = 2312, .skill_id = 23121054},
    {.job = 3212, .skill_id = 32111014},
    {.job = 3612, .skill_id = 36121004},
    {.job = 5112, .skill_id = 51121004},
    {.job = 6511, .skill_id = 65111004},
    {.job = 6512, .skill_id = 65111004},
}};
// is_stance_skill 0xC6E840, the stolen Stance reasons a Phantom shows
constexpr std::array<int32_t, 20> kStanceSkills = {
    2121004,  2221004,  2321004,  4341007,  5321010,  5721066,  11121006,
    20040219, 20040220, 21121003, 22181004, 23121054, 32111014, 36121004,
    42101023, 42121023, 51121004, 65111004, 80001415, 80011059};

}  // namespace

int32_t GetStanceSkillId(const int32_t job, const int32_t stance_reason) {
  for (const StanceJobSkill& row : kStanceJobSkills) {
    if (row.job == job) {
      return row.skill_id;
    }
  }
  if (job::IsKannaJob(job)) {
    return stance_reason;
  }
  if ((job::IsJobBranch(job, job::Job::kPhantom) ||
       job == job::JobId(job::Job::kPhantomJr)) &&
      std::ranges::contains(kStanceSkills, stance_reason)) {
    return stance_reason;
  }
  return 0;
}

}  // namespace lonems::game::combat
