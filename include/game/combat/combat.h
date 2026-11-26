#ifndef LONEMS_GAME_COMBAT_COMBAT_H_
#define LONEMS_GAME_COMBAT_COMBAT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string_view>

#include "game/constants/skill/bonus_attack_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"

namespace lonems::net {
class InPacket;
class OutPacket;
}  // namespace lonems::net

namespace lonems::wz {
class MobTemplate;
class SkillLevelData;
}  // namespace lonems::wz

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::stat {
enum class CharacterTemporaryStat : uint16_t;
class SecondaryStat;
class TemporaryStats;
struct BasicStat;
}  // namespace lonems::game::stat

namespace lonems::game::combat {

// The attack mask byte is hits | (mobs << 4), so each count fits 4 bits
inline constexpr size_t kMaxAttackTargets = 15;
inline constexpr size_t kMaxAttackHits = 15;
// TryDoingMagicAttack 0x14FAE10 case 4 takes at most min(y, 10) mists
inline constexpr size_t kMaxEruptedAreas = 10;
// TryDoingDropTargetAttack 0x1522C56 aims min(attackCount, 20) fragments
inline constexpr size_t kMaxSoulShearDrops = 20;

enum class AttackType : uint8_t {
  kMelee,
  kShoot,
  kMagic,
  // CP 108 from CUserLocal::UpdateAboutBodyAttack 0x151EBA0, relayed as LP 534
  kBody,
};

struct AttackPoint {
  int16_t x = 0;
  int16_t y = 0;
};

// One target of CUserLocal::TryDoingMeleeAttack and its shoot and magic peers
struct AttackTarget {
  uint32_t mob_id = 0;
  uint8_t hit_action = 0;
  uint8_t foreground_action = 0;
  // ATTACKINFO +161 bAlone, which PDamageForPvM takes per target
  uint8_t alone = 0;
  uint8_t force_action = 0;
  uint8_t frame_index = 0;
  int32_t template_id = 0;
  uint8_t calc_damage_stat_index = 0;
  bool doomed = false;
  // The mob's position in the attacker's view (CMob GetPos, then GetPosPrev)
  int16_t x = 0;
  int16_t y = 0;
  int16_t prev_x = 0;
  int16_t prev_y = 0;
  uint16_t delay = 0;
  // The lines sent for this mob: a Soul Shear's own count, else hit_count
  uint8_t line_count = 0;
  std::array<int32_t, kMaxAttackHits> damage{};
  uint32_t up_down_y_range = 0;
  uint32_t mob_crc = 0;
  // abCritical as the server's replay found it, since the packet has none
  std::array<bool, kMaxAttackHits> critical{};
  // The replay matched this target, so critical holds the client's flags
  bool replayed = false;
};

// How far AttackRequest::Decode got
enum class AttackDecodeResult : uint8_t {
  kDecoded,
  kMalformed,
};
[[nodiscard]] std::string_view AttackDecodeResultName(
    AttackDecodeResult result);

// A CP 105 / 106 / 107 / 108 attack request
struct AttackRequest {
  AttackType type = AttackType::kMelee;
  bool box_attack = false;
  // TryDoingBox2DAttack 0x1549670 writes the b2Body id and its point
  uint32_t box_body_id = 0;
  int16_t box_x = 0;
  int16_t box_y = 0;
  uint8_t field_key = 0;
  uint8_t target_count = 0;
  uint8_t hit_count = 0;
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  uint8_t add_attack_proc = 0;
  uint32_t skill_crc = 0;
  uint32_t keydown = 0;
  uint32_t grenade = 0;
  uint8_t zero_tag = 0;
  // The repeating clone's summon skill id (14111024), 0 on the user's own
  uint32_t by_summoned_id = 0;
  uint8_t option = 0;
  uint8_t option2 = 0;
  uint8_t jablin = 0;
  uint16_t action = 0;
  bool left = false;
  uint32_t weapon_crc = 0;
  uint8_t action_type = 0;
  uint8_t attack_speed = 0;
  // TryDoingMagicAttack's nReduceCount, sent in the attack speed high nibble
  uint8_t reduce_count = 0;
  uint32_t update_time = 0;
  // TryDoingBonusAttack 0x1513D20 writes LP 723's attack count after the time
  uint32_t bonus_attack_count = 0;
  // The GetAr01AreaPAD / MAD area id the client found, 0 when none
  uint32_t ar01_area_id = 0;
  // CP 109's u32 after its area id, CP 575's u32 after the time
  uint32_t unknown_after_time = 0;
  int32_t final_attack_skill_id = 0;
  uint8_t final_attack_skill_level = 0;
  // CP 106, or CP 105 for is_use_bullet_melee_attack 0x1486C30 skills
  uint16_t bullet_position = 0;
  uint16_t cash_bullet_position = 0;
  uint8_t shoot_range = 0;
  // The NoBulletConsume shoot's or the bullet melee's item, 0 when not sent
  int32_t no_consume_bullet_item_id = 0;
  std::array<AttackTarget, kMaxAttackTargets> targets{};
  // Screen center, super nova or 101000102 point, else the attacker's GetPos
  bool has_attack_point = false;
  int16_t point_x = 0;
  int16_t point_y = 0;
  bool has_user_position = false;
  int16_t user_x = 0;
  int16_t user_y = 0;
  // is_keydown_skill_rect_move_xy 0xC6B800 skills end with the rect move
  bool has_rect_move = false;
  int16_t rect_move_x = 0;
  int16_t rect_move_y = 0;
  // TryDoingMagicAttack 0x1503384: the dragon's GetPos while it exists
  std::optional<AttackPoint> dragon_origin;
  // TryDoingMagicAttack 0x150325A: Dark Shock's teleport start point
  std::optional<AttackPoint> teleport_start;
  // KMST TryDoingMagicAttack 0x192A823: Poison Mist's u8 forced, u16 x, u16 y
  bool has_mist_point = false;
  bool mist_forced = false;
  int16_t mist_x = 0;
  int16_t mist_y = 0;
  // KMST TryDoingMagicAttack 0x192A823: Myst Eruption's u8 n, n x u32 area id
  std::array<uint32_t, kMaxEruptedAreas> erupted_areas{};
  size_t erupted_area_count = 0;
  // TryDoingDropTargetAttack's FindDropInRect fragments, after the dragon
  bool has_soul_shear_drops = false;
  std::array<uint32_t, kMaxSoulShearDrops> soul_shear_drops{};
  size_t soul_shear_drop_count = 0;

