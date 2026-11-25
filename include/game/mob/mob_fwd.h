#ifndef LONEMS_GAME_MOB_MOB_FWD_H_
#define LONEMS_GAME_MOB_MOB_FWD_H_

#include <cstddef>
#include <cstdint>

namespace lonems::game::stat {
template <typename Stat, size_t kBits>
class Flag;
}  // namespace lonems::game::stat

namespace lonems::game::mob {

class Mob;
class MobBehavior;
class MobBehaviorContext;
class FieldEliteState;
class EliteBossBoard;
struct MobSpawnTraits;
struct MobTemporaryStatEntry;
struct BurnedInfo;
struct MobAction;
struct MobUserSelector;
struct MobSkillCast;
struct MobSkillPlan;
struct MobSkillEffectResult;
struct MobSkillTargets;
struct MobTeleportBounds;
struct PendingMobTeleport;
struct Escort;
struct EscortStart;
struct SeperateSoulSplit;
struct DamageLogEntry;
struct MobDeathEvent;

enum class MobStatFlag : uint8_t;

// MobStat::DecodeTemporary 0xD29020 takes a CFlag<96>
inline constexpr size_t kMobStatFlagBits = 96;

using MobStatFlags = stat::Flag<MobStatFlag, kMobStatFlagBits>;

// CMob::Init 0xAE3090 reads the appear type as an i8
enum class MobAppearType : int8_t {
  kNormal = -1,
  kRegen = -2,
  kRevived = -3,
  kTrembleRegen = -4,
  kDelay = -5,
  // CMob::Update 0xAEFB78 checks m_nSummonType before coloring the mob black
  kBlackMob = 56,
};

// CMobPool::OnMobLeaveField 0xAF5E10 dead types, s_sMobAction 0x19CAE40
enum class MobLeaveType : uint8_t {
  kRemove = 0,
  kDie = 1,
  kSelfDestruct = 2,
  kEscape = 3,
  kNoAnimation = 4,
  kDieAlternate = 5,
  kAfterAction = 6,
  kAbsorbed = 7,
};

// CMob::Init 0xAE3090 elite grade -1 skips the elite block
inline constexpr int32_t kNotElite = -1;
inline constexpr int32_t kNoMobAttackIndex = -1;

// CMob +0xC94, KMST ELITE_TYPE_*. CMob::Init reads it after the elite skills
enum class EliteType : int32_t {
  kNone = 0,
  kReinforce = 1,
  kSpecial = 2,
  kEvent = 3,
};

enum class MobDamageSource : uint8_t {
  kAttack,
  kSummonAttack,
  kFamiliarAttack,
  kInstantKill,
  kBehavior,
  // An encounter's DamageMob, such as a damage sink
  kEncounter,
  // A linkHP summon passed on what it was dealt
  kLinkHp,
  // removeAfter, or a CP 659 after-dead attack
  kExpired,
  // A tick of a MobStat Burned entry
  kBurn,
  // Another mob's body or attack, CP 645 / CP 648
  kMob,
};

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_MOB_FWD_H_
