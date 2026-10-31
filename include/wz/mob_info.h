#ifndef LONEMS_WZ_MOB_INFO_H_
#define LONEMS_WZ_MOB_INFO_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#define LONEMS_MOB_INFO_INTS(F)                               \
  F(level, "level")                                           \
  F(max_mp, "maxMP")                                          \
  F(speed, "speed")                                           \
  F(fly_speed, "flySpeed")                                    \
  F(chase_speed, "chaseSpeed")                                \
  F(pa_damage, "PADamage")                                    \
  F(pd_damage, "PDDamage")                                    \
  F(pd_rate, "PDRate")                                        \
  F(ma_damage, "MADamage")                                    \
  F(md_damage, "MDDamage")                                    \
  F(md_rate, "MDRate")                                        \
  F(acc, "acc")                                               \
  F(eva, "eva")                                               \
  F(exp, "exp")                                               \
  F(pushed, "pushed")                                         \
  F(summon_type, "summonType")                                \
  F(category, "category")                                     \
  F(boss, "boss")                                             \
  F(undead, "undead")                                         \
  F(body_attack, "bodyAttack")                                \
  F(first_attack, "firstAttack")                              \
  F(no_flip, "noFlip")                                        \
  F(hp_recovery, "hpRecovery")                                \
  F(mp_recovery, "mpRecovery")                                \
  F(hp_tag_color, "hpTagColor")                               \
  F(hp_tag_bgcolor, "hpTagBgcolor")                           \
  F(hp_gauge_hide, "HPgaugeHide")                             \
  F(hide_name, "hideName")                                    \
  F(hide_hp, "hideHP")                                        \
  F(invincible, "invincible")                                 \
  F(invincible_attack, "invincibleAttack")                    \
  F(remove_after, "removeAfter")                              \
  F(fixed_damage, "fixedDamage")                              \
  F(fixed_damage_r, "fixedDamageR")                           \
  F(basic_damage, "basicDamage")                              \
  F(explosive_reward, "explosiveReward")                      \
  F(public_reward, "publicReward")                            \
  F(party_bonus_mob, "partyBonusMob")                         \
  F(party_bonus_r, "partyBonusR")                             \
  F(changeable_mob, "changeableMob")                          \
  F(ignore_field_out, "ignoreFieldOut")                       \
  F(noregen, "noregen")                                       \
  F(mbook_id, "mbookID")                                      \
  F(charisma_exp, "charismaEXP")                              \
  F(will_exp, "willEXP")                                      \
  F(wp, "wp")                                                 \
  F(rare_item_drop_level, "rareItemDropLevel")                \
  F(minion, "minion")                                         \
  F(damaged_by_mob, "damagedByMob")                           \
  F(escort, "escort")                                         \
  F(remove_quest, "removeQuest")                              \
  F(drop_item_period, "dropItemPeriod")                       \
  F(get_cp, "getCP")                                          \
  F(point, "point")                                           \
  F(life_point, "lifePoint")                                  \
  F(defense_mob, "defenseMob")                                \
  F(cool_damage, "coolDamage")                                \
  F(cool_damage_prob, "coolDamageProb")                       \
  F(only_normal_attack, "onlyNormalAttack")                   \
  F(only_hitted_by_common_attack, "onlyHittedByCommonAttack") \
  F(not_attack, "notAttack")                                  \
  F(not_chase, "notChase")                                    \
  F(upper_most_layer, "upperMostLayer")                       \
  F(ignore_move_impact, "ignoreMoveImpact")                   \
  F(ignore_movable, "ignoreMovable")                          \
  F(is_remote_range, "isRemoteRange")                         \
  F(fixed_body_attack_damage_r, "fixedBodyAttackDamageR")     \
  F(show_not_remote_dam, "showNotRemoteDam")                  \
  F(forward, "forward")                                       \
  F(summon_effect, "summonEffect")                            \
  F(tower, "tower")                                           \
  F(use_reaction, "useReaction")                              \
  F(over_speed, "overSpeed")                                  \
  F(fixed_move_dir, "fixedMoveDir")                           \
  F(straight_move_dir, "straightMoveDir")                     \
  F(minimap, "minimap")                                       \
  F(remove_on_miss, "removeOnMiss")                           \
  F(no_doom, "noDoom")                                        \
  F(consider_user_count, "considerUserCount")                 \
  F(ally_mob, "allyMob")                                      \
  F(always_in_affected_rect, "alwaysInAffectedRect")          \
  F(on_field_set_summon, "onFieldSetSummon")                  \
  F(sealed_cooltime, "sealedCooltime")                        \
  F(body_knock_back, "bodyKnockBack")                         \
  F(user_controll, "userControll")                            \
  F(body_disease, "bodyDisease")                              \
  F(body_disease_level, "bodyDiseaseLevel")                   \
  F(passive_disease, "PassiveDisease")                        \
  F(cannot_evade, "cannotEvade")                              \
  F(do_not_remove, "doNotRemove")                             \
  F(use_create_script, "useCreateScript")                     \
  F(block_user_move, "blockUserMove")                         \
  F(hide_move, "hideMove")                                    \
  F(random_flying_boss, "randomFlyingBoss")                   \
  F(random_flying_mob, "randomFlyingMob")                     \
  F(die_height, "dieHeight")                                  \
  F(die_height_time, "dieHeightTime")                         \
  F(first_show_hp_tag, "firstShowHPTag")                      \
  F(no_return_by_dead, "noReturnByDead")                      \
  F(peddler_mob, "peddlerMob")                                \
  F(peddler_dam_r, "peddlerDamR")                             \
  F(peddler_count, "peddlerCount")                            \
  F(stalking, "stalking")                                     \
  F(anger_gauge, "AngerGauge")                                \
  F(charge_count, "ChargeCount")                              \
  F(p_immune, "PImmune")                                      \
  F(chase_effect, "chaseEffect")                              \
  F(disable, "disable")                                       \
  F(dual_gauge, "dualGauge")                                  \
  F(smart_phase, "smartPhase")                                \
  F(cant_pass_by_teleport, "cantPassByTeleport")              \
  F(forced_flip, "forcedFlip")                                \
  F(knockback, "knockback")                                   \
  F(phase, "phase")                                           \
  F(reward_sprinkle, "rewardSprinkle")                        \
  F(reward_sprinkle_count, "rewardSprinkleCount")             \
  F(reward_sprinkle_speed, "rewardSprinkleSpeed")             \
  F(weapon, "weapon")                                         \
  F(link, "link")

