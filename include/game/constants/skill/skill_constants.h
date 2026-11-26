#ifndef LONEMS_GAME_CONSTANTS_SKILL_SKILL_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SKILL_SKILL_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// GetCurrentHyperSkillResetCost 0x16893C0 reads the reset count from this QR
inline constexpr uint16_t kHyperSkillResetCountQuestRecord = 7965;
// 0x16893C0 cost table 0x1DFEAC4 by reset count, the last for any more
inline constexpr auto kHyperSkillResetCosts = std::to_array<int32_t>({
    100'000,
    1'000'000,
    2'000'000,
    5'000'000,
    10'000'000,
});

// Regen heals n HP this often (String.wz Recovery: 24 HP in 30 s at x 4)
inline constexpr std::chrono::seconds kRegenHealInterval{5};
// CP 224 units a client frame may pay ahead of the server's whole seconds
inline constexpr int64_t kDotHealUnitSlack = 1;
// Entries one indie stat keeps, so a full LP 45 stays far below 0xFFFF bytes
inline constexpr size_t kMaxIndieTempStatEntries = 32;
// Erased temporary stat entries kept for the attack count grace
inline constexpr size_t kRecentlyEndedTemporaryStats = 16;
// Changed entries one LP 45 or LP 46 keeps the earlier state of
inline constexpr size_t kMaxTemporaryStatBefore = 4;

// How far past a party skill's lt / rb a member may stand, since the
// caster's and the member's server positions lag behind their clients
inline constexpr int32_t kPartySkillRangeSlackX = 150;
inline constexpr int32_t kPartySkillRangeSlackY = 100;
// The most stats one party skill hands to each member
inline constexpr size_t kMaxPartySkillStats = 16;

// Zone mobs one MobZoneState set holds, so LP 45 stays small
inline constexpr size_t kMaxMobZoneStateMobs = 16;
// MobZoneState n while the set holds a mob. No client code reads r or t
inline constexpr int32_t kMobZoneStateOn = 1;
// MobZoneState t: it lasts until the user leaves the zone or the field
inline constexpr int32_t kMobZoneStateDurationMs = 2'000'000'000;
// StopForceAtom angles kept, the Tempest Blades bulletCount maximum
inline constexpr size_t kMaxStopForceAtomAngles = 5;

// A CP 145 counts only this soon after the attack it follows
inline constexpr std::chrono::milliseconds kFinalAttackRequestWindow{1000};
// A longer LP 672 delay is cut to this, so a grant never waits long
inline constexpr std::chrono::milliseconds kMaxFinalAttackDelay{2000};
// A granted final attack may arrive this long after the client fires it
inline constexpr std::chrono::milliseconds kFinalAttackGrantSlack{2000};

// Levels of the account's best character per Blessing of the Fairy level
inline constexpr int32_t kBlessingOfTheFairyLevelStep = 10;
// Levels of the best Cygnus or Mihile per Empress's Blessing level
inline constexpr int32_t kEmpressBlessingLevelStep = 5;
// nPvPModeLevel: is_able_passive_skill_pvp_mode_level 0xC73E20 passes at 2
inline constexpr uint8_t kPvpModeLevel = 2;
// The level of a link skill original the server grants, only presence counts
inline constexpr int32_t kLinkedOriginalSkillLevel = 1;
// The least time between two skill level mismatch logs of one user
inline constexpr std::chrono::seconds kSkillLevelMismatchLogInterval{10};

