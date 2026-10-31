#ifndef LONEMS_WZ_ITEM_INFO_H_
#define LONEMS_WZ_ITEM_INFO_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "wz/wz_package.h"

namespace lonems::wz {

#ifndef LONEMS_WZ_INTERNED_STRING_DEFINED_
#define LONEMS_WZ_INTERNED_STRING_DEFINED_
// Compact 8-byte view over an interned WzPackage string pool entry (whose
// 4-byte little-endian byte length immediately precedes data_ in WzPackage).
class WzInternedString {
 public:
  constexpr WzInternedString() noexcept = default;

  [[nodiscard]] static constexpr WzInternedString FromPackageString(
      std::string_view s) noexcept {
    return WzInternedString(s.empty() ? nullptr : s.data());
  }

  [[nodiscard]] std::string_view view() const noexcept {
    if (data_ == nullptr) {
      return {};
    }
    uint32_t length = 0;
    std::memcpy(&length, data_ - sizeof(uint32_t), sizeof(length));
    return {data_, length};
  }

  // NOLINTNEXTLINE(google-explicit-constructor)
  [[nodiscard]] operator std::string_view() const noexcept { return view(); }

  [[nodiscard]] constexpr bool empty() const noexcept {
    return data_ == nullptr;
  }
  [[nodiscard]] size_t size() const noexcept { return view().size(); }
  [[nodiscard]] constexpr const char* data() const noexcept { return data_; }

  [[nodiscard]] friend bool operator==(WzInternedString lhs,
                                       WzInternedString rhs) noexcept {
    return lhs.data_ == rhs.data_ || lhs.view() == rhs.view();
  }
  [[nodiscard]] friend bool operator==(WzInternedString lhs,
                                       std::string_view rhs) noexcept {
    return lhs.view() == rhs;
  }

 private:
  constexpr explicit WzInternedString(const char* data) noexcept
      : data_(data) {}

