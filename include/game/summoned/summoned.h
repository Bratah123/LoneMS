#ifndef LONEMS_GAME_SUMMONED_SUMMONED_H_
#define LONEMS_GAME_SUMMONED_SUMMONED_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/skill/summoned_constants.h"
#include "game/field/object_slots.h"
#include "net/packet.h"

namespace lonems::wz {
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::character {
struct AvatarLook;
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::summoned {

using SummonedClock = std::chrono::steady_clock;

// CSummoned::Init 0xD5FE80 nMoveAbility, KMST SUMMON_MOVEABILITY_*
enum class MoveAbility : uint8_t {
  kStop = 0,
  kWalk = 1,
  kWalkRandom = 2,
  kFly = 3,
  kFlyRandom = 4,
  kSmart = 5,
  kFixVMove = 6,
  kWalkSmart = 7,
  kWalkClone = 8,
  kFlyClone = 9,
  kWalkHang = 10,
  kJaguar = 11,
  kFlyJaguar = 12,
};

// CSummoned::Init 0xD5FE80 nAssistType, KMST ASSIST_*
enum class AssistType : uint8_t {
  kNone = 0,
  kAttack = 1,
  kHeal = 2,
  kAttackEx = 3,
  kAttackEx2 = 4,
  kSummon = 5,
  kAttackManual = 6,
  kAttackCounter = 7,
  kCreateArea = 8,
  kAttackBodyguard = 9,
  kAttackJaguar = 10,
  // CSummoned::Update 0xD63A60 case 11: CSummoned_TryDoingMobPull's CP 505
  kUnknownMobPull = 11,
};

// CSummoned::Init(CInPacket) 0xD61960 nEnterType, KMST ENTER_TYPE_*
enum class SummonedEnterType : uint8_t {
  kDefault = 0,
  kCreateSummoned = 1,
  kReregisterSummoned = 2,
};

// CSummoned::OnRemoved 0xD61C20 nLeaveType, KMST LEAVE_TYPE_*
enum class SummonedLeaveType : uint8_t {
  kUpdate = 0,
  kSummonedDead = 1,
  kMystery = 2,
  kDefault = 3,
  kLeaveField = 4,
  kSelfDestruct = 5,
  kGabiota = 6,
  kEnterForbidenMap = 7,
  kEnterEventField = 8,
  kUserDead = 9,
  kOnRemove = 10,
  kLeaveWithAction6 = 16,
  // OnRemoved 0xD61C20 sets action -1: the summon vanishes with no action
  kNoAct = 17,
};

// What CSummoned::ChangeType 0xD63520 switches between
struct SummonedType {
  MoveAbility move_ability = MoveAbility::kStop;
  AssistType assist_type = AssistType::kNone;

  friend bool operator==(const SummonedType&, const SummonedType&) = default;
};

// A Skill.wz summon attack info, or the widest of a summon's attack infos
struct SummonedAttackInfo {
  int32_t mob_count = 0;
  // attackCount, 1 when an info lacks it (LoadAttackInfo 0xD65110), 0 when
  // the summon has no attack info
  int32_t attack_count = 0;
  bool has_range = false;
  int32_t lt_x = 0;
  int32_t lt_y = 0;
  int32_t rb_x = 0;
  int32_t rb_y = 0;
};

// True for every Skill.wz skill with a summon node
[[nodiscard]] bool IsSummonedSkill(int32_t skill_id);
// A summon skill whose CP 229 DoActiveSkill_Summon 0x153DEC0 sends
[[nodiscard]] bool IsCastSummonedSkill(int32_t skill_id);
// nullptr when the skill has no summon node
[[nodiscard]] const SummonedAttackInfo* GetSummonedAttackInfo(int32_t skill_id);
// LoadAttackInfo 0xD65110 of action 7 + N: skillN/info, nullptr for none
[[nodiscard]] const SummonedAttackInfo* GetSummonedActionAttackInfo(
    int32_t skill_id, uint8_t action);
// The skills the summon packets have a traced layout for
[[nodiscard]] bool IsSupportedSummonedSkill(int32_t skill_id);
// is_wildhunter_summon_jaguar 0x583730: 33001007 to 33001015
[[nodiscard]] bool IsWildHunterSummonJaguar(int32_t skill_id);
// CSummoned::SetDamaged 0xD50560 adds the mob object id only for these
[[nodiscard]] bool IsSummonedHitWithMobId(int32_t skill_id);
// CSummoned::TryDoingAttack 0xD586BF waits for LP 756 after each attack
[[nodiscard]] bool IsSummonedAttackDoneSkill(int32_t skill_id);
// get_summon_idx_from_skill_id 0xC69540: decoys CSummoned::Init gives x HP
[[nodiscard]] bool IsHpDecoySkill(int32_t skill_id);
// AttackToTargetMob 0xD58C50 senders the replay ports, one mob (0xD595B8)
[[nodiscard]] bool IsTargetMobAttackSummonedSkill(int32_t skill_id);
// The summons CSummoned::Init draws as the owner's avatar
[[nodiscard]] bool IsAvatarLookSummonedSkill(int32_t skill_id);
// CSkillInfo::GetAdvancedSummonTimeByHyper 0xCE1480, seconds the hyper adds
[[nodiscard]] int32_t GetAdvancedSummonTimeByHyper(
    const character::CharacterData& character, int32_t skill_id);
// CSummoned::Init 0xD61236: time, plus Robot Mastery y% for Mechanic, the hyper
[[nodiscard]] std::chrono::milliseconds GetSummonedDuration(
    const character::CharacterData& character, const wz::SkillEntry& skill,
    uint8_t skill_level);
// The type a new summon starts with: LONEMS_SUMMONED_TYPE, else the summon node
[[nodiscard]] SummonedType GetDefaultSummonedType(const wz::SkillEntry& skill);
// Builds the Skill.wz table, so the first packet does not
void LoadSummonedSkills();

// is_user_clone_summoned_skill 0x8D7DC0: Dark Servant and Shadow Illusion
[[nodiscard]] bool IsUserCloneSummonedSkill(int32_t skill_id);
// get_user_clone_summoned_delay_time 0xD439A0, in client update time ms
[[nodiscard]] uint32_t GetUserCloneSummonedDelayTime(int32_t skill_id);

// One SKILL_HISTORY CSummoned::PrepareSkillClone 0xD63810 records
struct CloneSkillRecord {
  int32_t skill_id = 0;
  // The update time of the user's attack packet
  uint32_t update_time = 0;
  int16_t x = 0;
  int16_t y = 0;
};

// How far the client's update time moved past a record, nullopt when the
// record is newer
[[nodiscard]] std::optional<uint32_t> CloneSkillElapsed(
    const CloneSkillRecord& record, uint32_t update_time);

// CSummoned +0x16E0 RECT, written left, right, top, bottom (0xD61B42)
struct SummonedBounds {
  int16_t left = 0;
  int16_t top = 0;
  int16_t right = 0;
  int16_t bottom = 0;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] bool Contains(int32_t x, int32_t y, int32_t slack) const;
};

// CSummoned::Init(CInPacket) 0xD61960 dwShowMobID and bFlyMob: the mob look
struct SummonedShowMob {
  uint32_t template_id = 0;
  bool fly = false;
};

// Where a new summon goes, from the CP 229 tail
struct SummonedPosition {
  int16_t x = 0;
  int16_t y = 0;
  uint16_t foothold = 0;
  bool left = false;
};

// CSummoned::Init(CInPacket) 0xD61960 u8 of a 35111002 coil -> CSummoned+0x318
enum class TeslaCoilState : uint8_t {
  kAlone = 0,
  // SetTeslaCoilLeader 0xD52650: the first coil in LP 465 leads the triangle
  kHolder = 1,
  kMember = 2,
};

// One corner CSummoned::Init(CInPacket) 0xD61960 reads as two i16
struct SummonedPoint {
  int16_t x = 0;
  int16_t y = 0;
};

// The coils of one Rock 'n Shock triangle
inline constexpr size_t kTeslaTriangleCoils = 3;

// What a 35111002 coil's LP 747 carries after the AvatarLook
struct TeslaCoil {
  TeslaCoilState state = TeslaCoilState::kAlone;
  // Only the holder's: the three coils at y - 30 (0x143DAC1)
  std::array<SummonedPoint, kTeslaTriangleCoils> triangle{};
};

// The live coils DoActiveSkill_Summon 0x153DEC0 names with a count of 2
inline constexpr size_t kTeslaCastCoilIds = 2;

// The CP 229 tail CUserLocal::DoActiveSkill_Summon 0x153DEC0 writes
struct SummonedSkillUse {
  SummonedPosition position;
  // GetVecCtrl() vtable +0x20, then +0x28 on what it returns. Not traced
  uint8_t unknown_vec_ctrl = 0;
  // Cinder Maelstrom 12111022 names the mob it starts on
  uint32_t target_mob_id = 0;
  // Rock 'n Shock 35111002: the client's live coil count, then their ids
  uint8_t tesla_count = 0;
  std::array<uint32_t, kTeslaCastCoilIds> tesla_ids{};

  // Reads from after the skill level. False on a short or long packet
  [[nodiscard]] bool Decode(net::InPacket& packet, int32_t skill_id);
};

// One summon in a field (client CSummoned)
class Summoned {
 public:
  Summoned() = default;
  Summoned(uint32_t owner_id, int32_t skill_id, uint8_t skill_level,
           const SummonedPosition& position, SummonedType type,
           SummonedClock::time_point now, std::chrono::milliseconds duration);

  [[nodiscard]] field::ObjectId id() const { return id_; }
  void set_id(const field::ObjectId id) { id_ = id; }
  [[nodiscard]] uint32_t owner_id() const { return owner_id_; }
  [[nodiscard]] bool is_donor_clone() const { return donor_clone_; }
  void set_donor_clone() { donor_clone_ = true; }
  [[nodiscard]] int32_t skill_id() const { return skill_id_; }
  [[nodiscard]] uint8_t skill_level() const { return skill_level_; }
  [[nodiscard]] int16_t x() const { return x_; }
  [[nodiscard]] int16_t y() const { return y_; }
  [[nodiscard]] uint16_t foothold() const { return foothold_; }
  [[nodiscard]] uint8_t move_action() const { return move_action_; }
  [[nodiscard]] bool left() const { return (move_action_ & 1) != 0; }
  [[nodiscard]] SummonedType type() const { return type_; }
  [[nodiscard]] SummonedClock::time_point created() const { return created_; }
  [[nodiscard]] bool expires() const { return expires_; }
  [[nodiscard]] SummonedClock::time_point expire() const { return expire_; }
  [[nodiscard]] bool before_first_attack() const {
    return before_first_attack_;
  }
  // CSummoned::Init(CInPacket) nBulletID, CSummoned +0x15C
  [[nodiscard]] int32_t bullet_id() const { return bullet_id_; }
  // CSummoned +0x128, which CSummoned::Init 0xD5FE80 sets for the attacks
  [[nodiscard]] int32_t attack_damage() const { return attack_damage_; }
  void set_attack_damage(const int32_t damage) { attack_damage_ = damage; }
  // CSummoned +0x130, the mob CSummoned::OnAttackDone 0xD47380 sticks it to
  [[nodiscard]] uint32_t target_mob_id() const { return target_mob_id_; }
  void set_target_mob_id(const uint32_t mob_id) { target_mob_id_ = mob_id; }
  // The rect TryDoingAttack 0xD55C80 aims in, LP 747 and LP 466 carry it
  [[nodiscard]] const std::optional<SummonedBounds>& bounds() const {
    return bounds_;
  }
  void set_bounds(const SummonedBounds& bounds) { bounds_ = bounds; }
  void ClearBounds() { bounds_.reset(); }
  [[nodiscard]] const TeslaCoil& tesla_coil() const { return tesla_coil_; }
  void set_tesla_coil(const TeslaCoil& coil) { tesla_coil_ = coil; }
  // ChangeTeslaCoilEndTime 0x1492BB0 moves the term, CSummoned +312
  void SetExpire(SummonedClock::time_point expire);
  [[nodiscard]] SummonedClock::time_point next_tick() const {
    return next_tick_;
  }
  void set_next_tick(const SummonedClock::time_point next) {
    next_tick_ = next;
  }
  // PrepareActionLayer 0xD4FBA0 draws the summon as this mob when nonzero
  void set_show_mob(const SummonedShowMob& show_mob) {
    show_mob_id_ = show_mob.template_id;
    fly_mob_ = show_mob.fly;
  }
  // PrepareActionLayer 0xD4FBA0 loads the frames of this skill's summon node
  void set_look_id(const int32_t look_id) { look_id_ = look_id; }
  // CSummoned::Init 0xD602F0 sets both from x for an HP decoy, 0 for none
  [[nodiscard]] int32_t hp() const { return hp_; }
  [[nodiscard]] int32_t max_hp() const { return max_hp_; }
  void SetMaxHp(int32_t max_hp);
  // Takes damage clamped to the HP left. What it took
  int32_t TakeDamage(int32_t damage);

  [[nodiscard]] bool IsExpired(SummonedClock::time_point now) const;
  // CSummoned::Update 0xD63A60 sends one die attack after the expiry
  [[nodiscard]] bool die_attack_taken() const { return die_attack_taken_; }
  void TakeDieAttack() { die_attack_taken_ = true; }
  void OnMove(int16_t x, int16_t y, uint16_t foothold, uint8_t move_action);
  void ChangeType(SummonedType type);
  // Moves the summon to its owner's spot in a new field
  void Reregister(int16_t x, int16_t y, uint16_t foothold);
  // False while the last accepted attack is too recent
  [[nodiscard]] bool TryAttack(SummonedClock::time_point now);
  // False while the last relayed hit is too recent
  [[nodiscard]] bool TryHit(SummonedClock::time_point now);
  // False while the last use of this skill is more recent than the interval
  [[nodiscard]] bool TryUseSkill(int32_t skill_id,
                                 std::chrono::milliseconds interval,
                                 SummonedClock::time_point now);
  // TryDoingHealingRobot 0xD5D410: interval since this summon healed them
  [[nodiscard]] bool TryHealCharacter(uint32_t character_id,
                                      std::chrono::milliseconds interval,
                                      SummonedClock::time_point now);

  // CSummoned::Init(CInPacket) 0xD61960, after the LP 747 header
  void EncodeInitData(net::OutPacket& packet, SummonedEnterType enter,
                      const character::AvatarLook* avatar_look) const;

  // CSummoned +5932, the user's skills a clone summon repeats. The oldest
  // goes when full
  void RecordCloneSkill(const CloneSkillRecord& record);
  // The record CSummoned::TryDoingCloneSkill 0xD47920 would look at by
  // update_time, past the ones it pops as more than 2 * delay old
  [[nodiscard]] const CloneSkillRecord* FrontCloneSkill(
      uint32_t update_time) const;
  // Pops what TryDoingCloneSkill pops by update_time, then the front too
  // when fired
  void PopCloneSkills(uint32_t update_time, bool fired);
  // Whether TryDoingCloneSkill fires skill_id at update_time: the front
  // record holds it and is more than delay but at most 2 * delay old
  [[nodiscard]] bool IsCloneSkillDue(int32_t skill_id,
                                     uint32_t update_time) const;

 private:
  struct SkillUse {
    int32_t skill_id = 0;
    SummonedClock::time_point last;
  };
  // The summon skills a summon uses on its own: heal, buff, shock
  static constexpr size_t kMaxSkillUses = 4;
  struct HealRecord {
    uint32_t character_id = 0;
    SummonedClock::time_point last;
  };
  // CSummoned dword 192 is a ZMap by character, one per party member here
  static constexpr size_t kMaxHealRecords = 6;

  field::ObjectId id_ = 0;
  uint32_t owner_id_ = 0;
  bool donor_clone_ = false;
  int32_t skill_id_ = 0;
  uint8_t skill_level_ = 0;
  int16_t x_ = 0;
  int16_t y_ = 0;
  uint16_t foothold_ = 0;
  uint8_t move_action_ = 0;
  SummonedType type_;
  SummonedClock::time_point created_;
  bool expires_ = false;
  SummonedClock::time_point expire_;
  bool die_attack_taken_ = false;
  // CSummoned::Init(CInPacket) 0xD61960 dwShowMobID and bFlyMob
  uint32_t show_mob_id_ = 0;
  bool fly_mob_ = false;
  // CSummoned+0x148 bBeforeFirstAttack, set until the first accepted attack
  bool before_first_attack_ = true;
  // CSummoned::Init(CInPacket) nLookID and nBulletID
  int32_t look_id_ = 0;
  int32_t bullet_id_ = 0;
  int32_t attack_damage_ = 0;
  uint32_t target_mob_id_ = 0;
  int32_t hp_ = 0;
  int32_t max_hp_ = 0;
  std::optional<SummonedBounds> bounds_;
  TeslaCoil tesla_coil_;
  SummonedClock::time_point next_tick_;
  std::array<HealRecord, kMaxHealRecords> heal_records_{};
  size_t heal_record_count_ = 0;
  // CSummoned+0xD8, KMST m_bJaguarActive at that offset (inferred)
  bool jaguar_active_ = true;
  bool attacked_ = false;
  SummonedClock::time_point last_attack_;
  bool hit_ = false;
  SummonedClock::time_point last_hit_;
  std::array<SkillUse, kMaxSkillUses> skill_uses_{};
  size_t skill_use_count_ = 0;
  std::array<CloneSkillRecord, constants::kMaxCloneSkillHistory>
      clone_history_{};
  size_t clone_history_head_ = 0;
  size_t clone_history_count_ = 0;
};

// The most mobs or hits one summon attack packet can hold (a nibble each)
inline constexpr size_t kMaxSummonedAttackTargets = 15;
inline constexpr size_t kMaxSummonedAttackHits = 15;

// One mob a CP 503 summon attack hit
struct SummonedAttackTarget {
  uint32_t mob_id = 0;
  int32_t template_id = 0;
  // KMST ATTACKINFO nHitAction, relayed in LP 750
  uint8_t hit_action = 0;
  // KMST ATTACKINFO bLifting / bAlone
  uint8_t lifting = 0;
  uint8_t alone = 0;
  // Bit 7 the mob's facing, the rest KMST ATTACKINFO nForeAction
  uint8_t fore_action = 0;
  uint8_t frame_index = 0;
  uint32_t ref_img_mob_id = 0;
  // CMob +2124, the mob's calc damage stat index when the client attacked
  uint8_t calc_damage_stat_index = 0;
  int16_t mob_x = 0;
  int16_t mob_y = 0;
  // A second mob position (the mob's vtable +20), not traced
  int16_t unknown_mob_x = 0;
  int16_t unknown_mob_y = 0;
  uint16_t delay = 0;
  std::array<int32_t, kMaxSummonedAttackHits> damage{};
  // CMob::GetMobUpDownYRange
  uint32_t up_down_y_range = 0;
};

// CP 503 skill of TryDoingAttack 0xD55C80: the summon's own attack
inline constexpr int32_t kOwnAttackSkillId = 0;

// CP 503 kSummonedAttack, read as CSummoned::TryDoingJaguarSkill 0xD5E630
// writes it (TryDoingAttack is virtualized)
struct SummonedAttackRequest {
  field::ObjectId summoned_id = 0;
  uint32_t update_time = 0;
  int32_t skill_id = 0;
  bool left = false;
  uint8_t action = 0;
  uint8_t target_count = 0;
  uint8_t hit_count = 0;
  int16_t user_x = 0;
  int16_t user_y = 0;
  int16_t summoned_x = 0;
  int16_t summoned_y = 0;
  // TryDoingTaslaCoilAttack 0xD5D830 m_padwTeslaFamily, the trio's summon ids
  bool has_tesla_family = false;
  std::array<uint32_t, kTeslaTriangleCoils> tesla_family{};
  // The u32 the sender writes 0 into after the positions
  uint32_t unknown_header = 0;
  std::array<SummonedAttackTarget, kMaxSummonedAttackTargets> targets{};
  // SKILLENTRY::GetUnknownC8 0xC691E0(skill), 0 without a skill. Not traced
  uint32_t unknown_skill_value = 0;

  [[nodiscard]] std::span<const SummonedAttackTarget> target_list() const {
    return std::span(targets).first(target_count);
  }
  [[nodiscard]] int64_t TotalDamage(const SummonedAttackTarget& target) const;
  // Reads only summoned_id, so the body can depend on the summon
  void DecodeSummonedId(net::InPacket& packet);
  // The rest after DecodeSummonedId. False on a truncated or long packet
  [[nodiscard]] bool DecodeBody(net::InPacket& packet,
                                int32_t summoned_skill_id);
};

// CSummoned::SetDamaged 0xD50560 writes this attack index for no mob
inline constexpr int8_t kSummonedHitNoMob = -2;

// CP 504 kSummonedHit
struct SummonedHitRequest {
  field::ObjectId summoned_id = 0;
  int8_t attack_index = kSummonedHitNoMob;
  int32_t damage = 0;
  int32_t mob_template_id = 0;
  bool left = false;
  // Only an Arrow Illusion 3221014 hit also names the mob object
  bool has_mob_id = false;
  uint32_t mob_id = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 505 kSummonedSkill (CSummoned::TryDoingHeal 0xD5CE60,
// TryDoingGiveBuff 0xD5D050)
struct SummonedSkillRequest {
  field::ObjectId summoned_id = 0;
  int32_t skill_id = 0;
  bool left = false;
  uint8_t action = 0;
  // The bytes after the action, which differ per skill
  std::span<const uint8_t> tail;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 508 kSummonedAction (CSummoned::SendAction 0xD48580)
struct SummonedActionRequest {
  field::ObjectId summoned_id = 0;
  bool left = false;
  uint8_t action = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

}  // namespace lonems::game::summoned

#endif  // LONEMS_GAME_SUMMONED_SUMMONED_H_
