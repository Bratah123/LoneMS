#ifndef LONEMS_GAME_COMBAT_COMBAT_H_
#define LONEMS_GAME_COMBAT_COMBAT_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

// The attack mask byte is hits | (mobs << 4), so each count fits 4 bits
inline constexpr size_t kMaxAttackTargets = 15;
inline constexpr size_t kMaxAttackHits = 15;

enum class AttackType : uint8_t {
  kMelee,
  kShoot,
  kMagic,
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
  std::array<int32_t, kMaxAttackHits> damage{};
  uint32_t up_down_y_range = 0;
  uint32_t mob_crc = 0;
  // abCritical as the server's replay found it, since the packet has none
  std::array<bool, kMaxAttackHits> critical{};
};

// How far AttackRequest::Decode got
enum class AttackDecodeResult : uint8_t {
  kDecoded,
  kMalformed,
  // A box attack (the shoot packet's first u8) has another layout
  kBoxAttack,
  // NoBulletConsume adds the bullet id unless sub_CDA5F0, not ported, says no
  kNoBulletConsume,
};
[[nodiscard]] std::string_view AttackDecodeResultName(
    AttackDecodeResult result);

// A CP 105 / 106 / 107 attack request
struct AttackRequest {
  AttackType type = AttackType::kMelee;
  bool box_attack = false;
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
  uint8_t option = 0;
  uint8_t option2 = 0;
  uint8_t jablin = 0;
  uint16_t action = 0;
  bool left = false;
  uint32_t weapon_crc = 0;
  uint8_t action_type = 0;
  uint8_t attack_speed = 0;
  uint32_t update_time = 0;
  uint32_t unknown_after_time = 0;
  int32_t final_attack_skill_id = 0;
  uint8_t final_attack_option = 0;
  uint16_t bullet_position = 0;
  uint16_t cash_bullet_position = 0;
  uint8_t shoot_range = 0;
  std::array<AttackTarget, kMaxAttackTargets> targets{};
  // The attacker's GetPos after the targets, absent for a screen center skill
  bool has_user_position = false;
  int16_t user_x = 0;
  int16_t user_y = 0;

  [[nodiscard]] std::span<const AttackTarget> target_list() const {
    return std::span(targets).first(target_count);
  }
  [[nodiscard]] int64_t TotalDamage(const AttackTarget& target) const;

  [[nodiscard]] AttackDecodeResult Decode(net::InPacket& packet,
                                          AttackType attack_type);
};

// The bullet a shoot attack fired, read from the consume tab slot it names
[[nodiscard]] int32_t GetBulletItemId(const character::CharacterData& character,
                                      const AttackRequest& request);

// The mob index CUserLocal::SetDamaged 0x150A9F0 sends for a hit by no mob
inline constexpr int8_t kHitByObstacle = -2;
inline constexpr int8_t kHitByObstacleSelf = -3;
// CUserRemote::OnHit 0x1578FA0 reads three u32 more for this index
inline constexpr int8_t kHitBySkillObject = -8;
// CUserLocal::Update 0x1526600 reports the damage it deals itself with it
inline constexpr int8_t kHitByClientTick = -4;

// The last byte of a CP 111 index -4 (CUserLocal::Update 0x1526600)
enum class ClientTickSource : uint8_t {
  kPoison = 1,
  // SecondaryStat +0xF90 every 2000 ms, the CTS bit not mapped
  kUnknownTick3 = 3,
  // SecondaryStat +0x17DC every 1000 ms, the CTS bit not mapped
  kUnknownTick4 = 4,
  // Standing in a mob skill 211 area, which carries no damage
  kAffectedArea = 5,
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
  uint8_t reflect_hit_action = 0;
  int16_t reflect_x = 0;
  int16_t reflect_y = 0;
  uint8_t stance = 0;
  int32_t stance_skill_id = 0;
  uint16_t obstacle = 0;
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

// The client state the damage replay found an attack was computed in
enum class ReplayVariantKind : uint8_t {
  // The server's own inputs, or no replay
  kBase,
  // The first tag sets still waiting for their CP 255 were applied
  kAppliedValues,
  // The sets the last CP 255s acknowledged were not applied yet
  kStepBack,
  // A clone summon repeating the user's attack, tag its object id
  kCloneOf,
};

// What one attack did to one live target
struct AttackTargetResult {
  uint32_t mob_id = 0;
  int32_t template_id = 0;
  int64_t damage = 0;
  bool killed = false;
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
};
// The attack packets a hold this old may have sent, the first one included
[[nodiscard]] int32_t MaxKeydownAttacks(
    const KeydownHold& hold, std::chrono::steady_clock::time_point now);

// is_super_nova_skill 0xC6CB90
[[nodiscard]] bool IsSuperNovaSkill(int32_t skill_id);
// is_zero_skill 0xC6D5E0
[[nodiscard]] bool IsZeroSkill(int32_t skill_id);
// is_rush_bomb_skill 0xC6B140, only the ids its switch names directly
[[nodiscard]] bool IsRushBombSkill(int32_t skill_id);
// sub_C6B800: the prepare and remote attack carry a keydown rect move
[[nodiscard]] bool IsKeydownRectMoveSkill(int32_t skill_id);
// is_screen_center_attack_skill 0xC6CBB0: the sender writes the screen center
[[nodiscard]] bool IsScreenCenterAttackSkill(int32_t skill_id);

// Where the generic attack path stops: a layout or rule it cannot check
enum class AttackSupport : uint8_t {
  kSupported,
  kUnknownSkillLayout,
};
[[nodiscard]] AttackSupport GetAttackSupport(int32_t skill_id);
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
// TryDoingMagicAttack 0x15001AF: attackCount, twice for IsLarknessMultiple
[[nodiscard]] size_t GetMaxAttackHits(int32_t skill_id,
                                      const wz::SkillLevelData& skill,
                                      int32_t job,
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

// Upper bound of what a mob attack (index -1 is the body) does to a user
[[nodiscard]] int64_t GetMaxMobDamage(const wz::MobTemplate& mob,
                                      int8_t attack_index);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_COMBAT_H_