  const char* data_ = nullptr;
};
static_assert(sizeof(WzInternedString) == sizeof(const char*));
#endif  // LONEMS_WZ_INTERNED_STRING_DEFINED_

#define LONEMS_ITEM_INFO_INTS(F)                                               \
  F(kAcc, acc, "acc")                                                          \
  F(kAccountSharable, account_sharable, "accountSharable")                     \
  F(kAccountShareable, account_shareable, "accountShareable")                  \
  F(kAccountShareTag, account_share_tag, "accountShareTag")                    \
  F(kActivateCardSetId, activate_card_set_id, "activateCardSetID")             \
  F(kAdd, add, "add")                                                          \
  F(kAddDay, add_day, "addDay")                                                \
  F(kAdditionalSuccess, additional_success, "additionalSuccess")               \
  F(kAddTime, add_time, "addTime")                                             \
  F(kAllowOverlappedSet, allow_overlapped_set, "allowOverlappedSet")           \
  F(kAndroid, android, "android")                                              \
  F(kAndroidKey, android_key, "androidKey")                                    \
  F(kAttack, attack, "attack")                                                 \
  F(kAttackSpeed, attack_speed, "attackSpeed")                                 \
  F(kAutoBuff, auto_buff, "autoBuff")                                          \
  F(kAutoPrice, auto_price, "autoPrice")                                       \
  F(kAutoReact, auto_react, "autoReact")                                       \
  F(kAutoSpeaking, auto_speaking, "autoSpeaking")                              \
  F(kBagType, bag_type, "bagType")                                             \
  F(kBdR, bd_r, "bdR")                                                         \
  F(kBigSize, big_size, "bigSize")                                             \
  F(kBitsSlot, bits_slot, "bitsSlot")                                          \
  F(kBloodAllianceExpRate, blood_alliance_exp_rate, "bloodAllianceExpRate")    \
  F(kBloodAlliancePartyExpRate, blood_alliance_party_exp_rate,                 \
    "bloodAlliancePartyExpRate")                                               \
  F(kBonusExpRate, bonus_exp_rate, "bonusEXPRate")                             \
  F(kBonusStageItem, bonus_stage_item, "bonusStageItem")                       \
  F(kBossReward, boss_reward, "bossReward")                                    \
  F(kBottom, bottom, "bottom")                                                 \
  F(kBridleMsgType, bridle_msg_type, "bridleMsgType")                          \
  F(kBridleProp, bridle_prop, "bridleProp")                                    \
  F(kBuffItemId, buff_item_id, "buffItemID")                                   \
  F(kCantRepair, cant_repair, "cantRepair")                                    \
  F(kCash, cash, "cash")                                                       \
  F(kCashForceCharmExp, cash_force_charm_exp, "cashForceCharmExp")             \
  F(kCashTradeBlock, cash_trade_block, "cashTradeBlock")                       \
  F(kCharismaExp, charisma_exp, "charismaEXP")                                 \
  F(kCharmExp, charm_exp, "charmEXP")                                          \
  F(kChatBalloon, chat_balloon, "chatBalloon")                                 \
  F(kConsumeCure, consume_cure, "consumeCure")                                 \
  F(kConsumeHp, consume_hp, "consumeHP")                                       \
  F(kConsumeMp, consume_mp, "consumeMP")                                       \
  F(kCraftExp, craft_exp, "craftEXP")                                          \
  F(kCreate, create, "create")                                                 \
  F(kCreatePeriod, create_period, "createPeriod")                              \
  F(kCreateType, create_type, "createType")                                    \
  F(kCubeExBaseOptionLevel, cube_ex_base_option_level,                         \
    "cubeExBaseOptionLevel")                                                   \
  F(kCursed, cursed, "cursed")                                                 \
  F(kCuttable, cuttable, "cuttable")                                           \
  F(kCuttableCount, cuttable_count, "CuttableCount")                           \
  F(kDamR, dam_r, "damR")                                                      \
  F(kDelta, delta, "delta")                                                    \
  F(kDirection, direction, "direction")                                        \
  F(kDistanceX, distance_x, "distanceX")                                       \
  F(kDistanceY, distance_y, "distanceY")                                       \
  F(kDropBlock, drop_block, "dropBlock")                                       \
  F(kDropExpireTime, drop_expire_time, "dropExpireTime")                       \
  F(kDropSweep, drop_sweep, "dropSweep")                                       \
  F(kDurability, durability, "durability")                                     \
  F(kEffectByItemId, effect_by_item_id, "effectByItemID")                      \
  F(kElemDefault, elem_default, "elemDefault")                                 \
  F(kEmotion, emotion, "emotion")                                              \
  F(kEnchantCategory, enchant_category, "enchantCategory")                     \
  F(kEndLotteryDate, end_lottery_date, "endLotteryDate")                       \
  F(kEpicItem, epic_item, "epicItem")                                          \
  F(kEquipTradeBlock, equip_trade_block, "equipTradeBlock")                    \
  F(kEvol, evol, "evol")                                                       \
  F(kEvol1, evol1, "evol1")                                                    \
  F(kEvol2, evol2, "evol2")                                                    \
  F(kEvol3, evol3, "evol3")                                                    \
  F(kEvol4, evol4, "evol4")                                                    \
  F(kEvol5, evol5, "evol5")                                                    \
  F(kEvolNo, evol_no, "evolNo")                                                \
  F(kEvolProb1, evol_prob1, "evolProb1")                                       \
  F(kEvolProb2, evol_prob2, "evolProb2")                                       \
  F(kEvolProb3, evol_prob3, "evolProb3")                                       \
  F(kEvolProb4, evol_prob4, "evolProb4")                                       \
  F(kEvolProb5, evol_prob5, "evolProb5")                                       \
  F(kEvolReqItemId, evol_req_item_id, "evolReqItemID")                         \
  F(kEvolReqPetLvl, evol_req_pet_lvl, "evolReqPetLvl")                         \
  F(kEvolutionId, evolution_id, "evolutionID")                                 \
  F(kExGrade, ex_grade, "exGrade")                                             \
  F(kExItem, ex_item, "exItem")                                                \
  F(kExNew, ex_new, "exNew")                                                   \
  F(kExp, exp, "exp")                                                          \
  F(kExpBuff, exp_buff, "expBuff")                                             \
  F(kExpireOnLogout, expire_on_logout, "expireOnLogout")                       \
  F(kExtendFrame, extend_frame, "extendFrame")                                 \
  F(kExtendLimit, extend_limit, "extendLimit")                                 \
  F(kFixedGrade, fixed_grade, "fixedGrade")                                    \
  F(kFixedPotential, fixed_potential, "fixedPotential")                        \
  F(kFixFrameIdx, fix_frame_idx, "fixFrameIdx")                                \
  F(kFlatRate, flat_rate, "flatRate")                                          \
  F(kFloatType, float_type, "floatType")                                       \
  F(kForceUpgrade, force_upgrade, "forceUpgrade")                              \
  F(kFs, fs, "fs")                                                             \
  F(kGender, gender, "gender")                                                 \
  F(kGiantPet, giant_pet, "giantPet")                                          \
  F(kGrade, grade, "grade")                                                    \
  F(kGroupEffectId, group_effect_id, "groupEffectID")                          \
  F(kGuild, guild, "guild")                                                    \
  F(kHide, hide, "hide")                                                       \
  F(kHpRecovery, hp_recovery, "hpRecovery")                                    \
  F(kHungry, hungry, "hungry")                                                 \
  F(kHybrid, hybrid, "hybrid")                                                 \
  F(kIcnStr, icn_str, "icnSTR")                                                \
  F(kIgnorePickup, ignore_pickup, "ignorePickup")                              \
  F(kIgnoreTendencyStatLimit, ignore_tendency_stat_limit,                      \
    "ignoreTendencyStatLimit")                                                 \
  F(kImdR, imd_r, "imdR")                                                      \
  F(kIncAcc, inc_acc, "incACC")                                                \
  F(kIncCr, inc_cr, "incCr")                                                   \
  F(kIncCraft, inc_craft, "incCraft")                                          \
  F(kIncCriticalMaxDamage, inc_critical_max_damage, "incCriticalMAXDamage")    \
  F(kIncDaMr, inc_da_mr, "incDAMr")                                            \
  F(kIncDex, inc_dex, "incDEX")                                                \
  F(kIncEva, inc_eva, "incEVA")                                                \
  F(kIncFatigue, inc_fatigue, "incFatigue")                                    \
  F(kIncHp, inc_hp, "incHP")                                                   \
  F(kIncInt, inc_int, "incINT")                                                \
  F(kIncIuc, inc_iuc, "incIUC")                                                \
  F(kIncJump, inc_jump, "incJump")                                             \
  F(kIncLev, inc_lev, "incLEV")                                                \
  F(kIncLuk, inc_luk, "incLUK")                                                \
  F(kIncLUk, inc_l_uk, "incLUk")                                               \
  F(kIncMad, inc_mad, "incMAD")                                                \
  F(kIncMax, inc_max, "incMax")                                                \
  F(kIncMaxHp, inc_max_hp, "incMaxHP")                                         \
  F(kIncMaxMp, inc_max_mp, "incMaxMP")                                         \
  F(kIncMdd, inc_mdd, "incMDD")                                                \
  F(kIncMdDr, inc_md_dr, "incMDDr")                                            \
  F(kIncMhp, inc_mhp, "incMHP")                                                \
  F(kIncMhPr, inc_mh_pr, "incMHPr")                                            \
  F(kIncMmp, inc_mmp, "incMMP")                                                \
  F(kIncMmPr, inc_mm_pr, "incMMPr")                                            \
  F(kIncPad, inc_pad, "incPAD")                                                \
  F(kIncPdd, inc_pdd, "incPDD")                                                \
  F(kIncPdDr, inc_pd_dr, "incPDDr")                                            \
  F(kIncPeriod, inc_period, "incPERIOD")                                       \
  F(kIncPvpDamage, inc_pvp_damage, "incPVPDamage")                             \
  F(kIncRandVol, inc_rand_vol, "incRandVol")                                   \
  F(kIncReqLevel, inc_req_level, "incReqLevel")                                \
  F(kIncRmaf, inc_rmaf, "incRMAF")                                             \
  F(kIncRmai, inc_rmai, "incRMAI")                                             \
  F(kIncRmal, inc_rmal, "incRMAL")                                             \
  F(kIncRmas, inc_rmas, "incRMAS")                                             \
  F(kIncSpeed, inc_speed, "incSpeed")                                          \
  F(kIncStr, inc_str, "incSTR")                                                \
  F(kIncSwim, inc_swim, "incSwim")                                             \
  F(kInPad, in_pad, "inPAD")                                                   \
  F(kInsightExp, insight_exp, "insightEXP")                                    \
  F(kInteractByUserAction, interact_by_user_action, "interactByUserAction")    \
  F(kInvisibleFace, invisible_face, "invisibleFace")                           \
  F(kInvisibleWeapon, invisible_weapon, "invisibleWeapon")                     \
  F(kIsAbleToTradeOnce, is_able_to_trade_once, "isAbleToTradeOnce")            \
  F(kIsBgmOrEffect, is_bgm_or_effect, "isBgmOrEffect")                         \
  F(kItemMsg, item_msg, "itemMsg")                                             \
  F(kItemPoint, item_point, "itemPoint")                                       \
  F(kIucMax, iuc_max, "IUCMax")                                                \
  F(kJewelCraft, jewel_craft, "jewelCraft")                                    \
  F(kJokerToSetItem, joker_to_set_item, "jokerToSetItem")                      \
  F(kJumplevel, jumplevel, "jumplevel")                                        \
  F(kKaiserOffsetX, kaiser_offset_x, "kaiserOffsetX")                          \
  F(kKaiserOffsetY, kaiser_offset_y, "kaiserOffsetY")                          \
  F(kKarma, karma, "karma")                                                    \
  F(kKnockback, knockback, "knockback")                                        \
  F(kLeft, left, "left")                                                       \
  F(kLevel, level, "level")                                                    \
  F(kLevelVariation, level_variation, "levelVariation")                        \
  F(kLife, life, "life")                                                       \
  F(kLimitedLife, limited_life, "limitedLife")                                 \
  F(kLimitedLv, limited_lv, "limitedLv")                                       \
  F(kLimitMin, limit_min, "limitMin")                                          \
  F(kLinkedPairItem, linked_pair_item, "linkedPairItem")                       \
  F(kLongRange, long_range, "longRange")                                       \
  F(kLookChangeType, look_change_type, "lookChangeType")                       \
  F(kLv, lv, "lv")                                                             \
  F(kLvMax, lv_max, "lvMax")                                                   \
  F(kLvMin, lv_min, "lvMin")                                                   \
  F(kLvOptimum, lv_optimum, "lvOptimum")                                       \
  F(kLvRange, lv_range, "lvRange")                                             \
  F(kMaplepoint, maplepoint, "maplepoint")                                     \
  F(kMasterLevel, master_level, "masterLevel")                                 \
  F(kMasterSpecial, master_special, "masterSpecial")                           \
  F(kMax, max_, "max")                                                         \
  F(kMaxDays, max_days, "maxDays")                                             \
  F(kMaxDiff, max_diff, "maxDiff")                                             \
  F(kMaxHp, max_hp, "MaxHP")                                                   \
  F(kMaxLevel, max_level, "maxLevel")                                          \
  F(kMaxSuperiorEqp, max_superior_eqp, "maxSuperiorEqp")                       \
  F(kMcType, mc_type, "mcType")                                                \
  F(kMedalTag, medal_tag, "medalTag")                                          \
  F(kMeso, meso, "meso")                                                       \
  F(kMinusLevel, minus_level, "minusLevel")                                    \
  F(kMob, mob, "mob")                                                          \
  F(kMobHp, mob_hp, "mobHP")                                                   \
  F(kMobId, mob_id, "mobId")                                                   \
  F(kMobPotion, mob_potion, "mobPotion")                                       \
  F(kMonsterBook, monster_book, "monsterBook")                                 \
  F(kMpRecovery, mp_recovery, "mpRecovery")                                    \
  F(kMultiPet, multi_pet, "multiPet")                                          \
  F(kNameTag, name_tag, "nameTag")                                             \
  F(kNickSkill, nick_skill, "nickSkill")                                       \
  F(kNickTag, nick_tag, "nickTag")                                             \
  F(kNight, night, "night")                                                    \
  F(kNoCancel, no_cancel, "NoCancel")                                          \
  F(kNoCancelMouse, no_cancel_mouse, "noCancelMouse")                          \
  F(kNoCursed, no_cursed, "noCursed")                                          \
  F(kNoDrop, no_drop, "noDrop")                                                \
  F(kNoExpend, no_expend, "noExpend")                                          \
  F(kNoExtend, no_extend, "noExtend")                                          \
  F(kNoHungry, no_hungry, "noHungry")                                          \
  F(kNoMoveToLocker, no_move_to_locker, "noMoveToLocker")                      \
  F(kNoNegative, no_negative, "noNegative")                                    \
  F(kNoPotential, no_potential, "noPotential")                                 \
  F(kNoPotentialFieldtype, no_potential_fieldtype, "noPotentialFieldtype")     \
  F(kNoRevive, no_revive, "noRevive")                                          \
  F(kNoRotateIcon, no_rotate_icon, "noRotateIcon")                             \
  F(kNoSale, no_sale, "noSale")                                                \
  F(kNoScroll, no_scroll, "noScroll")                                          \
  F(kNoShadow, no_shadow, "noShadow")                                          \
  F(kNoSound, no_sound, "noSound")                                             \
  F(kNotConsume, not_consume, "notConsume")                                    \
  F(kNotExtend, not_extend, "notExtend")                                       \
  F(kNotPickUpByPet, not_pick_up_by_pet, "notPickUpByPet")                     \
  F(kNotSale, not_sale, "notSale")                                             \
  F(kNpc, npc, "npc")                                                          \
  F(kOnly, only_, "only")                                                      \
  F(kOnlyCash, only_cash, "onlyCash")                                          \
  F(kOnlyEquip, only_equip, "onlyEquip")                                       \
  F(kOverlap, overlap, "overlap")                                              \
  F(kPachinko, pachinko, "pachinko")                                           \
  F(kPad, pad, "pad")                                                          \
  F(kPartsCount, parts_count, "partsCount")                                    \
  F(kPartsQuestId, parts_quest_id, "partsQuestID")                             \
  F(kPassengerNum, passenger_num, "passengerNum")                              \
  F(kPerfectReset, perfect_reset, "perfectReset")                              \
  F(kPermanent, permanent, "permanent")                                        \
  F(kPickupAll, pickup_all, "pickupAll")                                       \
  F(kPickUpBlock, pick_up_block, "pickUpBlock")                                \
  F(kPickupItem, pickup_item, "pickupItem")                                    \
  F(kPicture, picture, "picture")                                              \
  F(kPointCost, point_cost, "pointCost")                                       \
  F(kPos, pos, "pos")                                                          \
  F(kPquest, pquest, "pquest")                                                 \
  F(kPreventslip, preventslip, "preventslip")                                  \
  F(kPrice, price, "price")                                                    \
  F(kProtectTime, protect_time, "protectTime")                                 \
  F(kPurchaseShop, purchase_shop, "purchaseShop")                              \
  F(kQuest, quest, "quest")                                                    \
  F(kQuestId, quest_id, "questId")                                             \
  F(kRandom, random, "random")                                                 \
  F(kRandomChair, random_chair, "randomChair")                                 \
  F(kRandOption, rand_option, "randOption")                                    \
  F(kRandstat, randstat, "randstat")                                           \
  F(kRandStat, rand_stat, "randStat")                                          \
  F(kRandVariation, rand_variation, "randVariation")                           \
  F(kRange, range, "range")                                                    \
  F(kRecall, recall, "recall")                                                 \
  F(kRecover, recover, "recover")                                              \
  F(kRecoveryHp, recovery_hp, "recoveryHP")                                    \
  F(kRecoveryMp, recovery_mp, "recoveryMP")                                    \
  F(kRecoveryRate, recovery_rate, "recoveryRate")                              \
  F(kReduceReq, reduce_req, "reduceReq")                                       \
  F(kRemoveCharacterInfo, remove_character_info, "removeCharacterInfo")        \
  F(kRemoveEffect, remove_effect, "removeEffect")                              \
  F(kRepeat, repeat, "repeat")                                                 \
  F(kReqCuc, req_cuc, "reqCUC")                                                \
  F(kReqDex, req_dex, "reqDEX")                                                \
  F(kReqEquipLevelMax, req_equip_level_max, "reqEquipLevelMax")                \
  F(kReqEquipLevelMin, req_equip_level_min, "reqEquipLevelMin")                \
  F(kReqGuildLevel, req_guild_level, "reqGuildLevel")                          \
  F(kReqInt, req_int, "reqINT")                                                \
  F(kReqJob, req_job, "reqJob")                                                \
  F(kReqJob2, req_job2, "reqJob2")                                             \
  F(kReqLevel, req_level, "reqLevel")                                          \
  F(kReqLuk, req_luk, "reqLUK")                                                \
  F(kReqPop, req_pop, "reqPOP")                                                \
  F(kReqQuestOnProgress, req_quest_on_progress, "reqQuestOnProgress")          \
  F(kReqRace, req_race, "reqRace")                                             \
  F(kReqRuc, req_ruc, "reqRUC")                                                \
  F(kReqSkillLevel, req_skill_level, "reqSkillLevel")                          \
  F(kReqSpecJob, req_spec_job, "reqSpecJob")                                   \
  F(kReqStr, req_str, "reqSTR")                                                \
  F(kReset, reset, "reset")                                                    \
  F(kResetRuc, reset_ruc, "resetRUC")                                          \
  F(kRewardItemId, reward_item_id, "rewardItemID")                             \
  F(kRight, right, "right")                                                    \
  F(kRingOptionSkill, ring_option_skill, "ringOptionSkill")                    \
  F(kRingOptionSkillLv, ring_option_skill_lv, "ringOptionSkillLv")             \
  F(kRotateSpeed, rotate_speed, "rotateSpeed")                                 \
  F(kRoyalSpecial, royal_special, "royalSpecial")                              \
  F(kScanTradeBlock, scan_trade_block, "scanTradeBlock")                       \
  F(kScope, scope, "scope")                                                    \
  F(kSenseExp, sense_exp, "senseEXP")                                          \
  F(kSetItemCategory, set_item_category, "setItemCategory")                    \
  F(kSetItemId, set_item_id, "setItemID")                                      \
  F(kSharableOnce, sharable_once, "sharableOnce")                              \
  F(kSharedStatCostGrade, shared_stat_cost_grade, "sharedStatCostGrade")       \
  F(kShop, shop, "shop")                                                       \
  F(kShowMessage, show_message, "showMessage")                                 \
  F(kSitEmotion, sit_emotion, "sitEmotion")                                    \
  F(kSitLeft, sit_left, "sitLeft")                                             \
  F(kSkill, skill, "skill")                                                    \
  F(kSkillCast, skill_cast, "skillCast")                                       \
  F(kSkillEffectId, skill_effect_id, "skillEffectID")                          \
  F(kSlotIndex, slot_index, "slotIndex")                                       \
  F(kSlotMat, slot_mat, "slotMat")                                             \
  F(kSlotMax, slot_max, "slotMax")                                             \
  F(kSmartPet, smart_pet, "smartPet")                                          \
  F(kSoldInform, sold_inform, "soldInform")                                    \
  F(kSoulItemType, soul_item_type, "soulItemType")                             \
  F(kSpecialGrade, special_grade, "specialGrade")                              \
  F(kSpecialId, special_id, "specialID")                                       \
  F(kSpecialItem, special_item, "specialItem")                                 \
  F(kSpeed, speed, "speed")                                                    \
  F(kStand, stand, "stand")                                                    \
  F(kStarPlanet, star_planet, "StarPlanet")                                    \
  F(kStarPlanetPet, star_planet_pet, "starPlanetPet")                          \
  F(kStateChangeItem, state_change_item, "stateChangeItem")                    \
  F(kSuccess, success, "success")                                              \
  F(kSummonSoulMobId, summon_soul_mob_id, "summonSoulMobID")                   \
  F(kSuperiorEqp, superior_eqp, "superiorEqp")                                 \
  F(kSweepForDrop, sweep_for_drop, "sweepForDrop")                             \
  F(kTamingMob, taming_mob, "tamingMob")                                       \
  F(kText, text, "text")                                                       \
  F(kTextAreaX, text_area_x, "textAreaX")                                      \
  F(kTextAreaY, text_area_y, "textAreaY")                                      \
  F(kTextColor, text_color, "textColor")                                       \
  F(kTextFontSize, text_font_size, "textFontSize")                             \
  F(kTextOffsetX, text_offset_x, "textOffsetX")                                \
  F(kTextOffsetY, text_offset_y, "textOffsetY")                                \
  F(kTime, time, "time")                                                       \
  F(kTimeLimited, time_limited, "timeLimited")                                 \
  F(kTop, top, "top")                                                          \
  F(kTradBlock, trad_block, "tradBlock")                                       \
  F(kTradeAvailable, trade_available, "tradeAvailable")                        \
  F(kTradeBlock, trade_block, "tradeBlock")                                    \
  F(kTradeReward, trade_reward, "tradeReward")                                 \
  F(kTragetBlock, traget_block, "tragetBlock")                                 \
  F(kTuc, tuc, "tuc")                                                          \
  F(kType, type_, "type")                                                      \
  F(kUi, ui, "UI")                                                             \
  F(kUnchangeable, unchangeable, "unchangeable")                               \
  F(kUndecomposable, undecomposable, "undecomposable")                         \
  F(kUseDelay, use_delay, "useDelay")                                          \
  F(kUseTradeBlock, use_trade_block, "useTradeBlock")                          \
  F(kVehicleDoubleJumpLevel, vehicle_double_jump_level,                        \
    "vehicleDoubleJumpLevel")                                                  \
  F(kVehicleGlideLevel, vehicle_glide_level, "vehicleGlideLevel")              \
  F(kVehicleNaviFlyingLevel, vehicle_navi_flying_level,                        \
    "vehicleNaviFlyingLevel")                                                  \
  F(kVehicleNewFlyingLevel, vehicle_new_flying_level, "vehicleNewFlyingLevel") \
  F(kVehicleSkillIsTown, vehicle_skill_is_town, "vehicleSkillIsTown")          \
  F(kWalk, walk, "walk")                                                       \
  F(kWarmsupport, warmsupport, "warmsupport")                                  \
  F(kWeekly, weekly, "weekly")                                                 \
  F(kWillExp, will_exp, "willEXP")

#define LONEMS_ITEM_INFO_DOUBLES(F)                   \
  F(kBridlePropChg, bridle_prop_chg, "bridlePropChg") \
  F(kRate, rate, "rate")                              \
  F(kRatef, ratef, "ratef")                           \
  F(kRecovery, recovery, "recovery")                  \
  F(kUnitPrice, unit_price, "unitPrice")

#define LONEMS_ITEM_INFO_STRINGS(F)                      \
  F(kAfterImage, after_image, "afterImage")              \
  F(kBgmPath, bgm_path, "bgmPath")                       \
  F(kConsumableFrom, consumable_from, "consumableFrom")  \
  F(kDelayMsg, delay_msg, "delayMsg")                    \
  F(kDressUpgrade, dress_upgrade, "dressUpgrade")        \
  F(kEffect, effect, "effect")                           \
  F(kEffectItemId, effect_item_id, "effectItemID")       \
  F(kEndUseDate, end_use_date, "endUseDate")             \
  F(kIncAttackCount, inc_attack_count, "incAttackCount") \
  F(kIslot, islot, "islot")                              \
  F(kMaxDx, max_dx, "maxDX")                             \
  F(kName, name, "name")                                 \
  F(kNoFlip, no_flip, "noFlip")                          \
  F(kNomobMsg, nomob_msg, "nomobMsg")                    \
  F(kPath, path, "path")                                 \
  F(kPickupMeso, pickup_meso, "pickupMeso")              \
  F(kPickupOthers, pickup_others, "pickupOthers")        \
  F(kRunScript, run_script, "runScript")                 \
  F(kSfx, sfx, "sfx")                                    \
  F(kSitAction, sit_action, "sitAction")                 \
  F(kUiData, ui_data, "uiData")                          \
  F(kVslot, vslot, "vslot")

#define LONEMS_ITEM_SPEC_INTS(F)                                             \
  F(kAcc, acc, "acc")                                                        \
  F(kAccountSharable, account_sharable, "accountSharable")                   \
  F(kAccRate, acc_rate, "accRate")                                           \
  F(kAsrR, asr_r, "asrR")                                                    \
  F(kAttackIndex, attack_index, "attackIndex")                               \
  F(kAttackMobId, attack_mob_id, "attackMobID")                              \
  F(kAwake, awake, "awake")                                                  \
  F(kBarrier, barrier, "barrier")                                            \
  F(kBdR, bd_r, "bdR")                                                       \
  F(kBerserk, berserk, "berserk")                                            \
  F(kBfSkill, bf_skill, "BFSkill")                                           \
  F(kBooster, booster, "booster")                                            \
  F(kBs, bs, "bs")                                                           \
  F(kBsUp, bs_up, "bsUp")                                                    \
  F(kCaptureBuff, capture_buff, "captureBuff")                               \
  F(kCharismaExp, charisma_exp, "charismaEXP")                               \
  F(kCharmExp, charm_exp, "charmEXP")                                        \
  F(kConsumeDummy, consume_dummy, "consumeDummy")                            \
  F(kConsumeOnPickup, consume_on_pickup, "consumeOnPickup")                  \
  F(kCosmetic, cosmetic, "cosmetic")                                         \
  F(kCp, cp, "cp")                                                           \
  F(kCraftExp, craft_exp, "craftEXP")                                        \
  F(kCriticalProb, critical_prob, "criticalProb")                            \
  F(kCurse, curse, "curse")                                                  \
  F(kDarkness, darkness, "darkness")                                         \
  F(kDeathmark, deathmark, "deathmark")                                      \
  F(kDebuffTolerance, debuff_tolerance, "debuffTolerance")                   \
  F(kDex, dex, "dex")                                                        \
  F(kDojangLuckyBonus, dojang_lucky_bonus, "dojangLuckyBonus")               \
  F(kDojangshield, dojangshield, "dojangshield")                             \
  F(kDropRate, drop_rate, "dropRate")                                        \
  F(kDropRIncrease, drop_r_increase, "dropRIncrease")                        \
  F(kEffectedOnAlly, effected_on_ally, "effectedOnAlly")                     \
  F(kEva, eva, "eva")                                                        \
  F(kEvadeProb, evade_prob, "evadeProb")                                     \
  F(kEvaRate, eva_rate, "evaRate")                                           \
  F(kEventPoint, event_point, "eventPoint")                                  \
  F(kEventRate, event_rate, "eventRate")                                     \
  F(kExp, exp, "exp")                                                        \
  F(kExpBuff, exp_buff, "expBuff")                                           \
  F(kExpinc, expinc, "expinc")                                               \
  F(kFamiliarPassiveSkillTarget, familiar_passive_skill_target,              \
    "familiarPassiveSkillTarget")                                            \
  F(kGatherDropR, gather_drop_r, "gatherDropR")                              \
  F(kGatherDropRCount, gather_drop_r_count, "gatherDropRCount")              \
  F(kGhost, ghost, "ghost")                                                  \
  F(kGrade, grade, "grade")                                                  \
  F(kHp, hp, "hp")                                                           \
  F(kHpR, hp_r, "hpR")                                                       \
  F(kIgnoreContinent, ignore_continent, "ignoreContinent")                   \
  F(kIgnoreMobpdpR, ignore_mobpdp_r, "ignoreMobpdpR")                        \
  F(kImhp, imhp, "imhp")                                                     \
  F(kImmortal, immortal, "immortal")                                         \
  F(kImmp, immp, "immp")                                                     \
  F(kIncEffectHpPotion, inc_effect_hp_potion, "incEffectHPPotion")           \
  F(kIncEffectMpPotion, inc_effect_mp_potion, "incEffectMPPotion")           \
  F(kIncFatigue, inc_fatigue, "incFatigue")                                  \
  F(kIncFixedDamageR, inc_fixed_damage_r, "incFixedDamageR")                 \
  F(kIncPvpDamage, inc_pvp_damage, "incPVPDamage")                           \
  F(kIncRepleteness, inc_repleteness, "incRepleteness")                      \
  F(kIncSoulMp, inc_soul_mp, "incSoulMP")                                    \
  F(kIncTameness, inc_tameness, "incTameness")                               \
  F(kIndieAcc, indie_acc, "indieAcc")                                        \
  F(kIndieAllSkill, indie_all_skill, "indieAllSkill")                        \
  F(kIndieAllStat, indie_all_stat, "indieAllStat")                           \
  F(kIndieBdr, indie_bdr, "indieBDR")                                        \
  F(kIndieBooster, indie_booster, "indieBooster")                            \
  F(kIndieDamR, indie_dam_r, "indieDamR")                                    \
  F(kIndieDex, indie_dex, "indieDEX")                                        \
  F(kIndieEva, indie_eva, "indieEva")                                        \
  F(kIndieExp, indie_exp, "indieExp")                                        \
  F(kIndieIgnoreMobpdpR, indie_ignore_mobpdp_r, "indieIgnoreMobpdpR")        \
  F(kIndieInt, indie_int, "indieINT")                                        \
  F(kIndieJump, indie_jump, "indieJump")                                     \
  F(kIndieLuk, indie_luk, "indieLUK")                                        \
  F(kIndieMad, indie_mad, "indieMad")                                        \
  F(kIndieMdd, indie_mdd, "indieMdd")                                        \
  F(kIndieMhp, indie_mhp, "indieMhp")                                        \
  F(kIndieMhpR, indie_mhp_r, "indieMhpR")                                    \
  F(kIndieMmp, indie_mmp, "indieMmp")                                        \
  F(kIndieMmpR, indie_mmp_r, "indieMmpR")                                    \
  F(kIndiePad, indie_pad, "indiePad")                                        \
  F(kIndiePdd, indie_pdd, "indiePdd")                                        \
  F(kIndieScriptBuff, indie_script_buff, "indieScriptBuff")                  \
  F(kIndieSpeed, indie_speed, "indieSpeed")                                  \
  F(kIndieStatR, indie_stat_r, "indieStatR")                                 \
  F(kIndieStr, indie_str, "indieSTR")                                        \
  F(kInflation, inflation, "inflation")                                      \
  F(kInsightExp, insight_exp, "insightEXP")                                  \
  F(kInt, int_, "int")                                                       \
  F(kInterval, interval, "interval")                                         \
  F(kItemCode, item_code, "itemCode")                                        \
  F(kItemInvincible, item_invincible, "itemInvincible")                      \
  F(kItemRange, item_range, "itemRange")                                     \
  F(kItemupbyitem, itemupbyitem, "itemupbyitem")                             \
  F(kJump, jump, "jump")                                                     \
  F(kLifeId, life_id, "lifeId")                                              \
  F(kLuk, luk, "luk")                                                        \
  F(kMad, mad, "mad")                                                        \
  F(kMadRate, mad_rate, "madRate")                                           \
  F(kMdd, mdd, "mdd")                                                        \
  F(kMddRate, mdd_rate, "mddRate")                                           \
  F(kMesoupbyitem, mesoupbyitem, "mesoupbyitem")                             \
  F(kMhpR, mhp_r, "mhpR")                                                    \
  F(kMhpRRate, mhp_r_rate, "mhpRRate")                                       \
  F(kMmpR, mmp_r, "mmpR")                                                    \
  F(kMmpRRate, mmp_r_rate, "mmpRRate")                                       \
  F(kMobHp, mob_hp, "mobHp")                                                 \
  F(kMobId, mob_id, "mobID")                                                 \
  F(kMorph, morph, "morph")                                                  \
  F(kMoveTo, move_to, "moveTo")                                              \
  F(kMp, mp, "mp")                                                           \
  F(kMpR, mp_r, "mpR")                                                       \
  F(kNoTimeLimit, no_time_limit, "noTimeLimit")                              \
  F(kNotPickupByPet, not_pickup_by_pet, "notPickupByPet")                    \
  F(kNotSale, not_sale, "notSale")                                           \
  F(kNpc, npc, "npc")                                                        \
  F(kNuffSkill, nuff_skill, "nuffSkill")                                     \
  F(kOnlyPickup, only_pickup, "onlyPickup")                                  \
  F(kOtherParty, other_party, "otherParty")                                  \
  F(kPad, pad, "pad")                                                        \
  F(kPadRate, pad_rate, "padRate")                                           \
  F(kPainmark, painmark, "painmark")                                         \
  F(kParty, party, "party")                                                  \
  F(kPdd, pdd, "pdd")                                                        \
  F(kPddRate, pdd_rate, "pddRate")                                           \
  F(kPlusExpRate, plus_exp_rate, "plusExpRate")                              \
  F(kPlusFameExpRate, plus_fame_exp_rate, "plusFameExpRate")                 \
  F(kPlusPurifyStone, plus_purify_stone, "plusPurifyStone")                  \
  F(kPoison, poison, "poison")                                               \
  F(kPreventslip, preventslip, "preventslip")                                \
  F(kProb, prob, "prob")                                                     \
  F(kRandomMoveInFieldSet, random_move_in_field_set, "randomMoveInFieldSet") \
  F(kRandomPickupConsume, random_pickup_consume, "randomPickupConsume")      \
  F(kRechargeDrop, recharge_drop, "rechargeDrop")                            \
  F(kRechargeDropTime, recharge_drop_time, "rechargeDropTime")               \
  F(kRecipe, recipe, "recipe")                                               \
  F(kRecipeUseCount, recipe_use_count, "recipeUseCount")                     \
  F(kRecipeValidDay, recipe_valid_day, "recipeValidDay")                     \
  F(kRepeatEffect, repeat_effect, "repeatEffect")                            \
  F(kReqSkill, req_skill, "reqSkill")                                        \
  F(kReqSkillLevel, req_skill_level, "reqSkillLevel")                        \
  F(kReqSkillProficiency, req_skill_proficiency, "reqSkillProficiency")      \
  F(kRespectFs, respect_fs, "respectFS")                                     \
  F(kRespectMimmune, respect_mimmune, "respectMimmune")                      \
  F(kRespectPimmune, respect_pimmune, "respectPimmune")                      \
  F(kReturnMapQr, return_map_qr, "returnMapQR")                              \
  F(kRunOnPickup, run_on_pickup, "runOnPickup")                              \
  F(kSeal, seal, "seal")                                                     \
  F(kSenseExp, sense_exp, "senseEXP")                                        \
  F(kSkillId, skill_id, "skillID")                                           \
  F(kSlotCount, slot_count, "slotCount")                                     \
  F(kSlotPerLine, slot_per_line, "slotPerLine")                              \
  F(kSpeed, speed, "speed")                                                  \
  F(kSpeedRate, speed_rate, "speedRate")                                     \
  F(kStartTime, start_time, "startTime")                                     \
  F(kStr, str, "str")                                                        \
  F(kThaw, thaw, "thaw")                                                     \
  F(kTime, time, "time")                                                     \
  F(kTimeLimited, time_limited, "timeLimited")                               \
  F(kTradeBlock, trade_block, "tradeBlock")                                  \
  F(kType, type_, "type")                                                    \
  F(kUiNumber, ui_number, "uiNumber")                                        \
  F(kUseLevel, use_level, "useLevel")                                        \
  F(kWeakness, weakness, "weakness")                                         \
  F(kWillExp, will_exp, "willEXP")

#define LONEMS_ITEM_SPEC_DOUBLES(F)

#define LONEMS_ITEM_SPEC_STRINGS(F)               \
  F(kCharColor, char_color, "charColor")          \
  F(kDefenseAtt, defense_att, "defenseAtt")       \
  F(kDefenseState, defense_state, "defenseState") \
  F(kHue, hue, "hue")                             \
  F(kIndieStance, indie_stance, "indieStance")    \
  F(kScreenMsg, screen_msg, "screenMsg")          \
  F(kScript, script, "script")

#define LONEMS_ITEM_ENUM(name, accessor, key) name,
enum class ItemInfoInt : uint16_t { LONEMS_ITEM_INFO_INTS(LONEMS_ITEM_ENUM) };
enum class ItemInfoDouble : uint8_t {
  LONEMS_ITEM_INFO_DOUBLES(LONEMS_ITEM_ENUM)
};
enum class ItemInfoString : uint8_t {
  LONEMS_ITEM_INFO_STRINGS(LONEMS_ITEM_ENUM)
};
enum class ItemSpecInt : uint8_t { LONEMS_ITEM_SPEC_INTS(LONEMS_ITEM_ENUM) };
enum class ItemSpecString : uint8_t {
  LONEMS_ITEM_SPEC_STRINGS(LONEMS_ITEM_ENUM)
};
#undef LONEMS_ITEM_ENUM

template <typename Field, typename Value>
struct ItemValue {
  Field field;
  Value value;
};

// Sorted by field. A field is present when the WZ node exists
template <typename Field, typename Value>
class ItemValues {
 public:
  ItemValues() = default;
  explicit ItemValues(std::span<const ItemValue<Field, Value>> values)
      : values_(values) {}

