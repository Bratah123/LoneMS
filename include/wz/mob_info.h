#ifndef LONEMS_WZ_MOB_INFO_H_
#define LONEMS_WZ_MOB_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "game/constants/mob/mob_constants.h"
#include "util/flat_int_index.h"
#include "wz/wz_package.h"

namespace lonems::wz {

inline constexpr int32_t kNoMobAfterAttack = -1;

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
  F(death_buff_item, "buff")                                  \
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

#define LONEMS_MOB_DECLARE_INT(accessor, key) int32_t accessor = 0;

// One Mob.wz info/skill/<n> entry: the MobSkill.img id and level it uses
struct MobSkillInfo {
  LONEMS_MOB_SKILL_INTS(LONEMS_MOB_DECLARE_INT)
};

struct MobAttackRange {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
  int32_t start = 0;
  int32_t area_count = 0;
};

struct MobAttackCallSkill {
  int16_t skill = 0;
  uint8_t level = 0;
  int32_t delay_ms = 0;
};

struct MobAttackInfo {
  LONEMS_MOB_ATTACK_INTS(LONEMS_MOB_DECLARE_INT)
  std::string_view elem_attr;
  MobAttackRange range;
  int32_t rand_delay_attack = 0;
  int32_t action_duration = 0;
  int32_t art_repeat_time = 0;
  std::array<MobAttackCallSkill, game::constants::kMaxAttackCallSkills>
      call_skills{};
  uint8_t call_skill_count = 0;

  [[nodiscard]] std::span<const MobAttackCallSkill> call_skill_list() const {
    return std::span(call_skills).first(call_skill_count);
  }
};

struct MobBanMap {
  int32_t field = 0;
  std::string_view portal;
  int32_t instance_field = 0;
};

// Mob.wz info/mobZone/<n>, CMob::IsInMobZone 0xAA7DE0 offsets it by the mob
struct MobZoneRect {
  int32_t lt_x = 0;
  int32_t lt_y = 0;
  int32_t rb_x = 0;
  int32_t rb_y = 0;
};

// Mob.wz info/changeImg/<n> (CMobTemplate::RefMobInfo, list at +816)
struct MobChangeImg {
  int32_t hp_min = 0;
  int32_t hp_max = 0;
  int32_t mob_id = 0;
};

struct MobSkillRef {
  int32_t skill = 0;
  int32_t level = 0;
};

struct MobTransInfo {
  std::array<int32_t, game::constants::kMaxMobTransTargets> targets{};
  size_t target_count = 0;
  std::array<MobSkillRef, game::constants::kMaxMobTransSkills> skills{};
  size_t skill_count = 0;
  int32_t time_s = 0;
  int32_t cooltime_s = 0;
  bool link_hp = false;
  int32_t hp_trigger_on = 0;
  int32_t hp_trigger_off = 0;
  int32_t with_mob = 0;