#define LONEMS_MOB_INFO_LONGS(F) \
  F(max_hp, "maxHP")             \
  F(final_max_hp, "finalmaxHP")

#define LONEMS_MOB_INFO_DOUBLES(F) F(fs, "fs")

#define LONEMS_MOB_INFO_STRINGS(F)             \
  F(mob_type, "mobType")                       \
  F(elem_attr, "elemAttr")                     \
  F(changeable_mob_type, "changeableMob_Type") \
  F(default_hp, "defaultHP")                   \
  F(default_mp, "defaultMP")

#define LONEMS_MOB_SKILL_INTS(F)            \
  F(skill, "skill")                         \
  F(level, "level")                         \
  F(action, "action")                       \
  F(effect_after, "effectAfter")            \
  F(skill_after, "skillAfter")              \
  F(skill_forbid, "skillForbid")            \
  F(pre_skill_index, "preSkillIndex")       \
  F(pre_skill_count, "preSkillCount")       \
  F(priority, "priority")                   \
  F(only_fsm, "onlyFsm")                    \
  F(only_other_skill, "onlyOtherSkill")     \
  F(after_attack, "afterAttack")            \
  F(after_attack_count, "afterAttackCount") \
  F(after_dead, "afterDead")                \
  F(after_delay, "afterDelay")              \
  F(cast_time, "castTime")                  \
  F(cooltime, "cooltime")                   \
  F(delay, "delay")                         \
  F(do_first, "doFirst")                    \
  F(use_limit, "useLimit")

#define LONEMS_MOB_ATTACK_INTS(F)             \
  F(type, "type")                             \
  F(action, "action")                         \
  F(con_mp, "conMP")                          \
  F(attack_ratio, "attackRatio")              \
  F(disease, "disease")                       \
  F(level, "level")                           \
  F(magic, "magic")                           \
  F(knockback, "knockback")                   \
  F(deadly_attack, "deadlyAttack")            \
  F(mp_burn, "mpBurn")                        \
  F(jump_attack, "jumpAttack")                \
  F(cooltime, "cooltime")                     \
  F(fix_dam_r, "fixDamR")                     \
  F(fix_dam_r_type, "fixDamRType")            \
  F(fix_damage, "fixDamage")                  \
  F(fix_attack, "fixAttack")                  \
  F(attack_after, "attackAfter")              \
  F(effect_after, "effectAfter")              \
  F(attack_count, "attackCount")              \
  F(after_attack, "afterAttack")              \
  F(after_attack_count, "afterAttackCount")   \
  F(after_dead, "afterDead")                  \
  F(after_delay, "afterDelay")                \
  F(bullet_speed, "bulletSpeed")              \
  F(bullet_number, "bulletNumber")            \
  F(bullet_pattern, "bulletPattern")          \
  F(ball_angle, "ballAngle")                  \
  F(do_first, "doFirst")                      \
  F(first_attack, "firstAttack")              \
  F(fake_attack, "fakeAttack")                \
  F(ignore_evasion, "ignoreEvasion")          \
  F(ignore_range, "ignoreRange")              \
  F(ignore_stance, "ignoreStance")            \
  F(leap_attack, "leapAttack")                \
  F(moving_attack, "movingAttack")            \
  F(not_miss_attack, "notMissAttack")         \
  F(not_toward, "notToward")                  \
  F(one_way, "oneWay")                        \
  F(only_after_attack, "onlyAfterAttack")     \
  F(only_fsm, "onlyFsm")                      \
  F(rush, "rush")                             \
  F(side_attack, "sideAttack")                \
  F(tremble, "tremble")                       \
  F(tremble_force, "trembleForce")            \
  F(add_damage, "addDamage")                  \
  F(damage_sharing_time, "damageSharingTime") \
  F(damage_type, "damageType")                \
  F(x, "x")                                   \
  F(y, "y")

// One Mob.wz info/skill/<n> entry: the MobSkill.img id and level it uses
struct MobSkillInfo {
  int16_t skill = 0;
  int16_t level = 0;
  int16_t effect_after = 0;
  int16_t skill_after = 0;
  int16_t skill_forbid = 0;
  int16_t after_delay = 0;
  int16_t cast_time = 0;
  int16_t cooltime = 0;
  int16_t delay = 0;
  int8_t action = 0;
  int8_t pre_skill_index = 0;
  int8_t pre_skill_count = 0;
  int8_t priority = 0;
  int8_t after_attack = 0;
  int8_t after_attack_count = 0;
  int8_t use_limit = 0;
  uint8_t only_fsm : 1 = 0;
  uint8_t only_other_skill : 1 = 0;
  uint8_t after_dead : 1 = 0;
  uint8_t do_first : 1 = 0;
};