  [[nodiscard]] const ItemValue<Field, Value>* Find(Field field) const {
    if (values_.size() <= 8) {
      for (const ItemValue<Field, Value>& entry : values_) {
        if (entry.field == field) {
          return &entry;
        }
      }
      return nullptr;
    }
    const auto found = std::ranges::lower_bound(
        values_, field, {}, &ItemValue<Field, Value>::field);
    return found != values_.end() && found->field == field ? &*found : nullptr;
  }
  [[nodiscard]] bool Has(Field field) const { return Find(field) != nullptr; }
  [[nodiscard]] Value Get(Field field) const {
    const ItemValue<Field, Value>* found = Find(field);
    return found != nullptr ? found->value : Value{};
  }
  [[nodiscard]] std::span<const ItemValue<Field, Value>> all() const {
    return values_;
  }

 private:
  std::span<const ItemValue<Field, Value>> values_;
};

// Parallel field/value slices so string_view/double/int values pay no padding
template <typename Field, typename Value, typename Stored = Value>
class CompactItemValues {
 public:
  class AllView {
   public:
    class Iterator {
     public:
      Iterator(const Field* fields, const Stored* values, size_t index) noexcept
          : fields_(fields), values_(values), index_(index) {}

      [[nodiscard]] ItemValue<Field, Value> operator*() const noexcept {
        return {.field = fields_[index_],
                .value = static_cast<Value>(values_[index_])};
      }
      Iterator& operator++() noexcept {
        ++index_;
        return *this;
      }
      [[nodiscard]] bool operator==(const Iterator& other) const noexcept {
        return index_ == other.index_;
      }