  [[nodiscard]] std::span<const AttackTarget> target_list() const {
    return std::span(targets).first(target_count);
  }
  [[nodiscard]] std::span<const uint32_t> erupted_area_list() const {
    return std::span(erupted_areas).first(erupted_area_count);
  }
  [[nodiscard]] std::span<const uint32_t> soul_shear_drop_list() const {
    return std::span(soul_shear_drops).first(soul_shear_drop_count);
  }
  [[nodiscard]] int64_t TotalDamage(const AttackTarget& target) const;

  // CP 109 from CUserLocal::TryDoingAreaDot 0x15420C0, never relayed
  bool area_dot = false;
  // TryDoingAreaDot 0x15420C0: the LP 846 id of the area this tick is for
  uint32_t affected_area_id = 0;
  // CP 575 from CUserLocal::TryDoingForceAtomAttack_NonTarget 0x15178D0
  bool non_target_force_atom = false;
  // 0x15178D0 writes the atom's FORCE_ATOM_INFO create time (CForceAtom+196)
  uint32_t force_atom_create_time = 0;
  // TryDoingMagicAttack 0x150341D: the LP 619 key a 12100029 echoes
  std::optional<uint32_t> explosion_key;

  [[nodiscard]] AttackDecodeResult Decode(net::InPacket& packet,
                                          AttackType attack_type);
  // CP 109 adds the key after the time and the point after the targets
  [[nodiscard]] AttackDecodeResult DecodeAreaDot(net::InPacket& packet);
  // CP 575: the atom skill, create time and mob count, then a magic head
  [[nodiscard]] AttackDecodeResult DecodeNonTargetForceAtom(
      net::InPacket& packet);
};

// CP 617 from CUserLocal::DoActiveSkill_FlameOrb 0x153A1A0
struct FlameOrbRequest {
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  // 0 left, 1 right, 2 up, 3 down: the held arrow key, else the facing
  uint16_t direction = 0;