// One Mob.wz info/attack/<n> entry
struct MobAttackInfo {
  std::string_view elem_attr;
  int32_t cooltime = 0;
  int32_t fix_damage = 0;
  int16_t type = 0;
  int16_t con_mp = 0;
  int16_t attack_ratio = 0;
  int16_t disease = 0;
  int16_t level = 0;
  int16_t mp_burn = 0;
  int16_t fix_dam_r = 0;
  int16_t attack_after = 0;
  int16_t effect_after = 0;
  int16_t after_attack_count = 0;
  int16_t after_delay = 0;
  int16_t bullet_speed = 0;
  int16_t tremble_force = 0;
  int16_t add_damage = 0;
  int16_t damage_sharing_time = 0;
  int16_t x = 0;
  int16_t y = 0;
  int8_t action = 0;
  int8_t fix_dam_r_type = 0;
  int8_t attack_count = 0;
  int8_t after_attack = 0;
  int8_t bullet_number = 0;
  int8_t ball_angle = 0;
  int8_t ignore_evasion = 0;
  int8_t one_way = 0;
  int8_t damage_type = 0;
  uint8_t magic : 1 = 0;
  uint8_t knockback : 1 = 0;
  uint8_t deadly_attack : 1 = 0;
  uint8_t jump_attack : 1 = 0;
  uint8_t fix_attack : 1 = 0;
  uint8_t bullet_pattern : 1 = 0;
  uint8_t do_first : 1 = 0;
  uint8_t first_attack : 1 = 0;
  uint8_t fake_attack : 1 = 0;
  uint8_t ignore_range : 1 = 0;
  uint8_t ignore_stance : 1 = 0;
  uint8_t leap_attack : 1 = 0;
  uint8_t moving_attack : 1 = 0;
  uint8_t not_miss_attack : 1 = 0;
  uint8_t not_toward : 1 = 0;
  uint8_t only_after_attack : 1 = 0;
  uint8_t only_fsm : 1 = 0;
  uint8_t rush : 1 = 0;
  uint8_t side_attack : 1 = 0;
  uint8_t tremble : 1 = 0;
  uint8_t after_dead : 1 = 0;
};

struct MobBanMap {
  int32_t field = 0;
  std::string_view portal;
};

// One Mob.wz info/mobZone/<n> rect, which sub_AA7DE0 offsets by the mob
struct MobZoneRect {
  int32_t lt_x = 0;
  int32_t lt_y = 0;
  int32_t rb_x = 0;
  int32_t rb_y = 0;
};

// sub_581240: info/damageModification value/type, matched without case
enum class MobDamageModificationType : int32_t { kUnknown = 0, kFixed = 1 };

// One info/damageModification rule (sub_581400): no job category matches
// every job
struct MobDamageModification {
  std::span<const int32_t> job_categories;
  MobDamageModificationType type = MobDamageModificationType::kUnknown;
  int32_t value = 0;
};

// CMobTemplate::RegisterMob 0xB07C67 default when info/mobJobCategory is absent
inline constexpr int32_t kNoMobJobCategory = -1;

namespace detail {

struct RareMobInfo {
  int64_t final_max_hp = 0;
  int32_t fixed_damage_r = 0;
  int32_t basic_damage = 0;
  int32_t party_bonus_r = 0;
  int32_t mbook_id = 0;
  int32_t drop_item_period = 0;
  int32_t get_cp = 0;
  int32_t point = 0;
  int32_t cool_damage = 0;
  int32_t cool_damage_prob = 0;
  int32_t sealed_cooltime = 0;
  int32_t body_disease = 0;
  int32_t body_disease_level = 0;
  int32_t passive_disease = 0;
  int32_t die_height = 0;
  int32_t die_height_time = 0;
  int32_t peddler_dam_r = 0;
  int32_t peddler_count = 0;
  int32_t charge_count = 0;
  int32_t phase = 0;
  int32_t reward_sprinkle_count = 0;
  int32_t reward_sprinkle_speed = 0;
  int32_t weapon = 0;

  int32_t mob_job_category = kNoMobJobCategory;
  int32_t ban_type = 0;
  int32_t ban_msg_type = 0;
  int32_t self_destruction_action = 0;
  int32_t self_destruction_hp = 0;
  int32_t self_destruction_remove_after = 0;
  int32_t patrol_scope = 0;
  int32_t patrol_detect_x = 0;
  int32_t patrol_sense_x = 0;

  uint32_t default_hp_offset = 0;
  uint32_t default_mp_offset = 0;
  uint32_t ban_msg_offset = 0;

  uint32_t selected_mobs_offset = 0;
  uint32_t selected_skills_offset = 0;
  uint32_t ban_maps_offset = 0;
  uint32_t mob_zones_offset = 0;
  uint32_t damage_mods_offset = 0;
  uint16_t selected_mobs_count = 0;
  uint16_t selected_skills_count = 0;
  uint16_t ban_maps_count = 0;
  uint16_t mob_zones_count = 0;
  uint16_t damage_mods_count = 0;
};

struct MobInfoData {
  const WzPackage* package = nullptr;
  std::vector<MobSkillInfo> skills;
  std::vector<MobAttackInfo> attacks;
  std::vector<int32_t> list_ids;
  std::vector<MobBanMap> ban_maps;
  std::vector<MobZoneRect> mob_zones;
  std::vector<MobDamageModification> damage_modifications;
  std::vector<int32_t> job_categories;
  std::vector<RareMobInfo> rare;
};

}  // namespace detail