     private:
      const Field* fields_ = nullptr;
      const Stored* values_ = nullptr;
      size_t index_ = 0;
    };

    AllView(const Field* fields, const Stored* values, size_t size) noexcept
        : fields_(fields), values_(values), size_(size) {}

    [[nodiscard]] Iterator begin() const noexcept {
      return {fields_, values_, 0};
    }
    [[nodiscard]] Iterator end() const noexcept {
      return {fields_, values_, size_};
    }
    [[nodiscard]] size_t size() const noexcept { return size_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

   private:
    const Field* fields_ = nullptr;
    const Stored* values_ = nullptr;
    size_t size_ = 0;
  };

  CompactItemValues() = default;
  CompactItemValues(const Field* fields, const Stored* values,
                    size_t size) noexcept
      : fields_(fields), values_(values), size_(size) {}

  [[nodiscard]] bool Has(Field field) const noexcept {
    return FindIndex(field) != kMissing;
  }
  [[nodiscard]] Value Get(Field field) const noexcept {
    const size_t index = FindIndex(field);
    return index != kMissing ? static_cast<Value>(values_[index]) : Value{};
  }
  [[nodiscard]] AllView all() const noexcept {
    return {fields_, values_, size_};
  }
  [[nodiscard]] size_t size() const noexcept { return size_; }
  [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

 private:
  static constexpr size_t kMissing = static_cast<size_t>(-1);

  [[nodiscard]] size_t FindIndex(Field field) const noexcept {
    if (size_ <= 12) {
      for (size_t i = 0; i < size_; ++i) {
        if (fields_[i] == field) {
          return i;
        }
      }
      return kMissing;
    }
    const Field* begin = fields_;
    const Field* end = fields_ + size_;
    const Field* found = std::lower_bound(begin, end, field);
    return found != end && *found == field ? static_cast<size_t>(found - begin)
                                           : kMissing;
  }

  const Field* fields_ = nullptr;
  const Stored* values_ = nullptr;
  size_t size_ = 0;
};

using ItemInfoInts = CompactItemValues<ItemInfoInt, int32_t>;
using ItemInfoDoubles = CompactItemValues<ItemInfoDouble, double>;
using ItemInfoStrings =
    CompactItemValues<ItemInfoString, std::string_view, WzInternedString>;
using ItemSpecInts = CompactItemValues<ItemSpecInt, int32_t>;
using ItemSpecStrings =
    CompactItemValues<ItemSpecString, std::string_view, WzInternedString>;

// info/epic/Skill/<n>, read for equips with epicItem != 0
struct ItemEpicSkill {
  int32_t skill_id = 0;
  int32_t level = 0;
};

// Directory child of spec (con field range or unmapped node key)
struct ItemSpecCondition {
  std::string_view unmapped_key;
  int32_t first_field = 0;
  int32_t last_field = 0;
};

// CItemInfo::EQUIPITEM fixedOption: info/option/<i> of an equip
struct ItemFixedOption {
  int32_t option = 0;
  int32_t level = 0;
};

// EQUIPITEM fields GetItemPotentialOptionLevel 0x9877E0 reads, if any is set
struct EquipFixedOptions {
  int32_t item_id = 0;
  // nFixedOptionLevel, info/fixedOptionLevel
  int32_t fixed_option_level = 0;
  std::span<const ItemFixedOption> fixed_options;
};

// Pre-parsed spec/reward and spec/familiar child nodes for FamiliarInfo::Load
struct ItemFamiliarPassiveSpec {
  int32_t item_id = 0;
  int32_t reward_meso = 0;
  int32_t dec_fatigue = 0;
  std::span<const uint32_t> fatigue_targets;
};

// KMST CItemInfo::EQUIPITEM: the keys IsAbleToEquip 0x98B420 and the set /
// RecalcStats passes read, flat so get_real_equip and BasicStat do no sparse
// lookup
struct EquipItem {
  int32_t item_id = 0;
  int32_t durability = 0;
  int32_t android_key = 0;
  int16_t req_level = 0;
  int16_t req_str = 0;
  int16_t req_dex = 0;
  int16_t req_int = 0;
  int16_t req_luk = 0;
  int16_t req_pop = 0;
  int16_t req_job = 0;
  int16_t req_job2 = 0;
  int16_t req_spec_job = 0;
  int16_t set_item_id = 0;
  uint8_t req_race = 0;
  uint8_t reduce_req = 0;
  uint8_t cube_ex_base_option_level = 0;
  int8_t grade = 0;
  int8_t joker_to_set_item = 0;
  int8_t no_potential_fieldtype = 0;
  int8_t inc_mh_pr = 0;
  int8_t inc_mm_pr = 0;
  bool cash = false;
  bool has_no_potential_fieldtype = false;
};
static_assert(sizeof(EquipItem) == 44);

namespace detail {

inline constexpr uint16_t kNoEquipIndex = 0xFFFF;

struct ItemSpanRange {
  int32_t item_id = 0;
  uint32_t offset = 0;
  uint32_t count = 0;
};

struct ItemStorage {
  std::vector<EquipItem> equip_items;
  std::vector<ItemInfoInt> info_int_keys;
  std::vector<int32_t> info_int_values;
  std::vector<ItemInfoDouble> info_double_keys;
  std::vector<double> info_double_values;
  std::vector<ItemInfoString> info_string_keys;
  std::vector<WzInternedString> info_string_values;
  std::vector<ItemSpecInt> spec_int_keys;
  std::vector<int32_t> spec_int_values;
  std::vector<ItemSpecString> spec_string_keys;
  std::vector<WzInternedString> spec_string_values;
  std::vector<ItemSpanRange> epic_skill_ranges;
  std::vector<ItemEpicSkill> epic_skills;
  std::vector<ItemSpanRange> spec_condition_ranges;
  std::vector<ItemSpecCondition> spec_conditions;
  std::vector<EquipFixedOptions> equip_fixed_options;
  std::vector<ItemFixedOption> fixed_options;
  std::vector<ItemFamiliarPassiveSpec> familiar_passive_specs;
  std::vector<uint32_t> familiar_fatigue_targets;
};

inline constexpr std::array<std::string_view, 30> kItemCategoryNames = {
    "",          "Consume",       "Install",   "Etc",       "Cash",
    "Special",   "Pet",           "Face",      "Hair",      "Familiar",
    "Cap",       "Accessory",     "Coat",      "Longcoat",  "Pants",
    "Shoes",     "Glove",         "Shield",    "Cape",      "Ring",
    "MonsterBook", "Totem",       "Bits",      "Mechanic",  "Android",
    "Weapon",    "PetEquip",      "MonsterBattle", "Dragon", "TamingMob",
};

}  // namespace detail

class ItemTemplate;

// The EquipItem of any template, read from its sparse values
[[nodiscard]] EquipItem MakeEquipItem(const ItemTemplate& item);

class ItemTemplate {
 public:
  [[nodiscard]] int32_t item_id() const noexcept { return item_id_; }
  // The Item.wz or Character.wz folder it came from ("Consume", "Weapon")
  [[nodiscard]] std::string_view category() const noexcept {
    return detail::kItemCategoryNames[category_];
  }

