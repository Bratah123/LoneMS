#ifndef LONEMS_GAME_SKILL_NOVA_KAISER_KAISER_H_
#define LONEMS_GAME_SKILL_NOVA_KAISER_KAISER_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "wz/skill_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::skill {

// is_kaiser_smash_stack_skill 0x4A13B0: gauge skills, the only slot skills
[[nodiscard]] bool IsKaiserSmashStackSkill(int32_t skill_id);
// is_kaiser_transformed_skill 0xC6D170
[[nodiscard]] bool IsKaiserTransformedSkill(int32_t skill_id);
// get_kaiser_parentskill_for_transformed_skill 0xC6D1F0, 0 for none
[[nodiscard]] int32_t GetKaiserParentSkill(int32_t skill_id);
// is_kaiser_fryingswordskill 0xC694E0
[[nodiscard]] bool IsKaiserFlyingSwordSkill(int32_t skill_id);
// CMorphTemplate::IsKaiserDragon 0xB35310 on the Morph CTS n
[[nodiscard]] bool IsKaiserDragonMorph(int32_t morph);
[[nodiscard]] bool IsInKaiserDragonForm(const user::User& user);

// CTS 249 SmashStack n, the Morph Gauge
[[nodiscard]] int32_t GetSmashStack(const user::User& user);
// The gauge cap of the user's job: 60000219's s, u or v
[[nodiscard]] int32_t GetSmashStackMax(const user::User& user);
// LP 45 of SmashStack with its stage, only when the gauge changes
void SetSmashStack(user::User& user, int32_t gauge);

// DoActiveSkill 0x154B2B0: a full gauge and a two-handed sword
[[nodiscard]] std::optional<std::string_view> CheckKaiserFinalForm(
    const user::User& user);
// Morph n with the form's crit, speed, stance, booster and damage
void ApplyKaiserDragonForm(user::User& user, const wz::SkillEntry& skill,
                           int32_t level);
// MobStat Speed n of value for seconds on the damaged targets passing prop
void SlowKaiserTargets(const user::User& user,
                       const combat::AttackResult& result, int32_t skill_id,
                       int32_t value, int32_t seconds, int32_t prop,
                       bool bosses);
// MobStat Stun for seconds on the damaged normal targets passing prop
void StunKaiserTargets(const user::User& user,
                       const combat::AttackResult& result, int32_t skill_id,
                       int32_t seconds, int32_t prop);

// What UserEnterField and LP 545 / 562 show of a Kaiser
struct KaiserLook {
  int32_t wing = 0;
  int32_t tail = 0;
  int32_t hue_extern = 0;
  int32_t hue_inner = 0;
  bool premium_black = false;
};
// The wing and tail the gauge implies, the hues from QuestEx 12860
[[nodiscard]] KaiserLook GetKaiserLook(const user::User& user);

// CP 464 mode, CUIDKTransform 0x10408D0 sends 0 and 0x10409C0 sends 1
enum class DKTransformSkillSlotMode : uint8_t {
  kSet = 0,
  kSwap = 1,
};

struct DKTransformSkillSlotRequest {
  DKTransformSkillSlotMode mode = DKTransformSkillSlotMode::kSet;
  uint8_t slot = 0;
  int32_t skill_id = 0;
  uint8_t source_slot = 0;
  int32_t previous_skill_id = 0;
};

// CP 122 is the wing, CP 123 the tail, the LP 545 u8 kind
enum class KaiserTransformItemKind : uint8_t {
  kWing = 0,
  kTail = 1,
};

// CP 412, the Dragon Link credit of the attack just before
void OnSetSmashCount(user::User& user);
// CP 464, answered with LP 729 on every path
void OnDKTransformSkillSlotRequest(user::User& user,
                                   const DKTransformSkillSlotRequest& request);
// CP 406: LP 411 per blade, then the blades' CTS 254 ends
void OnFlyingSwordStart(user::User& user, std::span<const uint32_t> mob_ids);
// CP 122 / 123: true for the gauge's item when the field has not seen it
[[nodiscard]] bool OnKaiserTransformItemChange(user::User& user,
                                               KaiserTransformItemKind kind,
                                               int32_t item_id);
// CP 196, exclusive: LP 42 answers every path
void OnKaiserColorChangeItemUse(user::User& user, int16_t position,
                                int32_t item_id);

}  // namespace lonems::game::skill

#endif  // LONEMS_GAME_SKILL_NOVA_KAISER_KAISER_H_