// Force atoms one user may hold unfired: two Meso Explosions of 30 in flight
inline constexpr size_t kMaxForceAtomPermits = 64;
// CForceAtom's 5000 ms life and a second for the attack on its way
inline constexpr std::chrono::milliseconds kForceAtomPermitTime{6000};
// Rewarded atoms one user may have in flight: a 6 mob Demon Lash twice
inline constexpr size_t kMaxForceAtomRewards = 32;
// CP 293 entries one packet may carry
inline constexpr uint32_t kMaxForceAtomCollisions = 64;
// CForceAtom::CreateForceAtom m_tRemoveTime: start delay + 5000 ms
inline constexpr std::chrono::milliseconds kForceAtomLife{5000};
// Non-target atoms one user may hold: four tiers of four orbs
inline constexpr size_t kMaxNonTargetForceAtoms = 16;
// UpdateAttackCollision 0x8A37D0 lists at most 15 mobs per atom tick
inline constexpr size_t kMaxNonTargetForceAtomHitMobs = 15;
// Mobs one user may have armed or exploding, past the client's 16 LP 619s
inline constexpr size_t kMaxExplosionTickets = 64;
// kForceAtomLife and a second for the last CP 575 of an orb on its way
inline constexpr std::chrono::milliseconds kNonTargetForceAtomLife{6000};
// UpdateEmberExplosionAttack 0x1493870 drops a queued LP 619 after 3000 ms
inline constexpr std::chrono::milliseconds kExplosionTicketLife{4000};
// CUserLocal::CMicroBuff entries, one per dodge skill 0x1B095E0 lists
inline constexpr size_t kMaxMicroBuffs = 5;
// How long after LP 642 left the client may still start its micro buff
inline constexpr std::chrono::milliseconds kMicroBuffEndSlack{2000};
// A dodge skill sends LP 642 at least this far apart, its Skill.wz time
inline constexpr std::chrono::seconds kMinDodgeReadyInterval{1};
// A toggle's term. SecondaryStat::CheckByTime 0x41FC80 ends a term 0 at once
inline constexpr int32_t kToggleTermMs = 2'000'000'000;