  [[nodiscard]] ItemInfoInts info_ints() const noexcept {
    if (storage_ == nullptr || info_int_count_ == 0) {
      return {};
    }
    return {storage_->info_int_keys.data() + info_int_offset_,
            storage_->info_int_values.data() + info_int_offset_,
            info_int_count_};
  }
  [[nodiscard]] ItemInfoDoubles info_doubles() const noexcept {
    if (storage_ == nullptr || info_double_count_ == 0) {
      return {};
    }
    return {storage_->info_double_keys.data() + info_double_offset_,
            storage_->info_double_values.data() + info_double_offset_,
            info_double_count_};
  }
  [[nodiscard]] ItemInfoStrings info_strings() const noexcept {
    if (storage_ == nullptr || info_string_count_ == 0) {
      return {};
    }
    return {storage_->info_string_keys.data() + info_string_offset_,
            storage_->info_string_values.data() + info_string_offset_,
            info_string_count_};
  }
  [[nodiscard]] ItemSpecInts spec_ints() const noexcept {
    if (storage_ == nullptr || spec_int_count_ == 0) {
      return {};
    }
    return {storage_->spec_int_keys.data() + spec_int_offset_,
            storage_->spec_int_values.data() + spec_int_offset_,
            spec_int_count_};
  }
  [[nodiscard]] ItemSpecStrings spec_strings() const noexcept {
    if (storage_ == nullptr || spec_string_count_ == 0) {
      return {};
    }
    return {storage_->spec_string_keys.data() + spec_string_offset_,
            storage_->spec_string_values.data() + spec_string_offset_,
            spec_string_count_};
  }

#define LONEMS_ITEM_GETTER(name, accessor, key)                                \
  [[nodiscard]] int32_t accessor() const noexcept {                            \
    if constexpr (ItemInfoInt::name == ItemInfoInt::kSlotMax) {                \
      return slot_max_;                                                        \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kPrice) {           \
      return price_;                                                           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqLevel) {        \
      return CachedEquipInt(&EquipItem::req_level, ItemInfoInt::name);         \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqStr) {          \
      return CachedEquipInt(&EquipItem::req_str, ItemInfoInt::name);           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqDex) {          \
      return CachedEquipInt(&EquipItem::req_dex, ItemInfoInt::name);           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqInt) {          \
      return CachedEquipInt(&EquipItem::req_int, ItemInfoInt::name);           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqLuk) {          \
      return CachedEquipInt(&EquipItem::req_luk, ItemInfoInt::name);           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqPop) {          \
      return CachedEquipInt(&EquipItem::req_pop, ItemInfoInt::name);           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqJob) {          \
      return CachedEquipInt(&EquipItem::req_job, ItemInfoInt::name);           \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqJob2) {         \
      return CachedEquipInt(&EquipItem::req_job2, ItemInfoInt::name);          \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqSpecJob) {      \
      return CachedEquipInt(&EquipItem::req_spec_job, ItemInfoInt::name);      \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReqRace) {         \
      return CachedEquipInt(&EquipItem::req_race, ItemInfoInt::name);          \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kDurability) {      \
      return CachedEquipInt(&EquipItem::durability, ItemInfoInt::name);        \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kGrade) {           \
      return CachedEquipInt(&EquipItem::grade, ItemInfoInt::name);             \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kAndroidKey) {      \
      return CachedEquipInt(&EquipItem::android_key, ItemInfoInt::name);       \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kSetItemId) {       \
      return CachedEquipInt(&EquipItem::set_item_id, ItemInfoInt::name);       \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kJokerToSetItem) {  \
      return CachedEquipInt(&EquipItem::joker_to_set_item, ItemInfoInt::name); \
    } else if constexpr (ItemInfoInt::name ==                                  \
                         ItemInfoInt::kNoPotentialFieldtype) {                 \
      return CachedEquipInt(&EquipItem::no_potential_fieldtype,                \
                            ItemInfoInt::name);                                \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kReduceReq) {       \
      return CachedEquipInt(&EquipItem::reduce_req, ItemInfoInt::name);        \
    } else if constexpr (ItemInfoInt::name ==                                  \
                         ItemInfoInt::kCubeExBaseOptionLevel) {                \
      return CachedEquipInt(&EquipItem::cube_ex_base_option_level,             \
                            ItemInfoInt::name);                                \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kIncMhPr) {         \
      return CachedEquipInt(&EquipItem::inc_mh_pr, ItemInfoInt::name);         \
    } else if constexpr (ItemInfoInt::name == ItemInfoInt::kIncMmPr) {         \
      return CachedEquipInt(&EquipItem::inc_mm_pr, ItemInfoInt::name);         \
    } else {                                                                   \
      return info_ints().Get(ItemInfoInt::name);                               \
    }                                                                          \
  }
  LONEMS_ITEM_INFO_INTS(LONEMS_ITEM_GETTER)
#undef LONEMS_ITEM_GETTER
#define LONEMS_ITEM_GETTER(name, accessor, key)              \
  [[nodiscard]] double accessor() const noexcept {           \
    return info_doubles().Get(ItemInfoDouble::name);         \
  }
  LONEMS_ITEM_INFO_DOUBLES(LONEMS_ITEM_GETTER)
#undef LONEMS_ITEM_GETTER
#define LONEMS_ITEM_GETTER(name, accessor, key)              \
  [[nodiscard]] std::string_view accessor() const noexcept { \
    return info_strings().Get(ItemInfoString::name);         \
  }
  LONEMS_ITEM_INFO_STRINGS(LONEMS_ITEM_GETTER)
#undef LONEMS_ITEM_GETTER
#define LONEMS_ITEM_GETTER(name, accessor, key)            \
  [[nodiscard]] int32_t spec_##accessor() const noexcept { \
    return spec_ints().Get(ItemSpecInt::name);             \
  }
  LONEMS_ITEM_SPEC_INTS(LONEMS_ITEM_GETTER)
#undef LONEMS_ITEM_GETTER
#define LONEMS_ITEM_GETTER(name, accessor, key)                     \
  [[nodiscard]] std::string_view spec_##accessor() const noexcept { \
    return spec_strings().Get(ItemSpecString::name);                \
  }
  LONEMS_ITEM_SPEC_STRINGS(LONEMS_ITEM_GETTER)
#undef LONEMS_ITEM_GETTER