  // False on a short packet, trailing bytes or a direction past 3
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// The shoot or bullet melee slot's item, else the item sent if held
[[nodiscard]] int32_t GetBulletItemId(const character::CharacterData& character,
                                      const AttackRequest& request);
// The LP 532 bullet: none where TryDoingShootAttack 0x14F69DA draws no item
[[nodiscard]] int32_t GetRemoteShootBulletItemId(
    const character::CharacterData& character,
    const stat::TemporaryStats& temporary, const AttackRequest& request);

// is_correct_bullet_item 0xD026F0: the bullet fits the worn weapon
[[nodiscard]] bool IsCorrectBulletItem(int32_t weapon_item_id,
                                       int32_t bullet_item_id);

// The bullets one shoot takes from the Consume slot it names
struct BulletConsume {
  int16_t position = 0;
  int32_t item_id = 0;
  int32_t count = 0;
};
enum class BulletError : uint8_t {
  kNoBullet,
  kWrongBullet,
  kNotEnough,
};
[[nodiscard]] std::string_view BulletErrorName(BulletError error);
// is_magnum_required 0xCDA6B0: the shot takes a bullet, on every race
[[nodiscard]] bool IsMagnumRequired(const character::CharacterData& character,
                                    const stat::TemporaryStats& temporary,
                                    int32_t skill_id);
// GetProperBulletPosition 0x1495FC0 on the named slot, nullopt spends none
[[nodiscard]] std::expected<std::optional<BulletConsume>, BulletError>
PlanBulletConsume(const character::CharacterData& character,
                  const stat::TemporaryStats& temporary,
                  const AttackRequest& request,
                  const wz::SkillLevelData& skill);

// LP 411 type, the Effect.wz CharacterEff.img/forceAtom child it draws
enum class ForceAtomType : int32_t {
  // forceAtom/0, the fury orb CField::CreateForceAtom flies at the local user
  kDemonFury = 0,
  // forceAtom/1, Phantom's cards at one mob
  kCarte = 1,
  // forceAtom/2, the Tempest Blades a CP 406 sends at its listed mobs
  kFlyingSword = 2,
  // forceAtom/3, a target list type (Megiddo Flame)
  kMegiddoFlame = 3,
  // forceAtom/3 DAShieldChasing, the Nether Shield launch at listed mobs
  kNetherShield = 3,
  // forceAtom/3, the Soul Seeker orbs at listed mobs
  kSoulSeeker = 3,
  // forceAtom/3 atom inc 4 / 5, the Fox Spirits at the CP 229 mobs
  kFoxSpirit = 3,
  // forceAtom/4, a mob-start atom at one mob: the Nether Shield bounce
  kNetherShieldBounce = 4,
  // forceAtom/4, a Soul Seeker orb recreated at the mob it hit
  kSoulSeekerRecreation = 4,
  // forceAtom/4, a fox recreated at the mob it hit
  kFoxSpiritRecreation = 4,
  // forceAtom/5 aegisSystem, one target that brakes while turning
  kXenonAegis = 5,
  // forceAtom/6 aegisSystem, the Pinpoint Salvo list type
  kXenonRocket = 6,
  // forceAtom/7 triflingWhim, an atom that ends with its target
  kTriflingWhim = 7,
  // forceAtom/8, randomSpray stormBringer
  kStormBringer = 8,
  // forceAtom/9, mob-start-local with a rect tail, no v162 user known
  kUnknown9 = 9,
  // forceAtom/10, randomSpray quiverCartridge
  kQuiverCartridge = 10,
  // forceAtom/11, the mark stars CField::CreateForceAtom starts at a rect
  kMark = 11,
  // forceAtom/12 mesoExplosion, which 0x78B6C0 starts at the caster's rect
  kMesoExplosion = 12,
  // forceAtom/13, a hidden-start list type, no v162 user known
  kUnknown13 = 13,
  // forceAtom/14, mob-start-local with no tail, no v162 user known
  kUnknown14 = 14,
  // forceAtom/15, the Night Walker bats from the caster at one mob
  kNightWalkerBat = 15,
  // forceAtom/16, a Night Walker bat starting at the u32 x, y tail
  kNightWalkerFromMob = 16,
  // forceAtom/17 flameOrb, the CForceAtom_NonTargetAttack orbs (CP 575)
  kFlameOrb = 17,
  // forceAtom/18, one target with an x, y arrive tail, no v162 user known
  kUnknown18 = 18,
  // forceAtom/19, the Homing Beacon 35101002 rockets
  kHomingBeacon = 19,
  // forceAtom/20, the Advanced Homing Beacon 35110017 rockets
  kAdvancedHomingBeacon = 20,
};

// FORCE_ATOM_INFO, the 10 u32 CField::OnCreateForceAtom 0x7B46DD reads
struct ForceAtomInfo {
  uint32_t key = 0;
  int32_t inc = 0;
  int32_t first_impact = 0;
  int32_t second_impact = 0;
  int32_t angle = 0;
  int32_t start_delay = 0;
  int32_t start_x = 0;
  int32_t start_y = 0;
  // CForceAtom+196, which CForceAtomMan::Update 0x8AF140 compares
  uint32_t create_time = 0;
  // CForceAtom+228, the hits CForceAtom_NonTargetAttack::Update allows
  int32_t max_hit_count = 0;

  void Encode(net::OutPacket& packet) const;
};

// The type 11 tail of LP 411, where CField::CreateForceAtom 0x78B6C0 starts
struct ForceAtomRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
};

// The force atom attacks whose LP 411 only the server sends
[[nodiscard]] bool IsServerForceAtomSkill(int32_t skill_id);
// is_newflying_able_skill 0xC6B390: melee and shoot skills usable flying
[[nodiscard]] bool IsNewFlyingAttackSkill(int32_t skill_id, AttackType type);
// The item id at equip position -11, 0 with no weapon
[[nodiscard]] int32_t WornWeaponItemId(
    const character::CharacterData& character);

// CUserLocal::CheckApplyExJablin 0x149BD50 after LP 622 armed it
[[nodiscard]] bool CheckApplyExJablin(const character::CharacterData& character,
                                      int32_t skill_id);

// The force atoms LP 411 gave the client, each good for one attack
class ForceAtomPermits {
 public:
  // The oldest permit makes room when all are held
  void Issue(int32_t skill_id, uint32_t target,
             std::chrono::steady_clock::time_point expire);
  // Takes a live permit of the skill, one for a listed target first
  [[nodiscard]] bool Take(int32_t skill_id,
                          std::span<const AttackTarget> targets,
                          std::chrono::steady_clock::time_point now);
  void Clear() { count_ = 0; }