class MobTemplate {
 public:
  [[nodiscard]] int32_t template_id() const noexcept { return template_id_; }

  [[nodiscard]] int32_t level() const noexcept { return level_; }
  [[nodiscard]] int32_t max_mp() const noexcept { return max_mp_; }
  [[nodiscard]] int32_t speed() const noexcept { return speed_; }
  [[nodiscard]] int32_t fly_speed() const noexcept { return fly_speed_; }
  [[nodiscard]] int32_t chase_speed() const noexcept { return chase_speed_; }
  [[nodiscard]] int32_t pa_damage() const noexcept { return pa_damage_; }
  [[nodiscard]] int32_t pd_damage() const noexcept { return pd_damage_; }
  [[nodiscard]] int32_t pd_rate() const noexcept { return pd_rate_; }
  [[nodiscard]] int32_t ma_damage() const noexcept { return ma_damage_; }
  [[nodiscard]] int32_t md_damage() const noexcept { return md_damage_; }
  [[nodiscard]] int32_t md_rate() const noexcept { return md_rate_; }
  [[nodiscard]] int32_t acc() const noexcept { return acc_; }
  [[nodiscard]] int32_t eva() const noexcept { return eva_; }
  [[nodiscard]] int32_t exp() const noexcept { return exp_; }
  [[nodiscard]] int32_t pushed() const noexcept { return pushed_; }
  [[nodiscard]] int32_t summon_type() const noexcept { return summon_type_; }
  [[nodiscard]] int32_t category() const noexcept { return category_; }
  [[nodiscard]] int32_t boss() const noexcept { return Flag0(FlagBit0::kBoss); }
  [[nodiscard]] int32_t undead() const noexcept {
    return Flag0(FlagBit0::kUndead);
  }
  [[nodiscard]] int32_t body_attack() const noexcept {
    return Flag0(FlagBit0::kBodyAttack);
  }
  [[nodiscard]] int32_t first_attack() const noexcept { return first_attack_; }
  [[nodiscard]] int32_t no_flip() const noexcept {
    return Flag0(FlagBit0::kNoFlip);
  }
  [[nodiscard]] int32_t hp_recovery() const noexcept { return hp_recovery_; }
  [[nodiscard]] int32_t mp_recovery() const noexcept { return mp_recovery_; }
  [[nodiscard]] int32_t hp_tag_color() const noexcept { return hp_tag_color_; }
  [[nodiscard]] int32_t hp_tag_bgcolor() const noexcept {
    return hp_tag_bgcolor_;
  }
  [[nodiscard]] int32_t hp_gauge_hide() const noexcept {
    return Flag0(FlagBit0::kHpGaugeHide);
  }
  [[nodiscard]] int32_t hide_name() const noexcept {
    return Flag0(FlagBit0::kHideName);
  }
  [[nodiscard]] int32_t hide_hp() const noexcept {
    return Flag0(FlagBit0::kHideHp);
  }
  [[nodiscard]] int32_t invincible() const noexcept {
    return Flag0(FlagBit0::kInvincible);
  }
  [[nodiscard]] int32_t invincible_attack() const noexcept {
    return Flag0(FlagBit0::kInvincibleAttack);
  }
  [[nodiscard]] int32_t remove_after() const noexcept { return remove_after_; }
  [[nodiscard]] int32_t fixed_damage() const noexcept { return fixed_damage_; }
  [[nodiscard]] int32_t fixed_damage_r() const noexcept {
    return Rare().fixed_damage_r;
  }
  [[nodiscard]] int32_t basic_damage() const noexcept {
    return Rare().basic_damage;
  }
  [[nodiscard]] int32_t explosive_reward() const noexcept {
    return Flag0(FlagBit0::kExplosiveReward);
  }
  [[nodiscard]] int32_t public_reward() const noexcept {
    return public_reward_;
  }
  [[nodiscard]] int32_t party_bonus_mob() const noexcept {
    return Flag0(FlagBit0::kPartyBonusMob);
  }
  [[nodiscard]] int32_t party_bonus_r() const noexcept {
    return Rare().party_bonus_r;
  }
  [[nodiscard]] int32_t changeable_mob() const noexcept {
    return changeable_mob_;
  }
  [[nodiscard]] int32_t ignore_field_out() const noexcept {
    return Flag0(FlagBit0::kIgnoreFieldOut);
  }
  [[nodiscard]] int32_t noregen() const noexcept {
    return Flag0(FlagBit0::kNoregen);
  }
  [[nodiscard]] int32_t mbook_id() const noexcept { return Rare().mbook_id; }
  [[nodiscard]] int32_t charisma_exp() const noexcept { return charisma_exp_; }
  [[nodiscard]] int32_t will_exp() const noexcept { return will_exp_; }
  [[nodiscard]] int32_t wp() const noexcept { return wp_; }
  [[nodiscard]] int32_t rare_item_drop_level() const noexcept {
    return rare_item_drop_level_;
  }
  [[nodiscard]] int32_t minion() const noexcept {
    return Flag0(FlagBit0::kMinion);
  }
  [[nodiscard]] int32_t damaged_by_mob() const noexcept {
    return Flag0(FlagBit0::kDamagedByMob);
  }
  [[nodiscard]] int32_t escort() const noexcept {
    return Flag0(FlagBit0::kEscort);
  }
  [[nodiscard]] int32_t remove_quest() const noexcept {
    return Flag0(FlagBit0::kRemoveQuest);
  }
  [[nodiscard]] int32_t drop_item_period() const noexcept {
    return Rare().drop_item_period;
  }
  [[nodiscard]] int32_t get_cp() const noexcept { return Rare().get_cp; }
  [[nodiscard]] int32_t point() const noexcept { return Rare().point; }
  [[nodiscard]] int32_t life_point() const noexcept { return life_point_; }
  [[nodiscard]] int32_t defense_mob() const noexcept {
    return Flag0(FlagBit0::kDefenseMob);
  }
  [[nodiscard]] int32_t cool_damage() const noexcept {
    return Rare().cool_damage;
  }
  [[nodiscard]] int32_t cool_damage_prob() const noexcept {
    return Rare().cool_damage_prob;
  }
  [[nodiscard]] int32_t only_normal_attack() const noexcept {
    return Flag0(FlagBit0::kOnlyNormalAttack);
  }
  [[nodiscard]] int32_t only_hitted_by_common_attack() const noexcept {
    return Flag0(FlagBit0::kOnlyHittedByCommonAttack);
  }
  [[nodiscard]] int32_t not_attack() const noexcept {
    return Flag0(FlagBit0::kNotAttack);
  }
  [[nodiscard]] int32_t not_chase() const noexcept {
    return Flag0(FlagBit0::kNotChase);
  }
  [[nodiscard]] int32_t upper_most_layer() const noexcept {
    return Flag0(FlagBit0::kUpperMostLayer);
  }
  [[nodiscard]] int32_t ignore_move_impact() const noexcept {
    return Flag0(FlagBit0::kIgnoreMoveImpact);
  }
  [[nodiscard]] int32_t ignore_movable() const noexcept {
    return Flag0(FlagBit0::kIgnoreMovable);
  }
  [[nodiscard]] int32_t is_remote_range() const noexcept {
    return Flag0(FlagBit0::kIsRemoteRange);
  }
  [[nodiscard]] int32_t fixed_body_attack_damage_r() const noexcept {
    return fixed_body_attack_damage_r_;
  }
  [[nodiscard]] int32_t show_not_remote_dam() const noexcept {
    return Flag0(FlagBit0::kShowNotRemoteDam);
  }
  [[nodiscard]] int32_t forward() const noexcept {
    return Flag0(FlagBit0::kForward);
  }
  [[nodiscard]] int32_t summon_effect() const noexcept {
    return summon_effect_;
  }
  [[nodiscard]] int32_t tower() const noexcept {
    return Flag0(FlagBit0::kTower);
  }
  [[nodiscard]] int32_t use_reaction() const noexcept {
    return Flag0(FlagBit0::kUseReaction);
  }
  [[nodiscard]] int32_t over_speed() const noexcept {
    return Flag0(FlagBit0::kOverSpeed);
  }
  [[nodiscard]] int32_t fixed_move_dir() const noexcept {
    return fixed_move_dir_;
  }
  [[nodiscard]] int32_t straight_move_dir() const noexcept {
    return Flag0(FlagBit0::kStraightMoveDir);
  }
  [[nodiscard]] int32_t minimap() const noexcept {
    return Flag0(FlagBit0::kMinimap);
  }
  [[nodiscard]] int32_t remove_on_miss() const noexcept {
    return Flag0(FlagBit0::kRemoveOnMiss);
  }
  [[nodiscard]] int32_t no_doom() const noexcept {
    return Flag0(FlagBit0::kNoDoom);
  }
  [[nodiscard]] int32_t consider_user_count() const noexcept {
    return Flag0(FlagBit0::kConsiderUserCount);
  }
  [[nodiscard]] int32_t ally_mob() const noexcept {
    return Flag0(FlagBit0::kAllyMob);
  }
  [[nodiscard]] int32_t always_in_affected_rect() const noexcept {
    return Flag0(FlagBit0::kAlwaysInAffectedRect);
  }
  [[nodiscard]] int32_t on_field_set_summon() const noexcept {
    return Flag0(FlagBit0::kOnFieldSetSummon);
  }
  [[nodiscard]] int32_t sealed_cooltime() const noexcept {
    return Rare().sealed_cooltime;
  }
  [[nodiscard]] int32_t body_knock_back() const noexcept {
    return Flag0(FlagBit0::kBodyKnockBack);
  }
  [[nodiscard]] int32_t user_controll() const noexcept {
    return Flag0(FlagBit0::kUserControll);
  }
  [[nodiscard]] int32_t body_disease() const noexcept {
    return Rare().body_disease;
  }
  [[nodiscard]] int32_t body_disease_level() const noexcept {
    return Rare().body_disease_level;
  }
  [[nodiscard]] int32_t passive_disease() const noexcept {
    return Rare().passive_disease;
  }
  [[nodiscard]] int32_t cannot_evade() const noexcept {
    return Flag0(FlagBit0::kCannotEvade);
  }
  [[nodiscard]] int32_t do_not_remove() const noexcept {
    return Flag0(FlagBit0::kDoNotRemove);
  }
  [[nodiscard]] int32_t use_create_script() const noexcept {
    return Flag0(FlagBit0::kUseCreateScript);
  }
  [[nodiscard]] int32_t block_user_move() const noexcept {
    return Flag0(FlagBit0::kBlockUserMove);
  }
  [[nodiscard]] int32_t hide_move() const noexcept {
    return Flag0(FlagBit0::kHideMove);
  }
  [[nodiscard]] int32_t random_flying_boss() const noexcept {
    return Flag0(FlagBit0::kRandomFlyingBoss);
  }
  [[nodiscard]] int32_t random_flying_mob() const noexcept {
    return Flag0(FlagBit0::kRandomFlyingMob);
  }
  [[nodiscard]] int32_t die_height() const noexcept {
    return Rare().die_height;
  }
  [[nodiscard]] int32_t die_height_time() const noexcept {
    return Rare().die_height_time;
  }
  [[nodiscard]] int32_t first_show_hp_tag() const noexcept {
    return Flag0(FlagBit0::kFirstShowHpTag);
  }
  [[nodiscard]] int32_t no_return_by_dead() const noexcept {
    return Flag0(FlagBit0::kNoReturnByDead);
  }
  [[nodiscard]] int32_t peddler_mob() const noexcept {
    return Flag0(FlagBit0::kPeddlerMob);
  }
  [[nodiscard]] int32_t peddler_dam_r() const noexcept {
    return Rare().peddler_dam_r;
  }
  [[nodiscard]] int32_t peddler_count() const noexcept {
    return Rare().peddler_count;
  }
  [[nodiscard]] int32_t stalking() const noexcept {
    return Flag0(FlagBit0::kStalking);
  }
  [[nodiscard]] int32_t anger_gauge() const noexcept {
    return Flag0(FlagBit0::kAngerGauge);
  }
  [[nodiscard]] int32_t charge_count() const noexcept {
    return Rare().charge_count;
  }
  [[nodiscard]] int32_t p_immune() const noexcept {
    return Flag0(FlagBit0::kPImmune);
  }
  [[nodiscard]] int32_t chase_effect() const noexcept {
    return Flag0(FlagBit0::kChaseEffect);
  }
  [[nodiscard]] int32_t disable() const noexcept {
    return Flag0(FlagBit0::kDisable);
  }
  [[nodiscard]] int32_t dual_gauge() const noexcept {
    return Flag0(FlagBit0::kDualGauge);
  }
  [[nodiscard]] int32_t smart_phase() const noexcept {
    return Flag0(FlagBit0::kSmartPhase);
  }
  [[nodiscard]] int32_t cant_pass_by_teleport() const noexcept {
    return Flag0(FlagBit0::kCantPassByTeleport);
  }
  [[nodiscard]] int32_t forced_flip() const noexcept {
    return Flag0(FlagBit0::kForcedFlip);
  }
  [[nodiscard]] int32_t knockback() const noexcept {
    return Flag0(FlagBit0::kKnockback);
  }
  [[nodiscard]] int32_t phase() const noexcept { return Rare().phase; }
  [[nodiscard]] int32_t reward_sprinkle() const noexcept {
    return Flag0(FlagBit0::kRewardSprinkle);
  }
  [[nodiscard]] int32_t reward_sprinkle_count() const noexcept {
    return Rare().reward_sprinkle_count;
  }
  [[nodiscard]] int32_t reward_sprinkle_speed() const noexcept {
    return Rare().reward_sprinkle_speed;
  }
  [[nodiscard]] int32_t weapon() const noexcept { return Rare().weapon; }
  [[nodiscard]] int32_t link() const noexcept { return link_; }