  // Consecutive info/randEffect/<0..count-1> nodes pre-counted at load time
  [[nodiscard]] int32_t rand_effect_count() const noexcept {
    return rand_effect_count_;
  }
  [[nodiscard]] std::span<const ItemEpicSkill> epic_skills() const noexcept;
  [[nodiscard]] std::span<const ItemSpecCondition> spec_conditions()
      const noexcept;

 private:
  friend class ItemInfo;

  template <typename Member>
  [[nodiscard]] int32_t CachedEquipInt(Member EquipItem::* member,
                                       ItemInfoInt field) const noexcept {
    if (equip_index_ != detail::kNoEquipIndex && storage_ != nullptr)
        [[likely]] {
      return storage_->equip_items[equip_index_].*member;
    }
    return info_ints().Get(field);
  }

  const detail::ItemStorage* storage_ = nullptr;
  int32_t item_id_ = 0;
  int32_t price_ = 0;
  uint32_t info_int_offset_ = 0;
  // Index into ItemStorage's EquipItem table, kNoEquipIndex for a non-equip
  uint16_t equip_index_ = detail::kNoEquipIndex;
  int16_t slot_max_ = 0;
  uint16_t info_string_offset_ = 0;
  uint16_t info_double_offset_ = 0;
  uint16_t spec_int_offset_ = 0;
  uint16_t spec_string_offset_ = 0;
  uint8_t rand_effect_count_ = 0;
  uint8_t info_int_count_ = 0;
  uint8_t info_double_count_ = 0;
  uint8_t info_string_count_ = 0;
  uint8_t spec_int_count_ = 0;
  uint8_t spec_string_count_ = 0;
  uint8_t category_ = 0;
};

static_assert(sizeof(ItemTemplate) == 40);

#define LONEMS_SET_ITEM_EFFECT_INTS(F) \
  F(inc_str, "incSTR")                 \
  F(inc_dex, "incDEX")                 \
  F(inc_int, "incINT")                 \
  F(inc_luk, "incLUK")                 \
  F(inc_all_stat, "incAllStat")        \
  F(inc_mhp, "incMHP")                 \
  F(inc_mmp, "incMMP")                 \
  F(inc_mhp_r, "incMHPr")              \
  F(inc_mmp_r, "incMMPr")              \
  F(inc_pad, "incPAD")                 \
  F(inc_mad, "incMAD")                 \
  F(inc_pdd, "incPDD")                 \
  F(inc_mdd, "incMDD")                 \
  F(inc_acc, "incACC")                 \
  F(inc_eva, "incEVA")                 \
  F(inc_speed, "incSpeed")             \
  F(inc_jump, "incJump")               \
  F(inc_pq_exp_r, "incPQEXPr")         \
  F(inc_pvp_damage, "incPVPDamage")    \
  F(set_key, "setKey")

// One ItemID/<part> of a set: any of `item_ids` fills the part
struct SetItemPart {
  int32_t part = 0;
  std::span<const int32_t> item_ids;
  std::string_view type_name;
  std::string_view represent_name;
};

// Effect/<n>/Option/<slot>: an item option id and level, slots 1 .. 10
struct SetItemOption {
  int32_t slot = 0;
  int32_t option = 0;
  int32_t level = 0;
};

inline constexpr int32_t kSetItemOptionSlotFirst = 1;
inline constexpr int32_t kSetItemOptionSlotLast = 10;

// Effect/<n>/OptionToMob: damR against each listed mob (SETITEMEFFECT +116)
struct SetItemMobDamage {
  int32_t mob_id = 0;
  int32_t damage_r = 0;
};

struct SetItemActiveSkill {
  int32_t id = 0;
  int32_t level = 0;
};

// Effect/<count>: bonuses once `count` parts are worn. SETITEMEFFECT holds
// the stat fields as shorts, so the loader narrows each to int16
struct SetItemEffect {
  int32_t count = 0;
#define LONEMS_SET_ITEM_DECLARE(accessor, key) int32_t accessor = 0;
  LONEMS_SET_ITEM_EFFECT_INTS(LONEMS_SET_ITEM_DECLARE)
#undef LONEMS_SET_ITEM_DECLARE
  std::span<const SetItemOption> options;
  std::span<const SetItemActiveSkill> active_skills;
  std::span<const SetItemMobDamage> option_to_mob;
};

// Etc.wz/SetItemInfo.img/<id>
struct SetItemInfo {
  int32_t set_item_id = 0;
  std::string_view set_item_name;
  int32_t complete_count = 0;
  int32_t parts = 0;
  int32_t expand_tool_tip = 0;
  std::string_view effect_link;
  std::span<const SetItemPart> items;
  std::span<const SetItemEffect> effects;
};

// Additional::CONDITION::Load 0x95EEC0 itemQuality default, below -1 is no
// check
inline constexpr int32_t kNoItemQualityCondition = -2;

// info/addition/<block>/con (Additional::CONDITION). 0 or empty is no check
struct EquipAdditionCondition {
  int32_t level = 0;
  std::span<const int32_t> jobs;
  // Bit n is SYSTEMTIME wDayOfWeek n (Sunday is 0)
  uint8_t week_days = 0;
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;
  int32_t craft = 0;
  int32_t item_quality = kNoItemQualityCondition;
};

// Additional::STAT_INC in the client's member order (Init 0x6C6FA0)
#define LONEMS_STAT_INC_FIELDS(F) \
  F(inc_str, "incSTR")            \
  F(inc_dex, "incDEX")            \
  F(inc_int, "incINT")            \
  F(inc_luk, "incLUK")            \
  F(inc_pad, "incPAD")            \
  F(inc_mad, "incMAD")            \
  F(inc_pdd, "incPDD")            \
  F(inc_mdd, "incMDD")            \
  F(inc_acc, "incACC")            \
  F(inc_eva, "incEVA")            \
  F(inc_speed, "incSpeed")        \
  F(inc_jump, "incJump")          \
  F(inc_mhp, "incMHP")            \
  F(inc_mmp, "incMMP")            \
  F(inc_mhp_r, "incMHPr")         \
  F(inc_mmp_r, "incMMPr")

// info/addition/statinc of an equip
struct StatIncAddition {
#define LONEMS_STAT_INC_DECLARE(accessor, key) int32_t accessor = 0;
  LONEMS_STAT_INC_FIELDS(LONEMS_STAT_INC_DECLARE)
#undef LONEMS_STAT_INC_DECLARE
  // nullptr when the block has no con node, which always passes
  const EquipAdditionCondition* condition = nullptr;
};

// Additional::SKILL Init 0x6C6240: the instant death skill CalcDamage reads
struct SkillAddition {
  int32_t skill_id = 0;
  int32_t level = 0;
  const EquipAdditionCondition* condition = nullptr;
};

// Additional::MOBCATEGORY Init 0x6C6390
struct MobCategoryAddition {
  int32_t category = 0;
  int32_t damage = 0;
  const EquipAdditionCondition* condition = nullptr;
};

// Additional::ELEMBOOST Init 0x6C64E0 reads elemVol as "%c%d"
inline constexpr int32_t kNoElemBoostElement = -1;
inline constexpr int32_t kElemBoostElementCount = 9;

struct ElemBoostAddition {
  int32_t element = kNoElemBoostElement;
  int32_t value = 0;
  const EquipAdditionCondition* condition = nullptr;
};

// Additional::CRITICAL Init 0x6C6710
struct CriticalAddition {
  int32_t prob = 0;
  int32_t damage = 0;
  const EquipAdditionCondition* condition = nullptr;
};

// Additional::BOSS Init 0x6C6860
struct BossAddition {
  int32_t prob = 0;
  int32_t damage = 0;
  const EquipAdditionCondition* condition = nullptr;
};

// Additional::KNOCKBACK Init 0x6C7760
struct KnockbackAddition {
  int32_t prob = 0;
  const EquipAdditionCondition* condition = nullptr;
};

// CItemInfo::EQUIPITEM::ADDITION::Load 0x968D90: the blocks
// ValidateAdditionalItemEffect 0x169E300 applies
struct EquipAddition {
  int32_t item_id = 0;
  std::optional<SkillAddition> skill;
  std::optional<MobCategoryAddition> mob_category;
  std::optional<ElemBoostAddition> elem_boost;
  std::optional<CriticalAddition> critical;
  std::optional<BossAddition> boss;
  std::optional<StatIncAddition> stat_inc;
  std::optional<KnockbackAddition> knockback;
  // An elemBoost block: the client asks for elemboost, and whether that
  // lookup ignores case is not traced
  bool unread_elem_boost = false;
};

// EQUIPITEM+1292 in RegisterEquipItemInfo 0x97E068 order
#define LONEMS_VARIABLE_STAT_FIELDS(F) \
  F(inc_pad, "incPAD")                 \
  F(inc_mad, "incMAD")                 \
  F(inc_pdd, "incPDD")                 \
  F(inc_mdd, "incMDD")                 \
  F(inc_acc, "incACC")                 \
  F(inc_eva, "incEVA")                 \
  F(inc_str, "incSTR")                 \
  F(inc_dex, "incDEX")                 \
  F(inc_luk, "incLUK")                 \
  F(inc_int, "incINT")                 \
  F(inc_mhp, "incMHP")                 \
  F(inc_mmp, "incMMP")

// info/variableStat: stats per character level past the equip's reqLevel
struct VariableStat {
  int32_t item_id = 0;
#define LONEMS_VARIABLE_STAT_DECLARE(accessor, key) float accessor = 0;
  LONEMS_VARIABLE_STAT_FIELDS(LONEMS_VARIABLE_STAT_DECLARE)
#undef LONEMS_VARIABLE_STAT_DECLARE
};

// One pet a pet equip fits: a child of the equip's image named by a pet id
struct PetEquipSuit {
  int32_t equip_item_id = 0;
  int32_t pet_index = 0;
};

// CItemInfo::RegisterGrowthOption 0x976DB0 reads the stats in this order
enum class GrowthStat : uint8_t {
  kMhp,
  kMmp,
  kStr,
  kDex,
  kInt,
  kLuk,
  kPad,
  kPdd,
  kMad,
  kMdd,
  kAd,
  kAcc,
  kEva,
  kCraft,
  kSpeed,
  kJump,
  kBdr,
  kImdr,
};

// One stat a growth level raises: inc<Stat>, or inc<Stat>Min .. Max
struct GrowthIncStat {
  GrowthStat stat = GrowthStat::kMhp;
  int32_t min = 0;
  int32_t max = 0;
};

// One Skill or EquipmentSkill row of an Ability
struct GrowthSkill {
  int32_t skill_id = 0;
  int32_t level = 0;
};

// KMST CItemInfo::LevelInfo::Ability: info/level/case/<type>/<level>
struct GrowthAbility {
  int32_t level_up_type = 0;
  // Skill: sub_14CF8F0 0x14D0129 adds the levels to mSkillRecordEx
  std::span<const GrowthSkill> skills;
  // EquipmentSkill: sub_1497790 keeps the highest level in mSkillRecordEx2
  std::span<const GrowthSkill> equipment_skills;
};

// KMST CItemInfo::LevelInfo: info/level/info/<level>
struct GrowthLevelInfo {
  // exp, the nExpRate of the item EXP gain
  int32_t exp_rate = 0;
  int32_t exp_point = 0;
  int32_t exp_dec_point = 0;
  std::span<const GrowthIncStat> inc_stats;
  // Sorted by level up type
  std::span<const GrowthAbility> abilities;
};

// KMST CItemInfo::GROWTHOPTION: an equip's info/level
struct GrowthOption {
  int32_t item_id = 0;
  bool fix_level = false;
  // Set when a level has a point (0x977311), which also sets type 2
  bool level_up_by_point = false;
  int32_t type = 0;
  // anLevelUpTypePool: case index i, prob times each
  std::span<const int32_t> level_up_type_pool;
  // apLevelInfo: level n at n - 1
  std::span<const GrowthLevelInfo> levels;
};

// The DamageByEquipUpgrade groups kept. Etc.wz has 9
inline constexpr size_t kMaxDamageByEquipUpgradeGroups = 32;

// The attack or defend block of a group (sub_975B10). sub_95C9F0 uses type 1
struct EquipUpgradeFormula {
  int32_t type = 0;
  int32_t arg1 = 0;
  int32_t arg2 = 0;
  int32_t arg3 = 0;
  int32_t arg4 = 0;
};

// Etc.wz/DamageByEquipUpgrade.img/<name>: the damage its mobs take and deal
struct DamageByEquipUpgrade {
  std::string_view name;
  EquipUpgradeFormula attack;
  EquipUpgradeFormula defend;
};

// One equip a group lists (sub_975B10 equip/<n>), once per listing
struct EquipUpgradeItem {
  int32_t item_id = 0;
  uint8_t group = 0;
};

// One mob a group lists (sub_975B10 monster/<n>)
struct EquipUpgradeMob {
  int32_t mob_id = 0;
  uint8_t group = 0;
};

// Every item and equip: Item.wz/<folder>/<bundle>.img/<id>, Item.wz/Pet/<id>
// .img and Character.wz/<folder>/<id>.img. Strings view the mapped caches
class ItemInfo {
 public:
  [[nodiscard]] static ItemInfo Load(const WzPackage& item_wz,
                                     const WzPackage& character_wz,
                                     const WzPackage& etc_wz);
  [[nodiscard]] static const ItemInfo& Get();