 private:
  struct Permit {
    int32_t skill_id = 0;
    uint32_t target = 0;
    std::chrono::steady_clock::time_point expire;
  };
  std::array<Permit, constants::kMaxForceAtomPermits> permits_{};
  size_t count_ = 0;
};

// One CP 293 entry, CForceAtomMan::Update 0x8AF140
struct ForceAtomCollision {
  uint32_t key = 0;
  // Update returned -key: the atom timed out before it arrived
  bool expired = false;
  uint32_t target = 0;
  uint32_t create_time = 0;
  // 0x8AF8B2: a 31221014 batch adds the mob nearest the atom, else target
  uint32_t next_target = 0;
  // 0x8AFBCE: a live 14000029 entry adds the atom's point after next_target
  int32_t point_x = 0;
  int32_t point_y = 0;
};

// Server-sent atoms whose CP 293 arrival grants a reward, one use per key
class ForceAtomRewards {
 public:
  struct Reward {
    uint32_t key = 0;
    int32_t skill_id = 0;
    int32_t value = 0;
    std::chrono::steady_clock::time_point expire;
  };
  // The oldest reward makes room when all are held
  void Issue(const Reward& reward);
  // Removes the key's reward, nullopt when unknown, taken or expired
  [[nodiscard]] std::optional<Reward> Take(
      uint32_t key, std::chrono::steady_clock::time_point now);
  void Clear() { count_ = 0; }

 private:
  std::array<Reward, constants::kMaxForceAtomRewards> rewards_{};
  size_t count_ = 0;
};

// The CForceAtom_NonTargetAttack atoms LP 411 type 17 gave the client
class NonTargetForceAtomPermits {
 public:
  struct Permit {
    uint32_t key = 0;
    // The atom skill each CP 575 of the atom names
    int32_t skill_id = 0;
    uint32_t create_time = 0;
    // FORCE_ATOM_INFO max_hit_count, less the hits taken
    int32_t hits_left = 0;
    // The distinct mobs the atom may hit, and the hits on each
    int32_t max_mobs = 0;
    int32_t max_hits_per_mob = 0;
    // Each hit mob stays this close to the owner
    int32_t reach = 0;
    std::chrono::steady_clock::time_point expire;
  };
  // The oldest permit makes room when all are held
  void Issue(const Permit& permit);
  // The live permits of the atom skill
  [[nodiscard]] size_t CountLive(int32_t skill_id,
                                 std::chrono::steady_clock::time_point now);
  // One CP 575 tick: every listed mob counts one hit. The reach, else why not
  [[nodiscard]] std::expected<int32_t, std::string_view> TakeHit(
      int32_t skill_id, uint32_t create_time,
      std::span<const AttackTarget> targets,
      std::chrono::steady_clock::time_point now);
  // CP 293 ended the atom of this key
  void Drop(uint32_t key);
  void Clear() { count_ = 0; }

 private:
  struct HitMob {
    uint32_t mob_id = 0;
    int32_t hits = 0;
  };
  struct Held {
    Permit permit;
    std::array<HitMob, constants::kMaxNonTargetForceAtomHitMobs> mobs{};
    size_t mob_count = 0;
  };
  void DropExpired(std::chrono::steady_clock::time_point now);

  std::array<Held, constants::kMaxNonTargetForceAtoms> permits_{};
  size_t count_ = 0;
};

// The non-target atom a kFlameOrbRequest hook asks the server to throw
struct NonTargetForceAtomPlan {
  int32_t skill_id = 0;
  // The art and hits. The key, create time and start are the server's
  ForceAtomInfo atom;
  int32_t arrive_distance = 0;
  int32_t max_mobs = 0;
  int32_t max_hits_per_mob = 0;
  int32_t reach = 0;
  // The atoms of the skill the user may have in flight at once
  size_t max_live = 0;
};

// TryDoingMagicAttack 0x150341D sends it for the key when the mob is gone
inline constexpr uint32_t kExplosionGoneMobKey = 0xFFFFFFFF;

// SetEmberExplosionAttack 0x14A3D10's queue: the armed mob, then its LP 619 key
class ExplosionTickets {
 public:
  // Replaces the skill's ticket of the mob. The oldest armed one makes room
  void Arm(int32_t skill_id, uint32_t mob_id,
           std::chrono::steady_clock::time_point not_before,
           std::chrono::steady_clock::time_point expire,
           std::chrono::steady_clock::time_point now);
  // A fresh key for the mob's armed ticket once not_before passed
  [[nodiscard]] std::optional<uint32_t> Issue(
      int32_t skill_id, uint32_t mob_id, AttackPoint point,
      std::chrono::steady_clock::time_point now,
      std::chrono::steady_clock::time_point expire);
  // Removes the key's issued ticket. Its LP 619 point, nullopt when unknown
  [[nodiscard]] std::optional<AttackPoint> Take(
      int32_t skill_id, uint32_t key,
      std::chrono::steady_clock::time_point now);
  // The oldest issued ticket of the skill, one of the targets' mobs first
  [[nodiscard]] std::optional<AttackPoint> TakeOldest(
      int32_t skill_id, std::span<const AttackTarget> targets,
      std::chrono::steady_clock::time_point now);
  // The oldest issued ticket of the skill whose mob is_gone names, removed
  template <typename IsGone>
  [[nodiscard]] std::optional<AttackPoint> TakeGone(
      const int32_t skill_id, const IsGone& is_gone,
      const std::chrono::steady_clock::time_point now) {
    DropExpired(now);
    for (size_t index = 0; index < count_; ++index) {
      const Ticket& ticket = tickets_[index];
      if (ticket.key != 0 && ticket.skill_id == skill_id &&
          is_gone(ticket.mob_id)) {
        return Remove(index);
      }
    }
    return std::nullopt;
  }
  void Clear() { count_ = 0; }