// A Teleport Mastery CP 108 counts only this soon after an accepted Teleport
inline constexpr std::chrono::milliseconds kTeleportMasteryWindow{1000};
// Infinity grows its n and heals this often (its String.wz text)
inline constexpr std::chrono::seconds kInfinityGrowInterval{4};
// Freezing Crush draws five stack frames, mob/0 to mob/4
inline constexpr int32_t kMaxIceStacks = 5;
// The Poison Mist after a Flame Haze is free this long after the Haze
inline constexpr std::chrono::milliseconds kFlameHazeMistWindow{1500};
// How far a forced Poison Mist point may lie from the user or a hit mob
inline constexpr int32_t kForcedMistSlack = 200;
// The most rects one CP 146 may create, one per foothold segment in range
inline constexpr size_t kMaxAreaDotRects = 32;
// Ignite sends one CP 146 per target, which kMaxMobCount caps at 15
inline constexpr size_t kMaxHeldAreaDotRequests = 15;
// The rects all held CP 146s of a user may carry together
inline constexpr size_t kMaxHeldAreaDotRects = 64;
// A held CP 146 counts only this soon before the attack sent after it
inline constexpr std::chrono::milliseconds kAreaDotRequestWindow{1500};
// How far a CP 146 rect may lie outside its attack's box
inline constexpr int32_t kAreaDotRequestRectSlack = 120;
// Affected areas apply their effect to mobs inside this often
inline constexpr std::chrono::seconds kAreaTick{1};
// The most affected areas one field holds, so its tick stays short
inline constexpr size_t kMaxAreasPerField = 64;
// A CP 109 hit of one mob may come this much sooner than the area's subTime
inline constexpr std::chrono::milliseconds kAreaDotSlack{300};
// The most mobs one CP 109 may hit
inline constexpr size_t kMaxAreaDotTargets = 15;
// Mobs one area remembers for its CP 109 pacing, the oldest goes first
inline constexpr size_t kMaxAreaDotMobs = 32;
// How far a CP 109 target may lie outside its area's rect
inline constexpr int32_t kAreaDotRectSlack = 60;
// How long past its attack phase a phased area's CP 109 is still accepted
inline constexpr std::chrono::milliseconds kAreaPhaseSlack{1000};
// Two Wind Cutters' 8 twisters (cast and tag assist) and two Storm Breaks
inline constexpr size_t kMaxGrenades = 18;
// Early arrival allowed for a grenade's keyless chain attack
inline constexpr std::chrono::milliseconds kGrenadeChainSlack{100};
// Past its time plus this the server ends a grenade the client never closed
inline constexpr std::chrono::milliseconds kGrenadeLifeSlack{1000};
// A Bomb grenade's client life also holds the throw's action delay
inline constexpr std::chrono::milliseconds kGrenadeThrowDelaySlack{1500};
// How much sooner than its grenade's time a Bomb attack may come
inline constexpr std::chrono::milliseconds kGrenadeExplosionEarlySlack{500};
// Rush bomb times mix units (2221012 is in ms), so the fallback is capped
inline constexpr std::chrono::seconds kGrenadeMaxLife{30};
// How far a CP 257 throw point may lie from the thrower
inline constexpr int32_t kGrenadeThrowSlack = 200;
// Map.wz Physics.img walkSpeed, px/s of a CGrenade walking at speed 1
inline constexpr int32_t kGrenadeWalkSpeedPx = 125;
// How far a SetMove walk speed may differ from Wind Striker's t
inline constexpr double kGrenadeWalkSpeedSlack = 0.01;
// A grenade's next pass may come this much sooner than its attackDelay
inline constexpr std::chrono::milliseconds kGrenadePassSlack{100};
// Each Freezing Breath tick keeps its mobs frozen this long
inline constexpr std::chrono::seconds kFreezingBreathFreezeTime{1};
// CUserLocal::Update 0x1529701 sends a tick at most this often
inline constexpr std::chrono::milliseconds kFreezingBreathTickInterval{240};
// A tick may come this much sooner than the client's interval
inline constexpr std::chrono::milliseconds kFreezingBreathTickSlack{80};
// How far outside a door's rect a CP 343 requester's position may lie
inline constexpr int32_t kTownPortalEnterSlack = 30;
// A CP 147 Holy Fountain use counts at most this often per user
inline constexpr std::chrono::seconds kHolyFountainUseInterval{1};
// How far a CP 147 point may lie from the user's server position
inline constexpr int32_t kHolyFountainUseSlack = 150;
// How far a Mystic Door or Holy Fountain cast point may lie from the user
inline constexpr int32_t kTownPortalCastSlack = kPartySkillRangeSlackX;
// CTownPortalPool::TryEnterTownPortal 0xD95F10 door rect half sizes
inline constexpr int32_t kTownPortalHalfWidth = 20;
inline constexpr int32_t kTownPortalHalfHeight = 50;
// CUserLocal::DoActiveSkill_TownPortal 0x153B4B0: no door this near a portal
inline constexpr int32_t kTownPortalPortalDistance = 50;
// DoActiveSkill_RequestRecoveryArea 0x1544020: no fountain this near a portal
inline constexpr int32_t kHolyFountainPortalDistance = 60;