  [[nodiscard]] int64_t max_hp() const noexcept { return max_hp_; }
  [[nodiscard]] int64_t final_max_hp() const noexcept {
    return Rare().final_max_hp;
  }

  [[nodiscard]] double fs() const noexcept { return fs_; }

  [[nodiscard]] std::string_view mob_type() const noexcept {
    return ResolveString(mob_type_offset_);
  }
  [[nodiscard]] std::string_view elem_attr() const noexcept {
    return ResolveString(elem_attr_offset_);
  }
  [[nodiscard]] std::string_view changeable_mob_type() const noexcept {
    return ResolveString(changeable_mob_type_offset_);
  }
  [[nodiscard]] std::string_view default_hp() const noexcept {
    return ResolveString(Rare().default_hp_offset);
  }
  [[nodiscard]] std::string_view default_mp() const noexcept {
    return ResolveString(Rare().default_mp_offset);
  }

  [[nodiscard]] std::span<const MobSkillInfo> skills() const noexcept {
    return skill_count_ == 0
               ? std::span<const MobSkillInfo>{}
               : std::span<const MobSkillInfo>{
                     data_->skills.data() + skill_offset_, skill_count_};
  }
  [[nodiscard]] std::span<const MobAttackInfo> attacks() const noexcept {
    return attack_count_ == 0
               ? std::span<const MobAttackInfo>{}
               : std::span<const MobAttackInfo>{
                     data_->attacks.data() + attack_offset_, attack_count_};
  }
  [[nodiscard]] std::span<const int32_t> revives() const noexcept {
    return revive_count_ == 0
               ? std::span<const int32_t>{}
               : std::span<const int32_t>{
                     data_->list_ids.data() + revive_offset_, revive_count_};
  }
  [[nodiscard]] std::span<const int32_t> damaged_by_selected_mobs()
      const noexcept {
    const detail::RareMobInfo& r = Rare();
    return r.selected_mobs_count == 0
               ? std::span<const int32_t>{}
               : std::span<const int32_t>{
                     data_->list_ids.data() + r.selected_mobs_offset,
                     r.selected_mobs_count};
  }
  [[nodiscard]] std::span<const int32_t> damaged_by_selected_skills()
      const noexcept {
    const detail::RareMobInfo& r = Rare();
    return r.selected_skills_count == 0
               ? std::span<const int32_t>{}
               : std::span<const int32_t>{
                     data_->list_ids.data() + r.selected_skills_offset,
                     r.selected_skills_count};
  }