 private:
  struct Ticket {
    int32_t skill_id = 0;
    uint32_t mob_id = 0;
    // 0 while only armed
    uint32_t key = 0;
    AttackPoint point;
    std::chrono::steady_clock::time_point not_before;
    std::chrono::steady_clock::time_point expire;
  };
  void DropExpired(std::chrono::steady_clock::time_point now);
  AttackPoint Remove(size_t index);

  std::array<Ticket, constants::kMaxExplosionTickets> tickets_{};
  size_t count_ = 0;
  uint32_t next_key_ = 0;
};

// The mob index CUserLocal::SetDamaged 0x150A9F0 sends for a hit by no mob
inline constexpr int8_t kHitByObstacle = -2;
inline constexpr int8_t kHitByObstacleSelf = -3;
// CMapLoadable::GetCollideObstacleRect 0xA458F0 -> CP 111 u16 level | disease
inline constexpr int kObstacleDiseaseShift = 8;
inline constexpr uint16_t kObstacleLevelMask = 0xFF;
// GetCollideObstacleRect 0xA458F0 rolls the obstacle damage within 10%
inline constexpr int32_t kObstacleDamageSpreadPercent = 10;
// CUserRemote::OnHit 0x1578FA0 reads three u32 more for this index
inline constexpr int8_t kHitBySkillObject = -8;
// CUserLocal::Update 0x1526600 reports the damage it deals itself with it
inline constexpr int8_t kHitByClientTick = -4;
// CUserLocal::SetTrueDamagedByObtacleAtom 0x14D50F0 (UpdateObtacleAtom)
inline constexpr int8_t kHitByObstacleAtom = -5;
// CUserLocal::SetDamagedByHekatonFieldSkill 0x14D52D0
inline constexpr int8_t kHitByHekatonFieldSkill = -7;
inline constexpr int8_t kHitByOnekill = -6;

enum class ClientTickSource : uint8_t {
  kPoison = 1,
  kMobAffectedArea = 2,
  kUnknownTick3 = 3,
  kDarkTornado = 4,
  kMobSkill211Area = 5,
  kMobAffectedAreaSkill221Or222 = 6,
};

// SetDamaged 0x150A9F0 CP 111 byte after the guard: 1 + v364 when v361
enum class PageGuard : uint8_t {
  kNone = 0,
  kAttack = 1,
  kTouch = 2,
};

// A CP 111 hit (CUserLocal::SetDamaged 0x150A9F0)
struct HitRequest {
  uint32_t rand = 0;
  uint32_t update_time = 0;
  int8_t attack_index = 0;
  uint8_t element = 0;
  int32_t damage = 0;
  uint8_t calc_damage_stat_index = 0;
  int32_t template_id = 0;
  uint32_t mob_id = 0;
  bool left = false;
  int32_t power_guard_skill_id = 0;
  int32_t reflect_damage = 0;
  uint8_t guard = 0;
  PageGuard page_guard = PageGuard::kNone;
  uint8_t reflect_hit_action = 0;
  int16_t reflect_x = 0;
  int16_t reflect_y = 0;
  // Bit 0 the stance roll, bit 1 the jaguar stance
  uint8_t stance = 0;
  // CheckMissByAddEvasionSkill's skill, which a miss shows remotely
  int32_t evasion_skill_id = 0;
  uint16_t obstacle = 0;
  // Index -5 the obstacle atom's u32, index -7 the Hekaton skill and type
  uint32_t field_object_id = 0;
  uint16_t hekaton_type = 0;
  // Index -4: nPoison >> 16, the source's second value and the source
  uint8_t tick_poison_high = 0;
  uint16_t tick_value = 0;
  uint8_t tick_source = 0;
  // Index -8 (CUserLocal::SetDamagedByMobSkill 0x14D5870)
  int32_t mob_skill_id = 0;
  int32_t mob_skill_level = 0;
  uint32_t mob_skill_param = 0;