  [[nodiscard]] std::span<const int32_t> target_list() const {
    return std::span(targets).first(target_count);
  }
  [[nodiscard]] std::span<const MobSkillRef> skill_list() const {
    return std::span(skills).first(skill_count);
  }
};

struct MobLinkInfo {
  int32_t mob = 0;
  int32_t skill = 0;
  int32_t level = 0;
  int32_t range = 0;
  bool link_revive = false;
  int32_t revive_delay_s = 0;
  int32_t revive_hp = 0;
  int32_t hp_trigger_on = 0;
  int32_t hp_trigger_off = 0;
};

struct MobBuffStage {
  int32_t con_kill_count = 0;
  bool hp_band = false;
  int32_t con_hp_min = 0;
  int32_t con_hp_max = 0;
  int32_t pad_rate = 0;
  int32_t mad_rate = 0;
  int32_t pa_damage = 0;
  int32_t ma_damage = 0;
  int32_t pd_rate = 0;
  int32_t md_rate = 0;
};

inline constexpr int32_t kMobSpeakInfoAction = -1;

struct MobSpeak {
  int32_t action = kMobSpeakInfoAction;
  int32_t prob = 0;
  int32_t float_notice = 0;
  int32_t string_count = 0;
};

#undef LONEMS_MOB_DECLARE_INT

// CMobTemplate::RegisterMob 0xB05D63 -> CMobTemplate +236
enum class MobMoveAbility : int32_t {
  kStop = 0,
  kWalk = 1,
  kJump = 2,
  kFly = 3,
  kEscort = 4,
  kForward = 5,
};

// MobDamageModification::ParseValue 0x581240: value/type, case-insensitive
enum class MobDamageModificationType : int32_t { kUnknown = 0, kFixed = 1 };

// MobDamageModification::Parse 0x581400: no job category matches every job
struct MobDamageModification {
  std::span<const int32_t> job_categories;
  MobDamageModificationType type = MobDamageModificationType::kUnknown;
  int32_t value = 0;
};

// CMobTemplate::RegisterMob 0xB07C67 default when info/mobJobCategory is absent
inline constexpr int32_t kNoMobJobCategory = -1;

// The ForcedMobStat fields a scaled template replaces (ForcedMobStat::Decode)
struct MobScaledStats {
  int32_t level = 0;
  int64_t max_hp = 0;
  int32_t max_mp = 0;
  int32_t exp = 0;
  int32_t pa_damage = 0;
  int32_t ma_damage = 0;
  int32_t pd_rate = 0;
  int32_t md_rate = 0;
  int32_t acc = 0;
  int32_t eva = 0;
};

class MobTemplate {
 public:
  [[nodiscard]] int32_t template_id() const { return template_id_; }
  [[nodiscard]] MobTemplate WithScaledStats(const MobScaledStats& stats) const;
  [[nodiscard]] MobTemplate WithCombatStats(int32_t level, int64_t max_hp,
                                            int32_t exp, int32_t pd_rate,
                                            int32_t md_rate) const;
  // A copy whose skill list is the span, which must outlive the copy
  [[nodiscard]] MobTemplate WithSkills(
      std::span<const MobSkillInfo> skills) const;

#define LONEMS_MOB_GETTER(accessor, key) \
  [[nodiscard]] int32_t accessor() const { return accessor##_; }
  LONEMS_MOB_INFO_INTS(LONEMS_MOB_GETTER)
#undef LONEMS_MOB_GETTER
#define LONEMS_MOB_GETTER(accessor, key) \
  [[nodiscard]] int64_t accessor() const { return accessor##_; }
  LONEMS_MOB_INFO_LONGS(LONEMS_MOB_GETTER)
#undef LONEMS_MOB_GETTER
#define LONEMS_MOB_GETTER(accessor, key) \
  [[nodiscard]] double accessor() const { return accessor##_; }
  LONEMS_MOB_INFO_DOUBLES(LONEMS_MOB_GETTER)
#undef LONEMS_MOB_GETTER
#define LONEMS_MOB_GETTER(accessor, key) \
  [[nodiscard]] std::string_view accessor() const { return accessor##_; }
  LONEMS_MOB_INFO_STRINGS(LONEMS_MOB_GETTER)
#undef LONEMS_MOB_GETTER

  [[nodiscard]] bool wz_max_hp_hidden() const { return wz_max_hp_hidden_; }
  [[nodiscard]] std::span<const MobSkillInfo> skills() const { return skills_; }
  [[nodiscard]] std::span<const MobAttackInfo> attacks() const {
    return attacks_;
  }
  [[nodiscard]] std::span<const int32_t> revives() const { return revives_; }
  [[nodiscard]] bool revive_inherits_changeable() const {
    return revive_inherits_changeable_;
  }
  // CMob::CheckPrevLinkMob 0xAA8E20: not hit while one of these lives
  [[nodiscard]] std::span<const int32_t> prev_link_mobs() const {
    return prev_link_mobs_;
  }
  [[nodiscard]] std::span<const int32_t> damaged_by_selected_mobs() const {
    return damaged_by_selected_mobs_;
  }
  [[nodiscard]] std::span<const int32_t> damaged_by_selected_skills() const {
    return damaged_by_selected_skills_;
  }

  [[nodiscard]] int32_t ban_type() const { return ban_type_; }
  [[nodiscard]] int32_t ban_msg_type() const { return ban_msg_type_; }
  [[nodiscard]] std::string_view ban_msg() const { return ban_msg_; }
  [[nodiscard]] std::span<const MobBanMap> ban_maps() const {
    return ban_maps_;
  }

  [[nodiscard]] bool has_self_destruction() const {
    return has_self_destruction_;
  }
  [[nodiscard]] int32_t self_destruction_action() const {
    return self_destruction_action_;
  }
  [[nodiscard]] int32_t self_destruction_hp() const {
    return self_destruction_hp_;
  }
  [[nodiscard]] int32_t self_destruction_remove_after() const {
    return self_destruction_remove_after_;
  }
  // Only these send CP 646 when they touch a player
  [[nodiscard]] bool first_self_destruction() const {
    return first_self_destruction_;
  }
  // Two live mobs of different nonzero groups blow up on contact, CP 647
  [[nodiscard]] int32_t self_destruction_collision_group() const {
    return self_destruction_collision_group_;
  }

  [[nodiscard]] bool has_copy_character() const { return has_copy_character_; }
  [[nodiscard]] int32_t copy_character_hp_ratio() const {
    return copy_character_hp_ratio_;
  }
  [[nodiscard]] int32_t copy_character_mp_ratio() const {
    return copy_character_mp_ratio_;
  }

  // CMobTemplate +804, the soul dungeon job category
  [[nodiscard]] int32_t mob_job_category() const { return mob_job_category_; }
  // Milliseconds from the start of die1 until its first translucent frame
  [[nodiscard]] int32_t die1_fade_start() const { return die1_fade_start_; }
  [[nodiscard]] int32_t die1_duration() const { return die1_duration_; }
  [[nodiscard]] int32_t skill_action_duration(int32_t action) const;
  [[nodiscard]] int32_t transform_duration() const {
    return transform_duration_;
  }
  [[nodiscard]] int32_t regen_duration() const { return regen_duration_; }
  [[nodiscard]] const MobTransInfo* trans() const {
    return trans_.empty() ? nullptr : trans_.data();
  }
  [[nodiscard]] const MobLinkInfo* link_mob() const {
    return link_mob_.empty() ? nullptr : link_mob_.data();
  }
  [[nodiscard]] std::span<const MobSkillRef> passives() const {
    return passives_;
  }

  // CMobTemplate::IsHaveMobZone 0xAF9210: the template has an info/mobZone
  [[nodiscard]] bool has_mob_zone() const { return has_mob_zone_; }
  // From the fly, jump and move actions of the image or its info/link image
  [[nodiscard]] MobMoveAbility move_ability() const { return move_ability_; }
  // CMobTemplate::GetMobZoneRect 0xAFA7E0: zone n is mob_zones()[n - 1]
  [[nodiscard]] std::span<const MobZoneRect> mob_zones() const {
    return mob_zones_;
  }
  // CMobTemplate::RegisterMob 0xB04E30 keeps info/changeImg for a boss only
  [[nodiscard]] std::span<const MobChangeImg> change_images() const {
    return change_images_;
  }
  // A dwRefImgMobID GetRefImgID 0xAA9D60 sends for any HP of this template
  [[nodiscard]] bool IsRefImgMobId(int32_t mob_id) const;
  [[nodiscard]] std::span<const MobBuffStage> buff_stages() const {
    return buff_stages_;
  }
  [[nodiscard]] std::span<const MobSpeak> speaks() const { return speaks_; }
  // In WZ order for DamageModificationList::FindRuleForJob 0x580B70
  [[nodiscard]] std::span<const MobDamageModification> damage_modifications()
      const {
    return damage_modifications_;
  }

  // The mob's own image, for keys not typed above (animations, buff, ...)
  [[nodiscard]] WzProperty property() const { return property_; }
  [[nodiscard]] WzProperty info() const { return property_["info"]; }

 private:
  friend class MobInfo;

  int32_t template_id_ = 0;
  int32_t mob_job_category_ = kNoMobJobCategory;
  int32_t die1_fade_start_ = 0;
  int32_t die1_duration_ = 0;
#define LONEMS_MOB_MEMBER(accessor, key) int32_t accessor##_ = 0;
  LONEMS_MOB_INFO_INTS(LONEMS_MOB_MEMBER)
#undef LONEMS_MOB_MEMBER
#define LONEMS_MOB_MEMBER(accessor, key) int64_t accessor##_ = 0;
  LONEMS_MOB_INFO_LONGS(LONEMS_MOB_MEMBER)
#undef LONEMS_MOB_MEMBER
#define LONEMS_MOB_MEMBER(accessor, key) double accessor##_ = 0;
  LONEMS_MOB_INFO_DOUBLES(LONEMS_MOB_MEMBER)
#undef LONEMS_MOB_MEMBER
#define LONEMS_MOB_MEMBER(accessor, key) std::string_view accessor##_;
  LONEMS_MOB_INFO_STRINGS(LONEMS_MOB_MEMBER)
#undef LONEMS_MOB_MEMBER

  int32_t ban_type_ = 0;
  int32_t ban_msg_type_ = 0;
  std::string_view ban_msg_;
  bool wz_max_hp_hidden_ = false;
  bool has_self_destruction_ = false;
  bool has_mob_zone_ = false;
  MobMoveAbility move_ability_ = MobMoveAbility::kStop;
  int32_t self_destruction_action_ = 0;
  int32_t self_destruction_hp_ = 0;
  int32_t self_destruction_remove_after_ = 0;
  int32_t self_destruction_collision_group_ = 0;
  bool first_self_destruction_ = false;
  bool has_copy_character_ = false;
  int32_t copy_character_hp_ratio_ = 0;
  int32_t copy_character_mp_ratio_ = 0;
  bool revive_inherits_changeable_ = false;

  WzProperty property_;
  std::span<const MobSkillInfo> skills_;
  std::span<const MobAttackInfo> attacks_;
  std::span<const int32_t> revives_;
  std::span<const int32_t> prev_link_mobs_;
  std::span<const int32_t> damaged_by_selected_mobs_;
  std::span<const int32_t> damaged_by_selected_skills_;
  std::span<const MobBanMap> ban_maps_;
  std::span<const MobZoneRect> mob_zones_;
  std::span<const MobChangeImg> change_images_;
  std::span<const MobBuffStage> buff_stages_;
  std::span<const MobSpeak> speaks_;
  std::span<const MobDamageModification> damage_modifications_;
  std::span<const int32_t> skill_action_durations_;
  std::span<const MobTransInfo> trans_;
  std::span<const MobLinkInfo> link_mob_;
  std::span<const MobSkillRef> passives_;
  int32_t transform_duration_ = 0;
  int32_t regen_duration_ = 0;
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

  [[nodiscard]] const MobTemplate* GetMobTemplate(int32_t template_id) const;
  [[nodiscard]] std::span<const MobTemplate> mobs() const { return mobs_; }
  [[nodiscard]] const MobInfoStats& stats() const { return stats_; }

 private:
  MobInfo() = default;

  static void LoadInfo(MobTemplate& mob, WzProperty info);

  std::vector<MobTemplate> mobs_;
  util::FlatIntIndex mob_index_;
  std::vector<MobSkillInfo> skills_;
  std::vector<MobAttackInfo> attacks_;
  std::vector<int32_t> ids_;
  std::vector<MobBanMap> ban_maps_;
  std::vector<MobZoneRect> mob_zones_;
  std::vector<MobChangeImg> change_images_;
  std::vector<MobBuffStage> buff_stages_;
  std::vector<MobSpeak> speaks_;
  std::vector<int32_t> skill_action_durations_;
  std::vector<MobTransInfo> trans_;
  std::vector<MobLinkInfo> link_mobs_;
  std::vector<MobSkillRef> passives_;
  std::vector<MobDamageModification> damage_modifications_;
  std::vector<int32_t> job_categories_;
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

  std::vector<MobZoneInfoEntry> entries_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_MOB_INFO_H_