  [[nodiscard]] int32_t ban_type() const noexcept { return Rare().ban_type; }
  [[nodiscard]] int32_t ban_msg_type() const noexcept {
    return Rare().ban_msg_type;
  }
  [[nodiscard]] std::string_view ban_msg() const noexcept {
    return ResolveString(Rare().ban_msg_offset);
  }
  [[nodiscard]] std::span<const MobBanMap> ban_maps() const noexcept {
    const detail::RareMobInfo& r = Rare();
    return r.ban_maps_count == 0
               ? std::span<const MobBanMap>{}
               : std::span<const MobBanMap>{
                     data_->ban_maps.data() + r.ban_maps_offset,
                     r.ban_maps_count};
  }

  [[nodiscard]] bool has_self_destruction() const noexcept {
    return Flag0(FlagBit0::kHasSelfDestruction) != 0;
  }
  [[nodiscard]] int32_t self_destruction_action() const noexcept {
    return Rare().self_destruction_action;
  }
  [[nodiscard]] int32_t self_destruction_hp() const noexcept {
    return Rare().self_destruction_hp;
  }
  [[nodiscard]] int32_t self_destruction_remove_after() const noexcept {
    return Rare().self_destruction_remove_after;
  }

  // info/patrol: range (scope), detectX, senseX
  [[nodiscard]] bool has_patrol() const noexcept {
    return (flags1_ & kFlag1HasPatrol) != 0;
  }
  [[nodiscard]] int32_t patrol_scope() const noexcept {
    return Rare().patrol_scope;
  }
  [[nodiscard]] int32_t patrol_detect_x() const noexcept {
    return Rare().patrol_detect_x;
  }
  [[nodiscard]] int32_t patrol_sense_x() const noexcept {
    return Rare().patrol_sense_x;
  }