  [[nodiscard]] bool by_mob() const { return attack_index >= -1; }
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// A CP 231 keydown start (CUserLocal::DoActiveSkill_Prepare 0x153C6E0)
struct SkillPrepareRequest {
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  uint16_t action = 0;
  bool left = false;
  uint8_t attack_speed = 0;
  bool has_rect_move = false;
  int16_t rect_move_x = 0;
  int16_t rect_move_y = 0;
  uint32_t unknown_53496 = 0;
  bool has_position = false;
  int16_t x = 0;
  int16_t y = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 110 (CUserLocal::TryDoingSmoothingMovingShootAttackPrepare 0x14C7A10)
struct MovingShootAttackPrepareRequest {
  int32_t skill_id = 0;
  uint16_t action = 0;
  bool left = false;
  uint8_t attack_speed = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};
// is_wildhunter_riding_shot_skill 0xAA8540
[[nodiscard]] bool IsWildhunterRidingShotSkill(int32_t skill_id);

// What CUser::OnEffect 0x14659E0 reads for a CP 143 skill after the header,
// which is also what that skill's sender appends
enum class SkillEffectLayout : uint8_t {
  // Case 1 SkillUse, nothing more
  kSkillUse,
  // Case 1 with no skill level
  kRadiantDriverRush,
  // Case 1, u32 start y, u32 x, u32 y
  kRopeConnect,
  // Case 1, the origin and destination points
  kBlink,
  // Case 1, the repeat point
  kSuperNova,
  // Case 9 SkillSpecial, u8 level, u8, the origin and destination points
  kDarkShock,
  // Case 1 reads a field no CP 143 carries
  kUnsupported,
};
[[nodiscard]] SkillEffectLayout GetSkillEffectLayout(int32_t skill_id);
// CUserLocal::TryDoingWings 0x14AB180 refuses on a foothold or a ladder
[[nodiscard]] bool IsWingsSkill(int32_t skill_id);
// The skill whose level the sender of a CP 143 effect reads
[[nodiscard]] int32_t GetSkillEffectSource(int32_t skill_id);

// CUserLocal::SendBlinkLgihtEffectRequest 0x1532A10 appends the most u32
inline constexpr size_t kMaxSkillEffectPoints = 4;

// CUserLocal::SendSkillEffectRequest 0x1532960 and the other CP 143 senders
struct SkillEffectRequest {
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  // SendSkillEffectRequest's third argument, 0 or 1, read by no remote
  uint8_t unknown_effect_byte = 0;
  SkillEffectLayout layout = SkillEffectLayout::kSkillUse;
  std::array<int32_t, kMaxSkillEffectPoints> points{};
  size_t point_count = 0;

  [[nodiscard]] std::span<const int32_t> point_list() const {
    return std::span(points).first(point_count);
  }
  // False for a short packet or bytes past the skill's layout
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// The client state the damage replay found an attack was computed in
enum class ReplayVariantKind : uint8_t {
  // The server's own inputs, or no replay
  kBase,
  // The first tag sets still waiting for their CP 255 were applied
  kAppliedValues,
  // The sets the last CP 255s acknowledged were not applied yet
  kStepBack,
  // Only the first tag LP 45 / 46 and sets waiting for a CP 255 were applied
  kTemporaryAcknowledged,
  // The GuidedBullet mark was still on the mob it marked before
  kGuidedBulletBefore,
  kTemporaryStepBack,
  kMobStatusStepBack,
  // The ar01 area the client had: one in flight, or the attacker at its edge
  kAr01Area,
};

// What one attack did to one live target
struct AttackTargetResult {
  uint32_t mob_id = 0;
  int32_t template_id = 0;
  int64_t damage = 0;
  bool killed = false;
  // A line the replay found critical
  bool critical = false;
  // critical came from an exact replay, else it is unknown and false
  bool replayed = false;
  // The server's position of the mob when the attack reached it
  int16_t x = 0;
  int16_t y = 0;
};
// The targets an accepted attack damaged, late hits left out
struct AttackResult {
  std::array<AttackTargetResult, kMaxAttackTargets> targets{};
  size_t target_count = 0;
  // Whether the replay matched every target it compared at one position,
  // and then the variant it kept (1 + its index, 0 for the base) and the
  // check_on_match variants whose lines differed, a bit each
  bool replay_matched = false;
  size_t variant = 0;
  ReplayVariantKind variant_kind = ReplayVariantKind::kBase;
  int32_t variant_tag = 0;
  uint32_t variant_ruled_out = 0;

