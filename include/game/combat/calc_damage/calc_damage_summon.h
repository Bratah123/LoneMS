#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_SUMMON_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_SUMMON_H_

#include <cstdint>
#include <optional>

#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "wz/mob_info.h"

namespace lonems::game::combat {

// is_soul_mp_summon_skill
[[nodiscard]] bool IsSoulMpSummonSkill(int32_t skill_id);

// LoadAttackInfo 0xD65110 nAIType -> +24, then TryDoingAttack's 0xD5628D
[[nodiscard]] bool IsMagicSummonedAttack(int32_t skill_id, int32_t ai_type,
                                         int32_t owner_job);
// is_bmage_summoned_death_skill 0x583750
[[nodiscard]] bool IsBMageSummonedDeathSkill(int32_t skill_id);

// PDamageForSvM 0xD2B58A: the attack type get_weapon_mastery_for_wt takes
[[nodiscard]] int32_t GetSummonedMasteryAttackType(int32_t skill_id,
                                                   int32_t job);

// CSummoned::Init 0xD5FE80: the damage CSummoned +0x128 keeps for its life
[[nodiscard]] int32_t GetSummonedInitDamage(const CalcDamageSkillSource& skills,
                                            int32_t skill_id, int32_t level,
                                            int32_t assist_type);

// get_summoned_attack_damage 0xCDE9D0, nullopt for the unported jaguar path
[[nodiscard]] std::optional<int32_t> GetSummonedAttackDamage(
    const CalcDamageSkillSource& skills, int32_t skill_id, int32_t init_damage,
    int32_t attack_skill_id, int32_t target_count);

// get_jaguar_damage_dumy_skill 0xC6E9D0, the skill itself when it has none
[[nodiscard]] int32_t GetJaguarDamageDummySkill(int32_t skill_id);
// get_summoned_attack_damage 0xCDE9D0 a1 0: the dummy's damage at a level
[[nodiscard]] int32_t GetJaguarAttackDamage(int32_t skill_id, int32_t level);

// CSummoned::TryDoingAttack 0xD55C80: a line dealt with no CalcDamage call
[[nodiscard]] std::optional<int32_t> GetSummonedDirectLine(int32_t skill_id,
                                                           int32_t init_damage);

// is_self_destruct_summon_skill 0xC696F0
[[nodiscard]] bool IsSelfDestructSummonedSkill(int32_t skill_id);
// TryDoingAttack 0xD56DAD and TryDoingCharmSummonExplode send these early
[[nodiscard]] bool IsEarlyDieAttackSummonedSkill(int32_t skill_id);
// is_flamewizard_summon_skill 0xD43970: TryDoingAttack returns at once
[[nodiscard]] bool IsFlameElementalSummonedSkill(int32_t skill_id);
// TryDoingAttack 0xD58017: the fixed damage, then IsVulnerableTo
[[nodiscard]] int32_t ApplySummonedMobRules(const wz::MobTemplate& mob,
                                            int32_t client_max_hp,
                                            int32_t skill_id, int32_t line);

// What TryDoingAttack passes the SvM functions besides the shared inputs
struct SummonedDamageInput {
  // get_summoned_attack_damage, the percent of the base damage
  int32_t damage_rate = 0;
  // a16, the lines Monkey Militia divides by
  int32_t lines = 1;
};

// CalcDamage::PDamageForSvM 0xD2AFB0: one line from 11 randoms of +0xA0
[[nodiscard]] int32_t PDamageForSvM(const CalcDamageRandoms& randoms,
                                    const CalcDamageUser& user,
                                    const CalcDamageSkill& skill,
                                    const CalcDamageMob& mob,
                                    const CalcDamageAttack& attack,
                                    const MDamageInput& extra,
                                    const SummonedDamageInput& summoned);
// CalcDamage::MDamageForSvM 0xD2BCC0 outside PvP
[[nodiscard]] int32_t MDamageForSvM(const CalcDamageRandoms& randoms,
                                    const CalcDamageUser& user,
                                    const CalcDamageSkill& skill,
                                    const CalcDamageMob& mob,
                                    const CalcDamageAttack& attack,
                                    const MDamageInput& extra,
                                    const SummonedDamageInput& summoned);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_CALC_DAMAGE_SUMMON_H_