  // CMobTemplate +804, the soul dungeon job category
  [[nodiscard]] int32_t mob_job_category() const noexcept {
    return Rare().mob_job_category;
  }
  // Milliseconds from the start of die1 until its first translucent frame
  [[nodiscard]] int32_t die1_fade_start() const noexcept {
    return die1_fade_start_;
  }

  // sub_AF9210: the template has an info/mobZone
  [[nodiscard]] bool has_mob_zone() const noexcept {
    return Flag0(FlagBit0::kHasMobZone) != 0;
  }
  // sub_AFA7E0: zone n is info/mobZone/<n>, so mob_zones()[n - 1]
  [[nodiscard]] std::span<const MobZoneRect> mob_zones() const noexcept {
    const detail::RareMobInfo& r = Rare();
    return r.mob_zones_count == 0
               ? std::span<const MobZoneRect>{}
               : std::span<const MobZoneRect>{
                     data_->mob_zones.data() + r.mob_zones_offset,
                     r.mob_zones_count};
  }
  // info/damageModification in WZ order, the job rules sub_580B70 reads
  [[nodiscard]] std::span<const MobDamageModification> damage_modifications()
      const noexcept {
    const detail::RareMobInfo& r = Rare();
    return r.damage_mods_count == 0
               ? std::span<const MobDamageModification>{}
               : std::span<const MobDamageModification>{
                     data_->damage_modifications.data() + r.damage_mods_offset,
                     r.damage_mods_count};
  }

 private:
  friend class MobInfo;

  enum class FlagBit0 : uint8_t {
    kBoss = 0,
    kUndead,
    kBodyAttack,
    kNoFlip,
    kHpGaugeHide,
    kHideName,
    kHideHp,
    kInvincible,
    kInvincibleAttack,
    kExplosiveReward,
    kPartyBonusMob,
    kIgnoreFieldOut,
    kNoregen,
    kMinion,
    kDamagedByMob,
    kEscort,
    kRemoveQuest,
    kDefenseMob,
    kOnlyNormalAttack,
    kOnlyHittedByCommonAttack,
    kNotAttack,
    kNotChase,
    kUpperMostLayer,
    kIgnoreMoveImpact,
    kIgnoreMovable,
    kIsRemoteRange,
    kShowNotRemoteDam,
    kForward,
    kTower,
    kUseReaction,
    kOverSpeed,
    kStraightMoveDir,
    kMinimap,
    kRemoveOnMiss,
    kNoDoom,
    kConsiderUserCount,
    kAllyMob,
    kAlwaysInAffectedRect,
    kOnFieldSetSummon,
    kBodyKnockBack,
    kUserControll,
    kCannotEvade,
    kDoNotRemove,
    kUseCreateScript,
    kBlockUserMove,
    kHideMove,
    kRandomFlyingBoss,
    kRandomFlyingMob,
    kFirstShowHpTag,
    kNoReturnByDead,
    kPeddlerMob,
    kStalking,
    kAngerGauge,
    kPImmune,
    kChaseEffect,
    kDisable,
    kDualGauge,
    kSmartPhase,
    kCantPassByTeleport,
    kForcedFlip,
    kKnockback,
    kRewardSprinkle,
    kHasSelfDestruction,
    kHasMobZone,
  };

  static constexpr uint8_t kFlag1HasPatrol = 1u << 0;

  [[nodiscard]] int32_t Flag0(const FlagBit0 bit) const noexcept {
    return static_cast<int32_t>((flags0_ >> std::to_underlying(bit)) & 1u);
  }

  [[nodiscard]] std::string_view ResolveString(
      const uint32_t offset) const noexcept {
    return offset == 0 ? std::string_view{} : data_->package->string(offset);
  }

  [[nodiscard]] const detail::RareMobInfo& Rare() const noexcept {
    static constexpr detail::RareMobInfo kDefault{};
    return data_ != nullptr ? data_->rare[rare_index_] : kDefault;
  }