  [[nodiscard]] std::span<const AttackTargetResult> target_list() const {
    return std::span(targets).first(target_count);
  }
};

// A keydown skill held from CP 231 until CP 230 / 927 or the timeout
struct KeydownHold {
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  std::chrono::steady_clock::time_point started;
  std::chrono::steady_clock::time_point last_request;
  int32_t attacks = 0;
  // CP 927 or 230 arrived. One end attack may still follow, in either order
  std::optional<std::chrono::steady_clock::time_point> released;
  // GetKeydownAttackInterval at the start of the hold
  std::chrono::milliseconds interval{0};
  std::chrono::steady_clock::time_point steering_updated;
  std::chrono::steady_clock::duration steering_budget =
      constants::kKeydownSteeringBurst;
};
// get_interval_storm_arrow_skill 0xCE0CC0, 0 for a skill it does not list
[[nodiscard]] std::chrono::milliseconds GetKeydownAttackInterval(
    int32_t skill_id, const wz::SkillLevelData& level);
// The attack packets a hold this old may have sent, the first one included
[[nodiscard]] int32_t MaxKeydownAttacks(
    const KeydownHold& hold, std::chrono::steady_clock::time_point now);
// The full gauge's own attack id, for a hold of at least the max gauge time
[[nodiscard]] bool IsFullGaugeRelease(
    const KeydownHold& hold, const AttackRequest& request,
    std::chrono::steady_clock::time_point now);

// CUserLocal::TryRegisterSerialAttack 0x1488140: the one follow-up CP 105
struct SerialAttack {
  int32_t skill_id = 0;
  uint32_t mob_id = 0;
  std::chrono::steady_clock::time_point earliest;
  std::chrono::steady_clock::time_point expires;
};

// LP 723 (CUserLocal::OnUserBonusAttackRequest 0x1532350): its one attack
struct BonusAttackTicket {
  int32_t skill_id = 0;
  std::array<uint32_t, constants::kMaxBonusAttackMobs> mob_ids{};
  size_t mob_count = 0;
  int32_t attack_count = 0;
  std::chrono::steady_clock::time_point expires;

  [[nodiscard]] std::span<const uint32_t> mob_list() const {
    return std::span(mob_ids).first(mob_count);
  }
};
// The skills TryDoingBonusAttack 0x1513D20 sends, only after an LP 723
[[nodiscard]] bool IsBonusAttackSkill(int32_t skill_id);
// OnUserBonusAttackRequest 0x1532350: the level the bonus attack runs at
[[nodiscard]] int32_t GetBonusAttackSkillLevel(
    const character::CharacterData& character, int32_t skill_id);

// CUserLocal::REPEAT_SKILL: a cast TryDoingRepeatSkill 0x15565A0 repeats
struct RepeatSkill {
  int32_t skill_id = 0;
  // The temporary stat it repeats while held, none for a super nova
  std::optional<stat::CharacterTemporaryStat> stat;
  std::chrono::steady_clock::time_point started;
  std::chrono::steady_clock::time_point end;
  std::chrono::milliseconds sub_time{0};
  int32_t attacks = 0;
  // CP 143 showed its effect to the field
  bool effect_relayed = false;
  // A super nova's +48172 / +48176 hit point, from its first attack in reach
  bool has_point = false;
  int16_t point_x = 0;
  int16_t point_y = 0;
};
// CP 474 state, which CUser::OnRepeatSkillControl 0x14635A0 reads back
enum class RepeatSkillState : uint8_t {
  // DoActiveSkill_RepeatSkill 0x1547CB0 after its CP 229
  kStart = 0,
  // TryDoingRepeatSkill 0x15565A0 once 1000 ms after the cast
  kLoop = 1,
  // TryDoingRepeatSkill at the cast plus tTime seconds
  kEnd = 2,
};

// CP 474 from DoActiveSkill_RepeatSkill 0x1547CB0 and TryDoingRepeatSkill
struct RepeatSkillStateRequest {
  int32_t skill_id = 0;
  uint8_t level = 0;
  uint8_t state = 0;