  ItemInfo(const ItemInfo&) = delete;
  ItemInfo& operator=(const ItemInfo&) = delete;
  ItemInfo(ItemInfo&&) noexcept = default;
  ItemInfo& operator=(ItemInfo&&) noexcept = default;
  ~ItemInfo() = default;

  [[nodiscard]] const ItemTemplate* GetItem(int32_t item_id) const noexcept {
    if (item_hash_mask_ == 0) {
      return nullptr;
    }
    size_t slot =
        (static_cast<uint32_t>(item_id) * 0x9E3779B1U) >> item_hash_shift_;
    for (;;) {
      const uint16_t index = item_hash_[slot];
      if (index == kEmptyHashSlot) {
        return nullptr;
      }
      const ItemTemplate& item = items_[index];
      if (item.item_id_ == item_id) {
        return &item;
      }
      slot = (slot + 1) & item_hash_mask_;
    }
  }
  [[nodiscard]] std::span<const ItemTemplate> items() const noexcept {
    return items_;
  }
  // The EquipItem of an equip (id / 1000000 == 1), nullptr for anything else
  [[nodiscard]] const EquipItem* GetEquipItem(
      const ItemTemplate& item) const noexcept {
    if (!storage_ || item.equip_index_ >= storage_->equip_items.size()) {
      return nullptr;
    }
    const EquipItem& equip = storage_->equip_items[item.equip_index_];
    return equip.item_id == item.item_id_ ? &equip : nullptr;
  }
  [[nodiscard]] std::span<const EquipFixedOptions> equip_fixed_options()
      const noexcept {
    return storage_ != nullptr
               ? std::span<const EquipFixedOptions>(storage_->equip_fixed_options)
               : std::span<const EquipFixedOptions>{};
  }
  [[nodiscard]] const ItemFamiliarPassiveSpec* GetFamiliarPassiveSpec(
      int32_t item_id) const noexcept;
  [[nodiscard]] const SetItemInfo* GetSetItemInfo(int32_t set_item_id) const;
  [[nodiscard]] std::span<const SetItemInfo> set_items() const {
    return set_items_;
  }
  // The sorted, unique ids of every set Effect activeSkill entry
  [[nodiscard]] std::span<const int32_t> set_item_active_skill_ids() const {
    return set_item_active_skill_ids_;
  }
  [[nodiscard]] const EquipAddition* GetEquipAddition(
      int32_t item_id) const noexcept {
    if (equip_addition_hash_mask_ == 0) [[unlikely]] {
      return nullptr;
    }
    size_t slot = (static_cast<uint32_t>(item_id) * 0x9E3779B1U) >>
                  equip_addition_hash_shift_;
    for (;;) {
      const uint16_t entry = equip_addition_hash_[slot];
      if (entry == 0) [[likely]] {
        return nullptr;
      }
      const EquipAddition& addition = equip_additions_[entry - 1U];
      if (addition.item_id == item_id) {
        return &addition;
      }
      slot = (slot + 1U) & equip_addition_hash_mask_;
    }
  }
  [[nodiscard]] std::span<const EquipAddition> equip_additions() const {
    return equip_additions_;
  }
  [[nodiscard]] const VariableStat* GetVariableStat(
      int32_t item_id) const noexcept {
    if (variable_stat_hash_mask_ == 0) [[unlikely]] {
      return nullptr;
    }
    size_t slot = (static_cast<uint32_t>(item_id) * 0x9E3779B1U) >>
                  variable_stat_hash_shift_;
    for (;;) {
      const uint16_t entry = variable_stat_hash_[slot];
      if (entry == 0) [[likely]] {
        return nullptr;
      }
      const VariableStat& stat = variable_stats_[entry - 1U];
      if (stat.item_id == item_id) {
        return &stat;
      }
      slot = (slot + 1U) & variable_stat_hash_mask_;
    }
  }
  [[nodiscard]] std::span<const VariableStat> variable_stats() const {
    return variable_stats_;
  }
  // EQUIPITEM +996, nullptr when the equip has no info/level
  [[nodiscard]] const GrowthOption* GetGrowthOption(int32_t item_id) const;
  [[nodiscard]] std::span<const GrowthOption> growth_options() const {
    return growth_options_;
  }
  // CItemInfo::EQUIPITEM::IsItemSuitedForPet 0x5B2C90
  [[nodiscard]] bool IsItemSuitedForPet(int32_t equip_item_id,
                                        int32_t pet_item_id) const;
  [[nodiscard]] std::span<const DamageByEquipUpgrade> damage_by_equip_upgrades()
      const {
    return damage_by_equip_upgrades_;
  }
  // sub_950070: the DamageByEquipUpgrade group whose monster list has the mob
  [[nodiscard]] std::optional<uint8_t> FindDamageByEquipUpgrade(
      int32_t mob_id) const;
  // sub_166DBF0: the groups whose equip list has the item
  [[nodiscard]] std::span<const EquipUpgradeItem> GetEquipUpgradeItems(
      int32_t item_id) const noexcept {
    if (equip_upgrade_hash_mask_ == 0) [[unlikely]] {
      return {};
    }
    size_t slot = (static_cast<uint32_t>(item_id) * 0x9E3779B1U) >>
                  equip_upgrade_hash_shift_;
    for (;;) {
      const EquipUpgradeHashSlot entry = equip_upgrade_hash_[slot];
      if (entry.count == 0) [[likely]] {
        return {};
      }
      if (equip_upgrade_items_[entry.offset].item_id == item_id) {
        return std::span(equip_upgrade_items_)
            .subspan(entry.offset, entry.count);
      }
      slot = (slot + 1U) & equip_upgrade_hash_mask_;
    }
  }