  const detail::MobInfoData* data_ = nullptr;
  int64_t max_hp_ = 0;
  double fs_ = 0.0;
  uint64_t flags0_ = 0;

  int32_t template_id_ = 0;
  int32_t die1_fade_start_ = 0;
  int32_t max_mp_ = 0;
  int32_t pa_damage_ = 0;
  int32_t pd_damage_ = 0;
  int32_t ma_damage_ = 0;
  int32_t md_damage_ = 0;
  int32_t acc_ = 0;
  int32_t eva_ = 0;
  int32_t exp_ = 0;
  int32_t pushed_ = 0;
  int32_t hp_recovery_ = 0;
  int32_t mp_recovery_ = 0;
  int32_t remove_after_ = 0;
  int32_t fixed_damage_ = 0;
  int32_t link_ = 0;

  uint32_t mob_type_offset_ = 0;
  uint32_t elem_attr_offset_ = 0;
  uint32_t changeable_mob_type_offset_ = 0;
  uint32_t skill_offset_ = 0;
  uint32_t attack_offset_ = 0;
  uint32_t revive_offset_ = 0;

  int16_t level_ = 0;
  int16_t speed_ = 0;
  int16_t fly_speed_ = 0;
  int16_t chase_speed_ = 0;
  int16_t pd_rate_ = 0;
  int16_t md_rate_ = 0;
  int16_t charisma_exp_ = 0;
  int16_t wp_ = 0;
  uint16_t revive_count_ = 0;
  uint16_t rare_index_ = 0;

  int8_t summon_type_ = 0;
  int8_t category_ = 0;
  int8_t first_attack_ = 0;
  int8_t hp_tag_color_ = 0;
  int8_t hp_tag_bgcolor_ = 0;
  int8_t public_reward_ = 0;
  int8_t changeable_mob_ = 0;
  int8_t will_exp_ = 0;
  int8_t rare_item_drop_level_ = 0;
  int8_t life_point_ = 0;
  int8_t fixed_body_attack_damage_r_ = 0;
  int8_t summon_effect_ = 0;
  int8_t fixed_move_dir_ = 0;
  uint8_t skill_count_ = 0;
  uint8_t attack_count_ = 0;
  uint8_t flags1_ = 0;
};

struct MobInfoStats {
  size_t mobs = 0;
  size_t skills = 0;
  size_t attacks = 0;
  size_t revives = 0;
};

// Every Mob.wz/<id>.img (the v162.4 client never mounts Mob2.wz)
class MobInfo {
 public:
  [[nodiscard]] static MobInfo Load(const WzPackage& mob_wz);
  [[nodiscard]] static const MobInfo& Get();

  MobInfo(const MobInfo&) = delete;
  MobInfo& operator=(const MobInfo&) = delete;
  MobInfo(MobInfo&&) noexcept = default;
  MobInfo& operator=(MobInfo&&) noexcept = default;
  ~MobInfo() = default;

  [[nodiscard]] const MobTemplate* GetMobTemplate(
      const int32_t template_id) const noexcept {
    size_t len = mob_ids_.size();
    if (len == 0) {
      return nullptr;
    }
    const int32_t* base = mob_ids_.data();
    while (len > 1) {
      const size_t half = len >> 1;
      base += (base[half] <= template_id) ? half : 0;
      len -= half;
    }
    return *base == template_id
               ? &mobs_[static_cast<size_t>(base - mob_ids_.data())]
               : nullptr;
  }
  [[nodiscard]] std::span<const MobTemplate> mobs() const { return mobs_; }
  [[nodiscard]] const MobInfoStats& stats() const { return stats_; }

 private:
  MobInfo() = default;

  struct ParsedInfoDirs;
  static void LoadInfo(MobTemplate& mob, detail::RareMobInfo& rare,
                       bool& has_rare, ParsedInfoDirs& dirs, WzProperty info,
                       const char* string_base);

  std::vector<int32_t> mob_ids_;
  std::vector<MobTemplate> mobs_;
  std::unique_ptr<detail::MobInfoData> data_;
  MobInfoStats stats_;
};

// The in or out values of one Etc.wz MobZoneInfo.img entry
struct MobZoneRate {
  int32_t damage = 0;
  int32_t consume = 0;
  int32_t auto_dec = 0;
  int32_t heal_rate = 0;
};

// Etc.wz/MobZoneInfo.img/<template id>/<key>/{in, out}
struct MobZoneInfoEntry {
  int32_t template_id = 0;
  MobZoneRate in;
  MobZoneRate out;
};

// CMobZoneMan: the zone mobs' rates. Only CalcDamage reads damage in v162.4
class MobZoneInfo {
 public:
  [[nodiscard]] static MobZoneInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const MobZoneInfo& Get();

  // CMobZoneMan::IsHaveMobZoneInfo
  [[nodiscard]] bool IsHaveMobZoneInfo(int32_t template_id) const;
  // CMobZoneMan::GetMobZoneInInfo 0xB0CC80, all 0 for a mob without info
  [[nodiscard]] MobZoneRate GetMobZoneInInfo(int32_t template_id) const;
  // CMobZoneMan::GetMobZoneOutInfo 0xB0CCD0, all 0 for a mob without info
  [[nodiscard]] MobZoneRate GetMobZoneOutInfo(int32_t template_id) const;
  [[nodiscard]] std::span<const MobZoneInfoEntry> entries() const {
    return entries_;
  }

 private:
  [[nodiscard]] const MobZoneInfoEntry* Find(int32_t template_id) const;

  std::vector<int32_t> ids_;
  std::vector<MobZoneInfoEntry> entries_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_MOB_INFO_H_
