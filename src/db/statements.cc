#include "db/statements.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace lonems::db {

namespace {

struct StatementDefinition {
  StatementId id;
  std::string_view sql;
};

constexpr std::array<StatementDefinition, kStatementCount> kStatements{{
    {.id = StatementId::kSelectSchemaVersion,
     .sql = "SELECT version FROM schema_version WHERE id = 1"},
    {.id = StatementId::kSelectAccountByName,
     .sql = "SELECT id, name, password_hash, pic_hash, pin_hash, gender, "
            "grade_code, sub_grade_code, vip_grade, country_id, purchase_exp, "
            "reg_stat_id, use_day, login_flag_1340, "
            "character_slots, buy_char_count, rename_count, nx_credit, "
            "nx_prepaid, maple_point, block_reason, "
            "block_expire, chat_block_reason, chat_unblock_at, last_login_at, "
            "last_logout_at, created_at FROM accounts WHERE name = "
            "?"},
    {.id = StatementId::kInsertAccount,
     .sql = "INSERT INTO accounts (name, password_hash, created_at) VALUES (?, "
            "?, ?)"},
    {.id = StatementId::kUpdateAccountLastLogin,
     .sql = "UPDATE accounts SET last_login_ip = ?, last_login_at = ? WHERE id "
            "= ?"},
    {.id = StatementId::kUpdateAccountGender,
     .sql = "UPDATE accounts SET gender = ? WHERE id = ?"},
    {.id = StatementId::kUpdateAccountPinHash,
     .sql = "UPDATE accounts SET pin_hash = ? WHERE id = ?"},
    {.id = StatementId::kSelectCharactersByAccountWorld,
     .sql =
         "SELECT id, account_id, world_id, name, gender, skin, face, hair, "
         "mix_base_hair_color, mix_add_hair_color, mix_hair_base_prob, level, "
         "job, str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, extend_sp, "
         "exp, pop, money, wp, value_204, field_id, portal, value_258, "
         "sub_job, def_face_acc, fatigue, last_fatigue_update_time, "
         "charisma_exp, insight_exp, will_exp, craft_exp, sense_exp, "
         "charm_exp, day_limit_charisma, day_limit_insight, day_limit_will, "
         "day_limit_craft, day_limit_sense, day_limit_charm, "
         "day_limit_charm_by_cash_pr, day_limit_charm_by_cash_pr_at, pvp_exp, "
         "pvp_grade, pvp_point, pvp_mode_level, pvp_mode_type, event_point, "
         "alba_activity_id, alba_start_time, alba_duration, "
         "alba_special_reward, character_card, equip_slot_count, "
         "consume_slot_count, install_slot_count, etc_slot_count, "
         "cash_slot_count, zero_is_beta, zero_link_cash_part, zero_sub_hp, "
         "zero_sub_mp, zero_sub_skin, zero_sub_hair, zero_sub_face, "
         "zero_sub_max_hp, zero_sub_max_mp, zero_mix_base_hair_color, "
         "zero_mix_add_hair_color, zero_mix_hair_base_prob, on_family, "
         "tot_rank, tot_rank_gap, world_rank, world_rank_gap, "
         "reserved_delete_at, created_at, save_seq FROM characters WHERE "
         "account_id = ? AND world_id = ? ORDER BY id"},
    {.id = StatementId::kSelectLookItemsByAccountWorld,
     .sql =
         "SELECT sn, character_id, inventory_type, position, item_slot_type, "
         "item_id, cash_item_sn, date_expire, bag_index, title, number, "
         "attribute, equipped_at, prev_bonus_exp_rate, ruc, cuc, str, dex, "
         "int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, eva, craft, "
         "speed, jump, level_up_type, level, exp, durability, iuc, pvp_damage, "
         "reduce_req, special_attribute, durability_max, inc_req, "
         "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, "
         "ex_grade_option, item_state, grade, chuc, option1, option2, option3, "
         "option4, option5, option6, option7, socket_state, socket1, socket2, "
         "socket3, soul_option_id, soul_socket_id, soul_option, "
         "cash_option_sn, cash_option_expire, cash_option_grade, cash_option1, "
         "cash_option2, cash_option3, pet_name, pet_level, tameness, "
         "repleteness, date_dead, pet_attribute, pet_skill, remain_life, "
         "active_state, auto_buff_skill, pet_hue, giant_rate FROM items WHERE "
         "character_id IN (SELECT id FROM characters WHERE account_id = ? AND "
         "world_id = ?) AND (position < 0 OR (inventory_type = 5 AND "
         "active_state > 0)) ORDER BY character_id, inventory_type, position"},
    {.id = StatementId::kSelectQuestRecordsExByAccountWorld,
     .sql = "SELECT character_id, quest_id, value FROM quest_records_ex WHERE "
            "character_id IN (SELECT id FROM characters WHERE account_id = ? "
            "AND world_id = ?) ORDER BY character_id, quest_id"},
    {.id = StatementId::kSelectCharacterById,
     .sql =
         "SELECT id, account_id, world_id, name, gender, skin, face, hair, "
         "mix_base_hair_color, mix_add_hair_color, mix_hair_base_prob, level, "
         "job, str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, extend_sp, "
         "exp, pop, money, wp, value_204, field_id, portal, value_258, "
         "sub_job, def_face_acc, fatigue, last_fatigue_update_time, "
         "charisma_exp, insight_exp, will_exp, craft_exp, sense_exp, "
         "charm_exp, day_limit_charisma, day_limit_insight, day_limit_will, "
         "day_limit_craft, day_limit_sense, day_limit_charm, "
         "day_limit_charm_by_cash_pr, day_limit_charm_by_cash_pr_at, pvp_exp, "
         "pvp_grade, pvp_point, pvp_mode_level, pvp_mode_type, event_point, "
         "alba_activity_id, alba_start_time, alba_duration, "
         "alba_special_reward, character_card, equip_slot_count, "
         "consume_slot_count, install_slot_count, etc_slot_count, "
         "cash_slot_count, zero_is_beta, zero_link_cash_part, zero_sub_hp, "
         "zero_sub_mp, zero_sub_skin, zero_sub_hair, zero_sub_face, "
         "zero_sub_max_hp, zero_sub_max_mp, zero_mix_base_hair_color, "
         "zero_mix_add_hair_color, zero_mix_hair_base_prob, on_family, "
         "tot_rank, tot_rank_gap, world_rank, world_rank_gap, "
         "reserved_delete_at, created_at, save_seq FROM characters WHERE id = "
         "?"},
    {.id = StatementId::kSelectItemsByCharacter,
     .sql =
         "SELECT sn, character_id, inventory_type, position, item_slot_type, "
         "item_id, cash_item_sn, date_expire, bag_index, title, number, "
         "attribute, equipped_at, prev_bonus_exp_rate, ruc, cuc, str, dex, "
         "int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, eva, craft, "
         "speed, jump, level_up_type, level, exp, durability, iuc, pvp_damage, "
         "reduce_req, special_attribute, durability_max, inc_req, "
         "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, "
         "ex_grade_option, item_state, grade, chuc, option1, option2, option3, "
         "option4, option5, option6, option7, socket_state, socket1, socket2, "
         "socket3, soul_option_id, soul_socket_id, soul_option, "
         "cash_option_sn, cash_option_expire, cash_option_grade, cash_option1, "
         "cash_option2, cash_option3, pet_name, pet_level, tameness, "
         "repleteness, date_dead, pet_attribute, pet_skill, remain_life, "
         "active_state, auto_buff_skill, pet_hue, giant_rate FROM items WHERE "
         "character_id = ? ORDER BY inventory_type, position"},
    {.id = StatementId::kSelectSkillRecordsByCharacter,
     .sql = "SELECT character_id, skill_id, level, master_level, date_expire "
            "FROM skill_records WHERE character_id = ? ORDER BY skill_id"},
    {.id = StatementId::kSelectQuestRecordsByCharacter,
     .sql = "SELECT character_id, quest_id, state, value, date_complete FROM "
            "quest_records WHERE character_id = ? ORDER BY quest_id"},
    {.id = StatementId::kSelectQuestRecordsExByCharacter,
     .sql = "SELECT character_id, quest_id, value FROM quest_records_ex WHERE "
            "character_id = ? ORDER BY quest_id"},
    {.id = StatementId::kInsertCharacter,
     .sql =
         "INSERT INTO characters (account_id, world_id, name, gender, skin, "
         "face, hair, mix_base_hair_color, mix_add_hair_color, "
         "mix_hair_base_prob, level, job, str, dex, int_, luk, hp, max_hp, mp, "
         "max_mp, ap, sp, extend_sp, exp, pop, money, wp, value_204, field_id, "
         "portal, value_258, sub_job, def_face_acc, fatigue, "
         "last_fatigue_update_time, charisma_exp, insight_exp, will_exp, "
         "craft_exp, sense_exp, charm_exp, day_limit_charisma, "
         "day_limit_insight, day_limit_will, day_limit_craft, day_limit_sense, "
         "day_limit_charm, day_limit_charm_by_cash_pr, "
         "day_limit_charm_by_cash_pr_at, pvp_exp, pvp_grade, pvp_point, "
         "pvp_mode_level, pvp_mode_type, event_point, alba_activity_id, "
         "alba_start_time, alba_duration, alba_special_reward, character_card, "
         "equip_slot_count, consume_slot_count, install_slot_count, "
         "etc_slot_count, cash_slot_count, zero_is_beta, zero_link_cash_part, "
         "zero_sub_hp, zero_sub_mp, zero_sub_skin, zero_sub_hair, "
         "zero_sub_face, zero_sub_max_hp, zero_sub_max_mp, "
         "zero_mix_base_hair_color, zero_mix_add_hair_color, "
         "zero_mix_hair_base_prob, on_family, tot_rank, tot_rank_gap, "
         "world_rank, world_rank_gap, reserved_delete_at, created_at, "
         "save_seq) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
    {.id = StatementId::kUpdateCharacter,
     .sql =
         "UPDATE characters SET name = ?, gender = ?, skin = ?, face = ?, hair "
         "= ?, mix_base_hair_color = ?, mix_add_hair_color = ?, "
         "mix_hair_base_prob = ?, level = ?, job = ?, str = ?, dex = ?, int_ = "
         "?, luk = ?, hp = ?, max_hp = ?, mp = ?, max_mp = ?, ap = ?, sp = ?, "
         "extend_sp = ?, exp = ?, pop = ?, money = ?, wp = ?, value_204 = ?, "
         "field_id = ?, portal = ?, value_258 = ?, sub_job = ?, def_face_acc = "
         "?, fatigue = ?, last_fatigue_update_time = ?, charisma_exp = ?, "
         "insight_exp = ?, will_exp = ?, craft_exp = ?, sense_exp = ?, "
         "charm_exp = ?, day_limit_charisma = ?, day_limit_insight = ?, "
         "day_limit_will = ?, day_limit_craft = ?, day_limit_sense = ?, "
         "day_limit_charm = ?, day_limit_charm_by_cash_pr = ?, "
         "day_limit_charm_by_cash_pr_at = ?, pvp_exp = ?, pvp_grade = ?, "
         "pvp_point = ?, pvp_mode_level = ?, pvp_mode_type = ?, event_point = "
         "?, alba_activity_id = ?, alba_start_time = ?, alba_duration = ?, "
         "alba_special_reward = ?, character_card = ?, equip_slot_count = ?, "
         "consume_slot_count = ?, install_slot_count = ?, etc_slot_count = ?, "
         "cash_slot_count = ?, zero_is_beta = ?, zero_link_cash_part = ?, "
         "zero_sub_hp = ?, zero_sub_mp = ?, zero_sub_skin = ?, zero_sub_hair = "
         "?, zero_sub_face = ?, zero_sub_max_hp = ?, zero_sub_max_mp = ?, "
         "zero_mix_base_hair_color = ?, zero_mix_add_hair_color = ?, "
         "zero_mix_hair_base_prob = ?, on_family = ?, tot_rank = ?, "
         "tot_rank_gap = ?, world_rank = ?, world_rank_gap = ?, "
         "reserved_delete_at = ?, save_seq = ? WHERE id = ? AND save_seq < ?"},
    {.id = StatementId::kDeleteItemsByCharacter,
     .sql = "DELETE FROM items WHERE character_id = ?"},
    {.id = StatementId::kInsertItem,
     .sql =
         "INSERT INTO items (sn, character_id, inventory_type, position, "
         "item_slot_type, item_id, cash_item_sn, date_expire, bag_index, "
         "title, number, attribute, equipped_at, prev_bonus_exp_rate, ruc, "
         "cuc, str, dex, int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, "
         "eva, craft, speed, jump, level_up_type, level, exp, durability, iuc, "
         "pvp_damage, reduce_req, special_attribute, durability_max, inc_req, "
         "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, "
         "ex_grade_option, item_state, grade, chuc, option1, option2, option3, "
         "option4, option5, option6, option7, socket_state, socket1, socket2, "
         "socket3, soul_option_id, soul_socket_id, soul_option, "
         "cash_option_sn, cash_option_expire, cash_option_grade, cash_option1, "
         "cash_option2, cash_option3, pet_name, pet_level, tameness, "
         "repleteness, date_dead, pet_attribute, pet_skill, remain_life, "
         "active_state, auto_buff_skill, pet_hue, giant_rate) VALUES (?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
         "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
    {.id = StatementId::kDeleteSkillRecordsByCharacter,
     .sql = "DELETE FROM skill_records WHERE character_id = ?"},
    {.id = StatementId::kInsertSkillRecord,
     .sql = "INSERT INTO skill_records (character_id, skill_id, level, "
            "master_level, date_expire) VALUES (?, ?, ?, ?, ?)"},
    {.id = StatementId::kDeleteQuestRecordsByCharacter,
     .sql = "DELETE FROM quest_records WHERE character_id = ?"},
    {.id = StatementId::kInsertQuestRecord,
     .sql = "INSERT INTO quest_records (character_id, quest_id, state, value, "
            "date_complete) VALUES (?, ?, ?, ?, ?)"},
    {.id = StatementId::kDeleteQuestRecordsExByCharacter,
     .sql = "DELETE FROM quest_records_ex WHERE character_id = ?"},
    {.id = StatementId::kInsertQuestRecordEx,
     .sql = "INSERT INTO quest_records_ex (character_id, quest_id, value) "
            "VALUES (?, ?, ?)"},
    {.id = StatementId::kSelectNextItemSnBlock,
     .sql = "SELECT NEXT VALUE FOR item_sn_sequence"},
}};

constexpr bool StatementsInOrder() {
  for (size_t i = 0; i < kStatements.size(); ++i) {
    if (static_cast<size_t>(kStatements[i].id) != i) {
      return false;
    }
  }
  return true;
}

static_assert(StatementsInOrder(),
              "kStatements must list every StatementId in enum order");

}  // namespace

std::string_view StatementSql(StatementId id) {
  return kStatements[static_cast<size_t>(id)].sql;
}

}  // namespace lonems::db
