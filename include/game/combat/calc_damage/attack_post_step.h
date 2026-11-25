#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_ATTACK_POST_STEP_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_ATTACK_POST_STEP_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/combat/combat.h"
#include "wz/item_info.h"

namespace lonems::game::stat {
class TemporaryStats;
}  // namespace lonems::game::stat

namespace lonems::wz {
class MobTemplate;
class SkillEntry;
}  // namespace lonems::wz

namespace lonems::game::combat {

class CalcDamageSkillSource;

// SKILLENTRY::AdjustDamageDecRate 0xCC35E0, true when the sender stops there
bool AdjustDamageDecRate(int32_t skill_id, int32_t x, size_t target_index,
                         bool by_target_rate,
                         std::span<int32_t, kMaxAttackHits> lines);
// TryDoingMeleeAttack 0x14E5AA2: a5, the source is CUserLocal +0xBC38
[[nodiscard]] bool IsMeleeDamageDecRateByTarget(
    int32_t skill_id, int32_t skill_type, int32_t job,
    int32_t final_attack_source_skill);

// is_damage_shared_skill_for_aran 0x1486720
[[nodiscard]] bool IsDamageSharedSkillForAran(int32_t skill_id, int32_t job);
// TryDoingMeleeAttack 0x14E5C74: the rate of a basic attack target_count share
[[nodiscard]] double GetSharedDamageRate(int32_t level, int32_t target_count,
                                         int32_t cleaving_blows_x);

// CMobTemplate::GetFixedDamage 0xAF9220
[[nodiscard]] int32_t GetMobTemplateFixedDamage(int32_t fixed_damage,
                                                int32_t fixed_damage_r,
                                                int32_t max_hp);
// CMob::GetFixedDamage 0xAA8870: fixedDamageR of the max HP, else fixedDamage
[[nodiscard]] int32_t GetMobFixedDamage(const wz::MobTemplate& mob,
                                        int32_t client_max_hp);
// CMobTemplate::IsVulnerableTo 0xAF9AC0
[[nodiscard]] bool IsVulnerableTo(bool only_normal_attack,
                                  std::span<const int32_t> selected_skills,
                                  int32_t skill_id);
[[nodiscard]] bool IsVulnerableTo(const wz::MobTemplate& mob, int32_t skill_id);

// CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 a3 1, nullopt keeps the line
[[nodiscard]] std::optional<int32_t> GetEquipUpgradeAttackLine(
    const wz::EquipUpgradeFormula& attack, std::optional<int32_t> count,
    int32_t line);

// is_fire_magic_skill 0x1486B30
[[nodiscard]] bool IsFireMagicSkill(int32_t skill_id);

// The Mana Burn values TryDoingMagicAttack 0x150002A reads
struct ManaBurn {
  // nX, the percent of the mob's MP the line takes
  int32_t x = 0;
  // nZ clamped to 0..100, the MP percent the mob must be above
  int32_t z = 0;
  // nW, what the MP part is multiplied by
  int32_t w = 0;
};
// TryDoingMagicAttack 0x150002A: nullopt when no roll can append the line
[[nodiscard]] std::optional<ManaBurn> GetManaBurn(
    const CalcDamageSkillSource& skills, AttackType type, int32_t job,
    int32_t skill_id);
// TryDoingMagicAttack 0x15006D5 for a CMob holding mp, nullopt for no line
[[nodiscard]] std::optional<int32_t> GetManaBurnLine(const ManaBurn& burn,
                                                     int32_t mp,
                                                     int32_t max_mp);
// What the three senders read to count one attack's lines and targets
struct AttackCountInput {
  AttackType type = AttackType::kMelee;
  int32_t skill_id = 0;
  // The used level, 0 for a basic attack
  int32_t skill_level = 0;
  // The used skill's SKILLENTRY, null for a basic attack
  const wz::SkillEntry* entry = nullptr;
  int32_t job = 0;
  int32_t level = 0;
  int32_t field_type = 0;
  // CVoyageField +6460, OnInitVoyageData 0x84BBBB's second u32
  int32_t voyage_target_up = 0;
  // get_weapon_type of aEquipped[11]
  int32_t weapon_type = 0;
  // CUserLocal +0x7DC, the Character.wz attack of the avatar's weapon
  int32_t attack_action_type = 0;
  // BasicStat +0xC0, the real equips' incAttackCount
  int32_t inc_attack_count = 0;
  // GetTargetPlus of the used skill: the PSD's plus its AdditionPsd
  int32_t target_plus = 0;
  // Sent by TryDoingAreaDot 0x15420C0
  bool area_dot = false;
  // Sent by TryDoingBox2DAttack 0x1549670, the CP 106 box byte
  bool box_attack = false;
  // Sent by CUserZeroSub 0x157D960 / 0x1581740, the Zero tag byte 1
  bool zero_sub = false;
  // Sent by TryDoingForceAtomAttack_NonTarget 0x15178D0, CP 575
  bool non_target_force_atom = false;
  const CalcDamageSkillSource* skills = nullptr;
  const stat::TemporaryStats* temporary = nullptr;
};

// How many lines and targets an honest sender gives one attack
struct AttackCount {
  // nAttackCount, before the copies and incAttackCount, bullets included
  int32_t attack_count = 1;
  // How many times each counted line is sent: Shadow Partner, Larkness
  int32_t copies = 1;
  // BasicStat::GetAttackCountIncByEquip 0xD05800: lines this skill takes
  int32_t inc_attack_count = 0;
  // The Shadow Partner flag the sender passes P/MDamageForPvM
  bool shadow_partner = false;
  // The packet's hit count
  int32_t lines = 1;
  int32_t max_targets = 1;
};
// The line and target rules of the three senders (0x14DE890, 0x14F1E30)
[[nodiscard]] AttackCount GetAttackCount(const AttackCountInput& input);
// The lines of a target the sender gives nAttackCount attack_count
[[nodiscard]] int32_t GetAttackCountLines(const AttackCount& count,
                                          int32_t attack_count);
// 0x1516350 sends atoms x attack_count lines, cut at 15. 0 for no whole batch
[[nodiscard]] int32_t GetForceAtomBatchAtoms(const AttackCount& count,
                                             int32_t hit_count);
// CSkillInfo::GetAdvancedBullet / AttackCountHyperSkill 0xC6CDA0 / 0xC6CDD0
[[nodiscard]] bool HasAdvancedCountHyperSkill(int32_t skill_id);
// TryDoingMeleeAttack 0x14E54A2: Heaven's Hammer hits a non-boss once
[[nodiscard]] bool IsSingleCountOnNonBoss(AttackType type, int32_t skill_id);
// TryDoingShootAttack 0x14F7176: a non-boss first target sends one line
[[nodiscard]] bool IsSingleLineOnNonBossFirst(AttackType type,
                                              int32_t skill_id);
// Eka's attacks: Baby Bombers and the hawk's Defensive Formation 0x151F990
[[nodiscard]] bool IsBeastTamerHawkAttackSkill(int32_t skill_id);
// What CSummoned::TryDoingAttack 0xD55C80 reads to count one summon attack
struct SummonedAttackCountInput {
  // The summon's skill and level (CSummoned +66)
  int32_t skill_id = 0;
  int32_t skill_level = 0;
  // nMobCount / nAttackCount of the summon's level data
  int32_t level_mob_count = 0;
  int32_t level_attack_count = 0;
  // The summon node's attack info, attack count 0 when it has none
  int32_t info_mob_count = 0;
  int32_t info_attack_count = 0;
  // PassiveSkillData::GetTargetPlus of the summon's skill
  int32_t target_plus = 0;
  const CalcDamageSkillSource* skills = nullptr;
  const stat::TemporaryStats* temporary = nullptr;
};
struct SummonedAttackCount {
  int32_t lines = 1;
  int32_t max_targets = 1;
};
// TryDoingAttack's counts: info mobCount plus the target plus, info
// attackCount with the hyper and BuckShot, each at most 15
[[nodiscard]] SummonedAttackCount GetSummonedAttackCount(
    const SummonedAttackCountInput& input);

// The lines a sender may send: the count's, then Mana Burn's past it
[[nodiscard]] size_t GetMaxSentAttackHits(const AttackCount& count,
                                          const CalcDamageSkillSource& skills,
                                          AttackType type, int32_t skill_id,
                                          int32_t job);

// What a sender does to one target's lines after P/MDamageForPvM
struct AttackPostStep {
  // The used skill has a SKILLENTRY, so AdjustDamageDecRate runs
  bool dec_rate = false;
  int32_t skill_id = 0;
  // nX of the used level
  int32_t skill_x = 0;
  size_t target_index = 0;
  bool by_target_rate = false;
  // The melee basic attack share, nullopt when the sender skips it
  std::optional<double> shared_rate;
  // The lines the share scales, the target's nAttackCount (0x14E5C74)
  size_t shared_lines = 0;
  // The lines the sender walks, the packet's hit count
  size_t hit_count = 0;
  // CMob::GetFixedDamage 0xAA8870
  int32_t fixed_damage = 0;
  // CMobTemplate::IsVulnerableTo 0xAF9AC0 for the sent skill
  bool vulnerable = true;
  // The mob's DamageByEquipUpgrade attack formula, none for the shoot sender
  std::optional<wz::EquipUpgradeFormula> equip_upgrade;
  // CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0: worn group's nCUC sum
  std::optional<int32_t> equip_upgrade_count;
  // Mob.wz weapon names another weapon than aEquipped[11]
  bool weapon_refused = false;
  // The last line is Mana Burn's, appended before the dec rate (0x15006D5)
  bool mana_burn_line = false;
  // Its value, 0 when the mob's MP was not above nZ
  int32_t mana_burn_damage = 0;
};

// The senders' order: Mana Burn, dec rate, share, then the per-line steps
void ApplyAttackPostStep(const AttackPostStep& step,
                         std::span<int32_t, kMaxAttackHits> lines);
// What the per-line steps set any positive line to, 0 when none applies
[[nodiscard]] int32_t GetForcedAttackLine(const AttackPostStep& step);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_ATTACK_POST_STEP_H_