  // False on a short packet or bytes after the state
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// The super nova repeat a cast opens (CP 229 or CP 143, no attack counted
// yet) or its first accepted attack opens (that attack counted)
[[nodiscard]] RepeatSkill MakeRepeatSkill(
    int32_t skill_id, const wz::SkillLevelData& level,
    std::chrono::steady_clock::time_point now, bool at_cast);
// The repeat a temporary stat drives from its start until it ends
[[nodiscard]] RepeatSkill MakeTemporaryStatRepeat(
    int32_t skill_id, stat::CharacterTemporaryStat stat,
    const wz::SkillLevelData& level,
    std::chrono::steady_clock::time_point started);
// The attacks a repeat this old may have sent, the first one included
[[nodiscard]] int32_t MaxRepeatAttacks(
    const RepeatSkill& repeat, std::chrono::steady_clock::time_point now);
// TryDoingRepeatSkill 0x15565A0: the stat a held skill repeats under, when
// temporary holds it for that skill
[[nodiscard]] std::optional<stat::CharacterTemporaryStat> GetRepeatSkillStat(
    int32_t skill_id, const stat::TemporaryStats& temporary);
// Whether TryDoingRepeatSkill repeats skill_id while a temporary stat holds
[[nodiscard]] bool IsTemporaryStatRepeatSkill(int32_t skill_id);

// is_super_nova_skill 0xC6CB90
[[nodiscard]] bool IsSuperNovaSkill(int32_t skill_id);
// DoActiveSkill_RepeatSkill 0x1547CB0 casts these with CP 229 and repeats them
[[nodiscard]] bool IsRepeatCastSkill(int32_t skill_id);
// is_zero_skill 0xC6D5E0
[[nodiscard]] bool IsZeroSkill(int32_t skill_id);
// is_rush_bomb_skill 0xC6B140
[[nodiscard]] bool IsRushBombSkill(int32_t skill_id);
// A rush bomb a passive proc throws, with no cost in Skill.wz to pay
[[nodiscard]] bool IsProcRushBombSkill(int32_t skill_id);
// is_reflect_bomb_skill 0xC6B1D0: a rush bomb whose mob hits are counted
[[nodiscard]] bool IsReflectBombSkill(int32_t skill_id);
// is_keydown_skill_rect_move_xy 0xC6B800: prepare and remote attack carry it
[[nodiscard]] bool IsKeydownRectMoveSkill(int32_t skill_id);
// is_screen_center_attack_skill 0xC6CBB0: the sender writes the screen center
[[nodiscard]] bool IsScreenCenterAttackSkill(int32_t skill_id);
// CUserRemote::OnAttack 0x1577640 reads the attack point as two u32
[[nodiscard]] bool IsRemoteAttackPointSkill(int32_t skill_id);
// CUserRemote::OnAttack 0x1577640 reads a line count per target for these
[[nodiscard]] bool IsSoulShearSkill(int32_t skill_id);
// is_shoot_skill_not_consuming_bullet 0xCDA5F0 as the senders call it (a2 0)
[[nodiscard]] bool IsShootSkillNotConsumingBullet(int32_t skill_id);
// The only touch attack skills the client's body attack senders start
[[nodiscard]] bool IsBodyAttackSkill(int32_t skill_id);
[[nodiscard]] bool CanBodyAttack(int32_t skill_id,
                                 const stat::TemporaryStats& temporary,
                                 bool has_summoned);
// is_larkness_mix_skill 0xC6DFF0
[[nodiscard]] bool IsLarknessMixSkill(int32_t skill_id);
// is_larkness_light_skill 0xC6DF10
[[nodiscard]] bool IsLarknessLightSkill(int32_t skill_id);
// is_larkness_dark_skill 0xC6DF80
[[nodiscard]] bool IsLarknessDarkSkill(int32_t skill_id);
// is_equilibrium_skill 0xC6E050
[[nodiscard]] bool IsEquilibriumSkill(int32_t skill_id);
// is_larkness_multiple 0xC74510: a Luminous skill the mode doubles the lines of
[[nodiscard]] bool IsLarknessMultiple(int32_t skill_id, int32_t job,
                                      const stat::TemporaryStats& temporary);

// The stats the damage bound reads, gathered from the character
struct AttackerStat {
  int32_t level = 1;
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  // The stat points a Demon Avenger's max HP adds, 0 for every other job
  int64_t max_hp_stat = 0;
  int32_t pad = 0;
  int32_t mad = 0;
  int32_t damage_r = 0;
};
// BasicStat and SecondaryStat when built, else CharacterStat and the equips
[[nodiscard]] AttackerStat MakeAttackerStat(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary,
    const stat::TemporaryStats& temporary);

// Upper bound of one damage line until CalcDamage::GetMaxDamage is ported
[[nodiscard]] int64_t GetProvisionalMaxDamage(const AttackerStat& attacker,
                                              const wz::SkillLevelData& skill);

// How far from the attacker a target may stand, the skill's lt / rb included
struct AttackReach {
  int32_t x = 0;
  int32_t y = 0;
};
[[nodiscard]] AttackReach GetAttackReach(const wz::SkillLevelData& skill);
// How far a chain skill's next target may stand from an earlier one
[[nodiscard]] std::optional<AttackReach> GetChainHopReach(
    int32_t skill_id, const wz::SkillLevelData& skill);
// TryDoingShootAttack 0x14F1E30 turns these blades' rects to any angle
[[nodiscard]] bool IsAngledBladeSkill(int32_t skill_id);

// get_stance_skill_id 0xC715B0: the skill a remote hit's stance shows
[[nodiscard]] int32_t GetStanceSkillId(int32_t job, int32_t stance_reason);

// Upper bound of what a mob attack (index -1 is the body) does to a user
[[nodiscard]] int64_t GetMaxMobDamage(const wz::MobTemplate& mob,
                                      int8_t attack_index);

// One CharacterData mMicroBuffEndTime entry
struct MicroBuffEndTime {
  int32_t skill_id = 0;
  int64_t end_time = 0;
};

// One log line per interval for a user's replay warnings, the rest counted
struct ReplayLogLimit {
  std::chrono::steady_clock::time_point last;
  uint32_t suppressed = 0;
};
// False within the interval, else true with the lines skipped since
bool TakeReplayLog(ReplayLogLimit& limit,
                   std::chrono::steady_clock::time_point now,
                   uint32_t& suppressed);

// What the server did to an attack it did not take as sent
enum class CombatNotice : uint8_t {
  kRefused,
  kSkipped,
  kNotReplayed,
  kClamped,
};
inline constexpr size_t kCombatNoticeKinds = 4;

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_COMBAT_H_