 private:
  ItemInfo() = default;

  struct PendingAdditionNodes;
  struct PendingGrowthNode;
  struct EquipUpgradeHashSlot {
    uint16_t offset = 0;
    uint16_t count = 0;
  };

  void LoadSetItemInfo(WzProperty set_item_info_img);
  void LoadEquipAdditions(std::span<const PendingAdditionNodes> nodes);
  void LoadGrowthOptions(std::span<const PendingGrowthNode> nodes);
  void LoadDamageByEquipUpgrade(WzProperty damage_by_equip_upgrade_img);

  class Builder;

  static constexpr uint16_t kEmptyHashSlot = 0xFFFF;

  std::unique_ptr<detail::ItemStorage> storage_;
  std::vector<ItemTemplate> items_;
  std::vector<uint16_t> item_hash_;
  size_t item_hash_mask_ = 0;
  uint8_t item_hash_shift_ = 0;
  std::vector<SetItemInfo> set_items_;
  std::vector<SetItemPart> set_item_parts_;
  std::vector<SetItemEffect> set_item_effects_;
  std::vector<SetItemOption> set_item_options_;
  std::vector<SetItemActiveSkill> set_item_active_skills_;
  std::vector<SetItemMobDamage> set_item_mob_damages_;
  std::vector<int32_t> set_item_active_skill_ids_;
  std::vector<int32_t> set_item_ids_;
  std::vector<EquipAddition> equip_additions_;
  std::vector<uint16_t> equip_addition_hash_;
  size_t equip_addition_hash_mask_ = 0;
  uint8_t equip_addition_hash_shift_ = 0;
  std::vector<EquipAdditionCondition> addition_conditions_;
  std::vector<int32_t> addition_jobs_;
  std::vector<VariableStat> variable_stats_;
  std::vector<uint16_t> variable_stat_hash_;
  size_t variable_stat_hash_mask_ = 0;
  uint8_t variable_stat_hash_shift_ = 0;
  std::vector<PetEquipSuit> pet_equip_suits_;
  // Sorted by item id
  std::vector<GrowthOption> growth_options_;
  std::vector<GrowthLevelInfo> growth_levels_;
  std::vector<GrowthIncStat> growth_inc_stats_;
  std::vector<GrowthAbility> growth_abilities_;
  std::vector<GrowthSkill> growth_skills_;
  std::vector<int32_t> growth_level_up_type_pool_;
  std::vector<DamageByEquipUpgrade> damage_by_equip_upgrades_;
  // Sorted by item id, then by group
  std::vector<EquipUpgradeItem> equip_upgrade_items_;
  std::vector<EquipUpgradeHashSlot> equip_upgrade_hash_;
  size_t equip_upgrade_hash_mask_ = 0;
  uint8_t equip_upgrade_hash_shift_ = 0;
  // Sorted by mob id
  std::vector<EquipUpgradeMob> equip_upgrade_mobs_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_ITEM_INFO_H_
