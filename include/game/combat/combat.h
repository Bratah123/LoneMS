#ifndef LONEMS_GAME_COMBAT_COMBAT_H_
#define LONEMS_GAME_COMBAT_COMBAT_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/stat/basic_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "util/inplace_vector.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

// Fixed-capacity inline storage that grows progressively without zeroing unused
// slots on construction, while preserving operator[] auto-growth for callers.
template <typename T, size_t Capacity>
class CombatInplaceVector {
 public:
  using value_type = T;
  using size_type = size_t;
  using iterator = T*;
  using const_iterator = const T*;

  // User-provided so even value-initialization (`{}`) leaves unused storage
  // untouched rather than pre-zeroing sizeof(T) * Capacity bytes.
  CombatInplaceVector() noexcept {}  // NOLINT(modernize-use-equals-default)

  [[nodiscard]] T* data() noexcept { return vec_.data(); }
  [[nodiscard]] const T* data() const noexcept { return vec_.data(); }
  [[nodiscard]] size_t size() const noexcept { return vec_.size(); }
  [[nodiscard]] static constexpr size_t max_size() noexcept { return Capacity; }
  [[nodiscard]] bool empty() const noexcept { return vec_.empty(); }
  [[nodiscard]] T* begin() noexcept { return vec_.begin(); }
  [[nodiscard]] const T* begin() const noexcept { return vec_.begin(); }
  [[nodiscard]] T* end() noexcept { return vec_.end(); }
  [[nodiscard]] const T* end() const noexcept { return vec_.end(); }

  void clear() noexcept { vec_.clear(); }
  void resize(const size_t new_size) { vec_.resize(new_size); }
  T* try_push_back(const T& value) { return vec_.try_push_back(value); }
  T* try_push_back(T&& value) { return vec_.try_push_back(std::move(value)); }
  template <typename... Args>
  T& emplace_back(Args&&... args) {
    return vec_.emplace_back(std::forward<Args>(args)...);
  }

  [[nodiscard]] const T& operator[](const size_t index) const noexcept {
    assert(index < Capacity);
    if (index < vec_.size()) {
      return vec_[index];
    }
    static const T kEmpty{};
    return kEmpty;
  }
  [[nodiscard]] T& operator[](const size_t index) {
    assert(index < Capacity);
    if (index >= vec_.size()) {
      vec_.resize(index + 1);
    }
    return vec_[index];
  }

 private:
  util::InplaceVector<T, Capacity> vec_;
};

// The attack mask byte is hits | (mobs << 4), so each count fits 4 bits
inline constexpr size_t kMaxAttackTargets = 15;
inline constexpr size_t kMaxAttackHits = 15;

enum class AttackType : uint8_t {
  kMelee,
  kShoot,
  kMagic,
  // CP 108 from CUserLocal::UpdateAboutBodyAttack 0x151EBA0, relayed as LP 534
  kBody,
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
  // The bullet a NoBulletConsume shoot shows (0x154A8D6), 0 when not sent
  int32_t no_consume_bullet_item_id = 0;
  CombatInplaceVector<AttackTarget, kMaxAttackTargets> targets;
  // Screen center, super nova or 101000102 point, else the attacker's GetPos
  bool has_attack_point = false;
  int16_t point_x = 0;
  int16_t point_y = 0;
  bool has_user_position = false;
  int16_t user_x = 0;
  int16_t user_y = 0;
  // sub_C6B800 skills end the packet with the keydown rect move
  bool has_rect_move = false;
  int16_t rect_move_x = 0;
  int16_t rect_move_y = 0;

  [[nodiscard]] std::span<const AttackTarget> target_list() const {
    return {targets.data(), std::min<size_t>(target_count, targets.size())};
  }
  [[nodiscard]] int64_t TotalDamage(const AttackTarget& target) const;

  [[nodiscard]] AttackDecodeResult Decode(net::InPacket& packet,
                                          AttackType attack_type);
};

// The consume slot's bullet, else the NoBulletConsume item the user holds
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
// The skill whose level the sender of a CP 143 effect reads
[[nodiscard]] int32_t GetSkillEffectSource(int32_t skill_id);

// The most u32 a CP 143 sender appends (sub_1532A10)
inline constexpr size_t kMaxSkillEffectPoints = 4;

// A CP 143 from CUserLocal::SendSkillEffectRequest 0x1532960, sub_1532A10,
// SendRopeConnectEffectRequest 0x1532B00 or DoActiveSkill_RepeatSkill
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
  CombatInplaceVector<AttackTargetResult, kMaxAttackTargets> targets;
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
    return {targets.data(), std::min<size_t>(target_count, targets.size())};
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
};
// The attack packets a hold this old may have sent, the first one included
[[nodiscard]] int32_t MaxKeydownAttacks(
    const KeydownHold& hold, std::chrono::steady_clock::time_point now);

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
// is_zero_skill 0xC6D5E0
[[nodiscard]] bool IsZeroSkill(int32_t skill_id);
// is_rush_bomb_skill 0xC6B140
[[nodiscard]] bool IsRushBombSkill(int32_t skill_id);
// sub_C6B800: the prepare and remote attack carry a keydown rect move
[[nodiscard]] bool IsKeydownRectMoveSkill(int32_t skill_id);
// is_screen_center_attack_skill 0xC6CBB0: the sender writes the screen center
[[nodiscard]] bool IsScreenCenterAttackSkill(int32_t skill_id);
// CUserRemote::OnAttack 0x1577640 reads the attack point as two u32
[[nodiscard]] bool IsRemoteAttackPointSkill(int32_t skill_id);
// CUserRemote::OnAttack 0x1577640 reads a line count per target for these
[[nodiscard]] bool IsSoulShearSkill(int32_t skill_id);
// Soul Bomb (from LP 734, 0x1544A10) and Soul Shear (sub_6F5DA0)
[[nodiscard]] bool IsServerTriggeredAttackSkill(int32_t skill_id);
// is_shoot_skill_not_consuming_bullet 0xCDA5F0 as the senders call it (a2 0)
[[nodiscard]] bool IsShootSkillNotConsumingBullet(int32_t skill_id);
// The only touch attack skills UpdateAboutBodyAttack 0x151EBA0 starts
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

// Upper bound of what a mob attack (index -1 is the body) does to a user
[[nodiscard]] int64_t GetMaxMobDamage(const wz::MobTemplate& mob,
                                      int8_t attack_index);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_COMBAT_H_