// Summons one CP 111 hit may run a kSummonedAllyHit for
inline constexpr size_t kMaxAllyHitSummoned = 16;
// GetProperBulletPosition 0x149614E: 4111009 shoots NoBulletConsume n + this
inline constexpr int32_t kShadowStarsItemBase = 2069999;
// GetProperBulletPosition 0x149618B: 5201008 shoots NoBulletConsume n + this
inline constexpr int32_t kInfinityBlastItemBase = 2329999;
// How long after the spend a boosted shot is still the client's own state
inline constexpr std::chrono::milliseconds kQuickDrawSpendGrace{1000};
// Latency allowed on top of the Wings jump's permitTime
inline constexpr std::chrono::milliseconds kWingsGlideSlack{500};
// What a double adds to its face's value, which no Skill.wz key holds
inline constexpr int32_t kDoubleDiceBonus = 10;
// aDiceInfo IMPr on dice face 7, which no Skill.wz key holds
inline constexpr int32_t kUnknownDiceFaceSevenValue = 20;
// How long Stun Mastery's stun lasts, which no Skill.wz key holds
inline constexpr std::chrono::seconds kStunMasteryDuration{2};
// The UnityOfPower stacks Power Unity's text allows
inline constexpr int32_t kPowerUnityMaxStacks = 4;
// The 5120011 SkillValues slot: the steady ms Pirate's Revenge may fire again
inline constexpr size_t kViperRevengeReadyValue = 0;
// The mark burn deals nothing, CMob::DotDamageUpdate 0xAD4240 skips it
inline constexpr int32_t kMarkBurnDamage = 0;
// The mark burn's tInterval, which no client code reads for a mark
inline constexpr std::chrono::milliseconds kMarkBurnInterval{1000};
// Half the size of the rect the mark stars start in around the marked mob
inline constexpr int32_t kMarkStarRectHalf = 60;
// FORCE_ATOM_INFO nStartDelay of a mark star
inline constexpr int32_t kMarkStarStartDelay = 0;
// Frailty Curse's mob stats last this long, the area tick refreshes them
inline constexpr std::chrono::seconds kFrailtyCurseStatTime{2};
// How far a Frailty Curse cast point may lie from the user
inline constexpr int32_t kCastPointSlack = 150;
// Critical Growth's rate restarts at its step once it would pass this
inline constexpr int32_t kCriticalGrowingMax = 100;
// The Body Count cap, Assassinate's damage branch adds kp at this count
inline constexpr int32_t kMaxBodyCount = 3;
// 4221014 exceedInfo/list/1/time: how long the finisher may follow
inline constexpr std::chrono::milliseconds kAssassinateWindow{30000};
// A Pickpocket meso is mob level x Pickpocket x percent, times a roll in this
inline constexpr int32_t kPickpocketMesoMinRate = 50;
inline constexpr int32_t kPickpocketMesoMaxRate = 100;
// How far Phase Dash pushes a meso along the floor, no client value
inline constexpr int32_t kPhaseDashPushDistance = 150;
// Mesos one cast may move: Meso Explosion's 30, Phase Dash's 45
inline constexpr size_t kMaxMovedMesoDrops = 64;
// The most info/skill ids one mastery book lists, Item.wz has at most three
inline constexpr size_t kMaxSkillLearnItemSkills = 8;
// The 0x15356D0 action delay floor before the Chains of Hell follow-up
inline constexpr std::chrono::milliseconds kSerialAttackMinDelay{660};
// Early arrival allowed for a serial attack, the client clock runs ahead
inline constexpr std::chrono::milliseconds kSerialAttackEarlySlack{200};
// How long a Chains of Hell follow-up may take before its ticket lapses
inline constexpr std::chrono::milliseconds kSerialAttackTimeout{3000};
// Its text: invincible during the pull and for 3 seconds after
inline constexpr std::chrono::milliseconds kChainsOfHellInvincibleTime{3000};
// Its text: Shadow Meld triggers at most once every 5 seconds
inline constexpr std::chrono::milliseconds kShadowMeldCooldown{5000};
// Its text: Life Drain heals at most 20% of max HP per attack
inline constexpr int32_t kLifeDrainMaxHpRate = 20;
// Tolerance on Asura's Anger subTime between two CP 108 hits
inline constexpr std::chrono::milliseconds kBodyAttackSlack{50};
// UpdateRepeatSkillEffect 0x1461288 tests CygnusElementSkill n for nonzero
inline constexpr int32_t kCygnusElementActive = 1;
// TryDoingMeleeAttack 0x14DF3CB tests StrikerHyperElectric n for nonzero
inline constexpr int32_t kPrimalBoltActive = 1;
// The shortest gap between two timer refreshes of a full Lightning stack
inline constexpr std::chrono::seconds kLightningStackRefreshInterval{5};
// SoulArrow n of a skill with no value of its own, tested for nonzero
inline constexpr int32_t kSoulArrowActive = 1;
// StormBringer n, which no client function reads
inline constexpr int32_t kStormBringerActive = 1;
// How often an Emerald Flower slows the mobs in its rect again
inline constexpr std::chrono::milliseconds kEmeraldAuraInterval{1000};
// How long a mob keeps the flower's stats after its last refresh
inline constexpr std::chrono::milliseconds kEmeraldAuraLinger{2000};
// Pinpoint Pierce has no time key, its mark lasts this long
inline constexpr std::chrono::seconds kPinpointPierceDebuff{10};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SKILL_SKILL_CONSTANTS_H_
