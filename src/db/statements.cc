#include "db/statements.h"

#include <array>
#include <cstddef>
#include <string_view>

#include "db/character_record_tables.h"
#include "db/key_mapped_tables.h"

namespace lonems::db {

namespace {

struct StatementDefinition {
  StatementId id;
  std::string_view sql;
};

constexpr std::array<StatementDefinition, kStatementCount> kStatements{
    {{.id = StatementId::kSelectSchemaVersion,
      .sql = "SELECT version FROM schema_version WHERE id = 1"},
     {.id = StatementId::kSelectAccountByName,
      .sql = "SELECT id, name, password_hash, pic_hash, pin_hash, gender, "
             "grade_code, sub_grade_code, vip_grade, country_id, purchase_exp, "
             "reg_stat_id, use_day, is_begining_user, "
             "character_slots, buy_char_count, rename_count, nx_credit, "
             "nx_prepaid, maple_point, reward_point, block_reason, "
             "block_expire, chat_block_reason, chat_unblock_at, last_login_at, "
             "last_logout_at, created_at FROM accounts WHERE "
             "name = "
             "?"},
     {.id = StatementId::kSelectAccountServices,
      .sql = "SELECT scope, service, expires_at FROM account_services WHERE "
             "account_id = ? ORDER BY scope, service"},
     {.id = StatementId::kUpsertAccountService,
      .sql = "INSERT INTO account_services (account_id, scope, service, "
             "expires_at) VALUES (?, ?, ?, ?) ON DUPLICATE KEY UPDATE "
             "expires_at = GREATEST(expires_at, VALUES(expires_at))"},
     {.id = StatementId::kRenameDonorCharacter,
      .sql = "UPDATE characters SET name = ? WHERE id = ? AND EXISTS (SELECT 1 "
             "FROM account_world_points WHERE account_id = ? AND world_id = ? "
             "AND donation_point >= ?)"},
     {.id = StatementId::kInsertAccount,
      .sql =
          "INSERT INTO accounts (name, password_hash, created_at) VALUES (?, "
          "?, ?)"},
     {.id = StatementId::kUpdateAccountLastLogin,
      .sql = "UPDATE accounts SET last_login_ip = ?, last_login_at = ?, "
             "last_machine_id = ? WHERE id = ?"},
     {.id = StatementId::kUpdateAccountGender,
      .sql = "UPDATE accounts SET gender = ? WHERE id = ?"},
     {.id = StatementId::kUpdateAccountPinHash,
      .sql = "UPDATE accounts SET pin_hash = ? WHERE id = ?"},
     {.id = StatementId::kUpdateAccountPicHash,
      .sql = "UPDATE accounts SET pic_hash = ? WHERE id = ?"},
     {.id = StatementId::kUpdateAccountBlock,
      .sql = "UPDATE accounts SET block_reason = ?, block_expire = ? WHERE id "
             "= ?"},
     {.id = StatementId::kSelectAccountLastMachineId,
      .sql = "SELECT last_machine_id FROM accounts WHERE id = ?"},
     {.id = StatementId::kSelectAccountsByLastMachineId,
      .sql = "SELECT id FROM accounts WHERE last_machine_id = ? ORDER BY id "
             "LIMIT ?"},
     {.id = StatementId::kSelectActiveMachineBlock,
      .sql = "SELECT block_reason, block_expire FROM machine_blocks WHERE "
             "machine_id = ? AND block_expire > ?"},
     {.id = StatementId::kUpsertMachineBlock,
      .sql = "INSERT INTO machine_blocks (machine_id, block_reason, "
             "block_expire, account_id, blocked_at) VALUES (?, ?, ?, ?, ?) ON "
             "DUPLICATE KEY UPDATE block_reason = VALUES(block_reason), "
             "block_expire = VALUES(block_expire), account_id = "
             "VALUES(account_id), blocked_at = VALUES(blocked_at)"},
     {.id = StatementId::kDeleteMachineBlocksOfAccount,
      .sql = "DELETE FROM machine_blocks WHERE account_id = ? OR machine_id = "
             "(SELECT last_machine_id FROM accounts WHERE id = ?)"},
     {.id = StatementId::kCountActiveMachineBlocksOfAccount,
      .sql = "SELECT COUNT(*) FROM machine_blocks WHERE (account_id = ? OR "
             "machine_id = (SELECT last_machine_id FROM accounts WHERE id = "
             "?)) AND block_expire > ?"},
     {.id = StatementId::kSelectCharactersByAccountWorld,
      .sql =
          "SELECT id, account_id, world_id, name, gender, skin, face, hair, "
          "mix_base_hair_color, mix_add_hair_color, mix_hair_base_prob, level, "
          "job, str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, "
          "extend_sp, "
          "exp, pop, money, wp, temp_exp, field_id, portal, unknown_258, "
          "sub_job, def_face_acc, fatigue, last_fatigue_update_time, "
          "charisma_exp, insight_exp, will_exp, craft_exp, sense_exp, "
          "charm_exp, day_limit_charisma, day_limit_insight, day_limit_will, "
          "day_limit_craft, day_limit_sense, day_limit_charm, "
          "day_limit_charm_by_cash_pr, day_limit_charm_by_cash_pr_at, pvp_exp, "
          "pvp_grade, pvp_point, pvp_mode_level, pvp_mode_type, event_point, "
          "alba_activity_id, alba_start_time, alba_duration, "
          "alba_special_reward, equip_slot_count, "
          "consume_slot_count, install_slot_count, etc_slot_count, "
          "cash_slot_count, zero_is_beta, zero_link_cash_part, zero_sub_hp, "
          "zero_sub_mp, zero_sub_skin, zero_sub_hair, zero_sub_face, "
          "zero_sub_max_hp, zero_sub_max_mp, zero_mix_base_hair_color, "
          "zero_mix_add_hair_color, zero_mix_hair_base_prob, on_family, "
          "tot_rank, tot_rank_gap, world_rank, world_rank_gap, "
          "reserved_delete_at, trade_money_day, trade_money_today, created_at, "
          "save_seq FROM characters WHERE "
          "account_id = ? AND world_id = ? ORDER BY id"},
     {.id = StatementId::kSelectLookItemsByAccountWorld,
      .sql =
          "SELECT sn, character_id, inventory_type, position, item_slot_type, "
          "item_id, cash_item_sn, date_expire, bag_index, title, number, "
          "attribute, equipped_at, prev_bonus_exp_rate, ruc, cuc, str, dex, "
          "int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, eva, craft, "
          "speed, jump, level_up_type, level, exp, durability, iuc, "
          "pvp_damage, "
          "reduce_req, special_attribute, durability_max, inc_req, "
          "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, "
          "ex_grade_option, item_state, grade, chuc, option1, option2, "
          "option3, "
          "option4, option5, option6, option7, socket_state, socket1, socket2, "
          "socket3, soul_option_id, soul_socket_id, soul_option, "
          "cash_option_sn, cash_option_expire, cash_option_grade, "
          "cash_option1, "
          "cash_option2, cash_option3, pet_name, pet_level, tameness, "
          "repleteness, date_dead, pet_attribute, pet_skill, remain_life, "
          "active_state, auto_buff_skill, pet_hue, giant_rate, "
          "pet_exception_list, android_skin, android_hair, android_face, "
          "android_name, donor_slots FROM items WHERE "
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
          "job, str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, "
          "extend_sp, "
          "exp, pop, money, wp, temp_exp, field_id, portal, unknown_258, "
          "sub_job, def_face_acc, fatigue, last_fatigue_update_time, "
          "charisma_exp, insight_exp, will_exp, craft_exp, sense_exp, "
          "charm_exp, day_limit_charisma, day_limit_insight, day_limit_will, "
          "day_limit_craft, day_limit_sense, day_limit_charm, "
          "day_limit_charm_by_cash_pr, day_limit_charm_by_cash_pr_at, pvp_exp, "
          "pvp_grade, pvp_point, pvp_mode_level, pvp_mode_type, event_point, "
          "alba_activity_id, alba_start_time, alba_duration, "
          "alba_special_reward, equip_slot_count, "
          "consume_slot_count, install_slot_count, etc_slot_count, "
          "cash_slot_count, zero_is_beta, zero_link_cash_part, zero_sub_hp, "
          "zero_sub_mp, zero_sub_skin, zero_sub_hair, zero_sub_face, "
          "zero_sub_max_hp, zero_sub_max_mp, zero_mix_base_hair_color, "
          "zero_mix_add_hair_color, zero_mix_hair_base_prob, on_family, "
          "tot_rank, tot_rank_gap, world_rank, world_rank_gap, "
          "reserved_delete_at, trade_money_day, trade_money_today, created_at, "
          "save_seq FROM characters WHERE id = "
          "?"},
     {.id = StatementId::kSelectItemsByCharacter,
      .sql =
          "SELECT sn, character_id, inventory_type, position, item_slot_type, "
          "item_id, cash_item_sn, date_expire, bag_index, title, number, "
          "attribute, equipped_at, prev_bonus_exp_rate, ruc, cuc, str, dex, "
          "int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, eva, craft, "
          "speed, jump, level_up_type, level, exp, durability, iuc, "
          "pvp_damage, "
          "reduce_req, special_attribute, durability_max, inc_req, "
          "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, "
          "ex_grade_option, item_state, grade, chuc, option1, option2, "
          "option3, "
          "option4, option5, option6, option7, socket_state, socket1, socket2, "
          "socket3, soul_option_id, soul_socket_id, soul_option, "
          "cash_option_sn, cash_option_expire, cash_option_grade, "
          "cash_option1, "
          "cash_option2, cash_option3, pet_name, pet_level, tameness, "
          "repleteness, date_dead, pet_attribute, pet_skill, remain_life, "
          "active_state, auto_buff_skill, pet_hue, giant_rate, "
          "pet_exception_list, android_skin, android_hair, android_face, "
          "android_name, donor_slots FROM items WHERE "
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
          "mix_hair_base_prob, level, job, str, dex, int_, luk, hp, max_hp, "
          "mp, "
          "max_mp, ap, sp, extend_sp, exp, pop, money, wp, temp_exp, "
          "field_id, "
          "portal, unknown_258, sub_job, def_face_acc, fatigue, "
          "last_fatigue_update_time, charisma_exp, insight_exp, will_exp, "
          "craft_exp, sense_exp, charm_exp, day_limit_charisma, "
          "day_limit_insight, day_limit_will, day_limit_craft, "
          "day_limit_sense, "
          "day_limit_charm, day_limit_charm_by_cash_pr, "
          "day_limit_charm_by_cash_pr_at, pvp_exp, pvp_grade, pvp_point, "
          "pvp_mode_level, pvp_mode_type, event_point, alba_activity_id, "
          "alba_start_time, alba_duration, alba_special_reward, "
          "equip_slot_count, consume_slot_count, install_slot_count, "
          "etc_slot_count, cash_slot_count, zero_is_beta, zero_link_cash_part, "
          "zero_sub_hp, zero_sub_mp, zero_sub_skin, zero_sub_hair, "
          "zero_sub_face, zero_sub_max_hp, zero_sub_max_mp, "
          "zero_mix_base_hair_color, zero_mix_add_hair_color, "
          "zero_mix_hair_base_prob, on_family, tot_rank, tot_rank_gap, "
          "world_rank, world_rank_gap, reserved_delete_at, trade_money_day, "
          "trade_money_today, created_at, "
          "save_seq) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kUpdateCharacter,
      .sql =
          "UPDATE characters SET name = ?, gender = ?, skin = ?, face = ?, "
          "hair "
          "= ?, mix_base_hair_color = ?, mix_add_hair_color = ?, "
          "mix_hair_base_prob = ?, level = ?, job = ?, str = ?, dex = ?, int_ "
          "= "
          "?, luk = ?, hp = ?, max_hp = ?, mp = ?, max_mp = ?, ap = ?, sp = ?, "
          "extend_sp = ?, exp = ?, pop = ?, money = ?, wp = ?, temp_exp = ?, "
          "field_id = ?, portal = ?, unknown_258 = ?, sub_job = ?, "
          "def_face_acc "
          "= "
          "?, fatigue = ?, last_fatigue_update_time = ?, charisma_exp = ?, "
          "insight_exp = ?, will_exp = ?, craft_exp = ?, sense_exp = ?, "
          "charm_exp = ?, day_limit_charisma = ?, day_limit_insight = ?, "
          "day_limit_will = ?, day_limit_craft = ?, day_limit_sense = ?, "
          "day_limit_charm = ?, day_limit_charm_by_cash_pr = ?, "
          "day_limit_charm_by_cash_pr_at = ?, pvp_exp = ?, pvp_grade = ?, "
          "pvp_point = ?, pvp_mode_level = ?, pvp_mode_type = ?, event_point = "
          "?, alba_activity_id = ?, alba_start_time = ?, alba_duration = ?, "
          "alba_special_reward = ?, equip_slot_count = ?, "
          "consume_slot_count = ?, install_slot_count = ?, etc_slot_count = ?, "
          "cash_slot_count = ?, zero_is_beta = ?, zero_link_cash_part = ?, "
          "zero_sub_hp = ?, zero_sub_mp = ?, zero_sub_skin = ?, zero_sub_hair "
          "= "
          "?, zero_sub_face = ?, zero_sub_max_hp = ?, zero_sub_max_mp = ?, "
          "zero_mix_base_hair_color = ?, zero_mix_add_hair_color = ?, "
          "zero_mix_hair_base_prob = ?, on_family = ?, tot_rank = ?, "
          "tot_rank_gap = ?, world_rank = ?, world_rank_gap = ?, "
          "reserved_delete_at = ?, trade_money_day = ?, trade_money_today = ?, "
          "save_seq = ? WHERE id = ? AND save_seq < ?"},
     {.id = StatementId::kDeleteItemsByCharacter,
      .sql = "DELETE FROM items WHERE character_id = ?"},
     {.id = StatementId::kInsertItem,
      .sql =
          "INSERT INTO items (sn, character_id, inventory_type, position, "
          "item_slot_type, item_id, cash_item_sn, date_expire, bag_index, "
          "title, number, attribute, equipped_at, prev_bonus_exp_rate, ruc, "
          "cuc, str, dex, int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, "
          "eva, craft, speed, jump, level_up_type, level, exp, durability, "
          "iuc, "
          "pvp_damage, reduce_req, special_attribute, durability_max, inc_req, "
          "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, "
          "ex_grade_option, item_state, grade, chuc, option1, option2, "
          "option3, "
          "option4, option5, option6, option7, socket_state, socket1, socket2, "
          "socket3, soul_option_id, soul_socket_id, soul_option, "
          "cash_option_sn, cash_option_expire, cash_option_grade, "
          "cash_option1, "
          "cash_option2, cash_option3, pet_name, pet_level, tameness, "
          "repleteness, date_dead, pet_attribute, pet_skill, remain_life, "
          "active_state, auto_buff_skill, pet_hue, giant_rate, "
          "pet_exception_list, android_skin, android_hair, android_face, "
          "android_name, donor_slots) "
          "VALUES (?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
          " ON DUPLICATE KEY UPDATE character_id = VALUES(character_id), "
          "trunk_account_id = NULL, trunk_world_id = NULL, shop_account_id = "
          "NULL, shop_world_id = NULL, inventory_type = "
          "VALUES(inventory_type), position = VALUES(position), "
          "item_slot_type = VALUES(item_slot_type), item_id = "
          "VALUES(item_id), cash_item_sn = VALUES(cash_item_sn), date_expire "
          "= VALUES(date_expire), bag_index = VALUES(bag_index), title = "
          "VALUES(title), number = VALUES(number), attribute = "
          "VALUES(attribute), equipped_at = VALUES(equipped_at), "
          "prev_bonus_exp_rate = VALUES(prev_bonus_exp_rate), ruc = "
          "VALUES(ruc), cuc = VALUES(cuc), str = VALUES(str), dex = "
          "VALUES(dex), int_ = VALUES(int_), luk = VALUES(luk), max_hp = "
          "VALUES(max_hp), max_mp = VALUES(max_mp), pad = VALUES(pad), mad = "
          "VALUES(mad), pdd = VALUES(pdd), mdd = VALUES(mdd), acc = "
          "VALUES(acc), eva = VALUES(eva), craft = VALUES(craft), speed = "
          "VALUES(speed), jump = VALUES(jump), level_up_type = "
          "VALUES(level_up_type), level = VALUES(level), exp = VALUES(exp), "
          "durability = VALUES(durability), iuc = VALUES(iuc), pvp_damage = "
          "VALUES(pvp_damage), reduce_req = VALUES(reduce_req), "
          "special_attribute = VALUES(special_attribute), durability_max = "
          "VALUES(durability_max), inc_req = VALUES(inc_req), growth_enchant "
          "= VALUES(growth_enchant), ps_enchant = VALUES(ps_enchant), bdr = "
          "VALUES(bdr), imdr = VALUES(imdr), dam_r = VALUES(dam_r), stat_r = "
          "VALUES(stat_r), cuttable = VALUES(cuttable), ex_grade_option = "
          "VALUES(ex_grade_option), item_state = VALUES(item_state), grade = "
          "VALUES(grade), chuc = VALUES(chuc), option1 = VALUES(option1), "
          "option2 = VALUES(option2), option3 = VALUES(option3), option4 = "
          "VALUES(option4), option5 = VALUES(option5), option6 = "
          "VALUES(option6), option7 = VALUES(option7), socket_state = "
          "VALUES(socket_state), socket1 = VALUES(socket1), socket2 = "
          "VALUES(socket2), socket3 = VALUES(socket3), soul_option_id = "
          "VALUES(soul_option_id), soul_socket_id = VALUES(soul_socket_id), "
          "soul_option = VALUES(soul_option), cash_option_sn = "
          "VALUES(cash_option_sn), cash_option_expire = "
          "VALUES(cash_option_expire), cash_option_grade = "
          "VALUES(cash_option_grade), cash_option1 = VALUES(cash_option1), "
          "cash_option2 = VALUES(cash_option2), cash_option3 = "
          "VALUES(cash_option3), pet_name = VALUES(pet_name), pet_level = "
          "VALUES(pet_level), tameness = VALUES(tameness), repleteness = "
          "VALUES(repleteness), date_dead = VALUES(date_dead), pet_attribute "
          "= VALUES(pet_attribute), pet_skill = VALUES(pet_skill), "
          "remain_life = VALUES(remain_life), active_state = "
          "VALUES(active_state), auto_buff_skill = VALUES(auto_buff_skill), "
          "pet_hue = VALUES(pet_hue), giant_rate = VALUES(giant_rate), "
          "pet_exception_list = VALUES(pet_exception_list), android_skin = "
          "VALUES(android_skin), android_hair = VALUES(android_hair), "
          "android_face = VALUES(android_face), android_name = "
          "VALUES(android_name), donor_slots = VALUES(donor_slots)"},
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
     {.id = StatementId::kSelectCharacterIdByName,
      .sql = "SELECT id FROM characters WHERE name = ?"},
     {.id = StatementId::kSelectBlackListTarget,
      .sql = "SELECT c.name, a.grade_code FROM characters c JOIN accounts a "
             "ON a.id = c.account_id WHERE c.name = ? AND c.world_id = ?"},
     {.id = StatementId::kCountCharactersByAccountWorld,
      .sql = "SELECT COUNT(*) FROM characters WHERE account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kSelectAccountMaxCharacterLevel,
      .sql = "SELECT COALESCE(MAX(level), 0) FROM characters WHERE "
             "account_id = ?"},
     {.id = StatementId::kDeleteCharacter,
      .sql = "DELETE FROM characters WHERE id = ? AND account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kDeleteReservedCharacter,
      .sql = "DELETE FROM characters WHERE id = ? AND account_id = ? AND "
             "world_id = ? AND reserved_delete_at <> 0 AND "
             "reserved_delete_at <= ?"},
     {.id = StatementId::kCancelReservedDeleteCharacter,
      .sql = "UPDATE characters SET reserved_delete_at = 0 WHERE id = ? AND "
             "account_id = ? AND world_id = ? AND reserved_delete_at <> 0"},
     {.id = StatementId::kSelectOwnedCharacterId,
      .sql = "SELECT id FROM characters WHERE id = ? AND account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kSelectAlbaRow,
      .sql = "SELECT account_id, world_id, level, reserved_delete_at, "
             "alba_activity_id, alba_start_time, alba_duration, "
             "alba_special_reward FROM characters WHERE id = ?"},
     {.id = StatementId::kSelectAlbaRowForUpdate,
      .sql = "SELECT account_id, world_id, level, reserved_delete_at, "
             "alba_activity_id, alba_start_time, alba_duration, "
             "alba_special_reward FROM characters WHERE id = ? FOR UPDATE"},
     {.id = StatementId::kCountWorkingAlba,
      .sql = "SELECT COUNT(*) FROM characters WHERE account_id = ? AND "
             "world_id = ? AND id <> ? AND alba_activity_id BETWEEN 1 AND 5 "
             "AND alba_duration <= 0"},
     {.id = StatementId::kUpdateAlba,
      .sql = "UPDATE characters SET alba_activity_id = ?, alba_start_time = ?, "
             "alba_duration = ?, alba_special_reward = ? WHERE id = ?"},
     {.id = StatementId::kSelectCharacterDataEx,
      .sql =
          "SELECT friend_max, parent_character, "
          "pet_active_skill_cool_time1, pet_active_skill_cool_time2, "
          "pet_active_skill_cool_time3, equip_ext_expire, "
          "monster_book_cover_id, monster_book_selected_set_id, honor_level, "
          "honor_exp, honor_exp_earned, "
          "return_effect_used_item_id, memorial_cube_item_id, "
          "memorial_cube_equip_position, farm_online, "
          "monster_life_invite_reward_grade, unknown_3832, "
          "monster_battle_ladder_user, wild_hunter_riding_type, "
          "wild_hunter_captured_mob_index, wild_hunter_captured_mob1, "
          "wild_hunter_captured_mob2, wild_hunter_captured_mob3, "
          "wild_hunter_captured_mob4, wild_hunter_captured_mob5, "
          "mb_skill_slot_character_id, mb_attack_skill_slot1, "
          "mb_defence_skill_slot1, mb_attack_skill_slot2, "
          "mb_defence_skill_slot2, mb_attack_skill_slot3, "
          "mb_defence_skill_slot3, mb_ladder_world_id, mb_ladder_account_id, "
          "mb_ladder_character_id, mb_ladder_point, mb_ladder_win, "
          "mb_ladder_defeat, mb_ladder_draw, mb_ladder_count_battle, "
          "mb_ladder_count_pvp, mb_ladder_bp_update_at, "
          "mb_ladder_pvp_update_at, mb_ladder_register_at, dress_up_face, "
          "dress_up_hair, dress_up_clothe, dress_up_skin, "
          "dress_up_mix_base_hair_color, dress_up_mix_add_hair_color, "
          "dress_up_mix_hair_base_prob, basic_eff_on, "
          "basic_eff_serial, basic_eff_unknown_time, basic_eff_name, "
          "damage_skin_id, farm_name, farm_point, farm_level, farm_exp, "
          "farm_deco_point, farm_cash, farm_gender, farm_theme, "
          "farm_slot_extend, farm_locker_slot_count, farm_last_world_id, "
          "farm_status, like_point, like_point_inc_at, like_point_season, "
          "voyage_has_vessel, voyage_vessel_rank, voyage_vessel_level, "
          "voyage_vessel_exp, voyage_vessel_energy, "
          "voyage_vessel_unknown_time, "
          "core_aura_unknown_value0, core_aura_unknown_value1, "
          "core_aura_unknown_value2, "
          "core_aura_level, core_aura_unknown_value4, core_aura_pad, "
          "core_aura_dex, core_aura_luk, core_aura_mad, "
          "core_aura_int, core_aura_str, core_aura_unknown_value11, "
          "core_aura_stat_max, core_aura_unknown_value13, "
          "core_aura_unknown_value14, "
          "core_aura_date_expire, core_aura_expire_extended, "
          "core_aura_show_remain_time, "
          "red_leaf_unknown_value0, red_leaf_unknown_value1, red_leaf_count, "
          "red_leaf_unknown_value3, red_leaf_entries, taming_mob_level, "
          "taming_mob_exp, taming_mob_fatigue, soul_mp, "
          "beauty_album_hair_slot_extend, beauty_album_face_slot_extend, "
          "rune_use_date, anti_macro_pass_count, anti_macro_fail_count, "
          "anti_macro_last_at, voyage_trade_day, voyage_union_starts, "
          "voyage_settlement_state, voyage_settlement_destination, "
          "voyage_paid_principal, voyage_denaro_due, voyage_meso_due, "
          "voyage_character_exp_due FROM "
          "character_data_ex "
          "WHERE "
          "character_id = ?"},
     {.id = StatementId::kDeleteCharacterDataEx,
      .sql = "DELETE FROM character_data_ex WHERE character_id = ?"},
     {.id = StatementId::kInsertCharacterDataEx,
      .sql =
          "INSERT INTO character_data_ex (character_id, friend_max, "
          "parent_character, pet_active_skill_cool_time1, "
          "pet_active_skill_cool_time2, pet_active_skill_cool_time3, "
          "equip_ext_expire, monster_book_cover_id, "
          "monster_book_selected_set_id, honor_level, "
          "honor_exp, honor_exp_earned, return_effect_used_item_id, "
          "memorial_cube_item_id, "
          "memorial_cube_equip_position, farm_online, "
          "monster_life_invite_reward_grade, unknown_3832, "
          "monster_battle_ladder_user, wild_hunter_riding_type, "
          "wild_hunter_captured_mob_index, wild_hunter_captured_mob1, "
          "wild_hunter_captured_mob2, wild_hunter_captured_mob3, "
          "wild_hunter_captured_mob4, wild_hunter_captured_mob5, "
          "mb_skill_slot_character_id, mb_attack_skill_slot1, "
          "mb_defence_skill_slot1, mb_attack_skill_slot2, "
          "mb_defence_skill_slot2, mb_attack_skill_slot3, "
          "mb_defence_skill_slot3, mb_ladder_world_id, mb_ladder_account_id, "
          "mb_ladder_character_id, mb_ladder_point, mb_ladder_win, "
          "mb_ladder_defeat, mb_ladder_draw, mb_ladder_count_battle, "
          "mb_ladder_count_pvp, mb_ladder_bp_update_at, "
          "mb_ladder_pvp_update_at, mb_ladder_register_at, dress_up_face, "
          "dress_up_hair, dress_up_clothe, dress_up_skin, "
          "dress_up_mix_base_hair_color, dress_up_mix_add_hair_color, "
          "dress_up_mix_hair_base_prob, basic_eff_on, "
          "basic_eff_serial, basic_eff_unknown_time, basic_eff_name, "
          "damage_skin_id, farm_name, farm_point, farm_level, farm_exp, "
          "farm_deco_point, farm_cash, farm_gender, farm_theme, "
          "farm_slot_extend, farm_locker_slot_count, farm_last_world_id, "
          "farm_status, like_point, like_point_inc_at, like_point_season, "
          "voyage_has_vessel, voyage_vessel_rank, voyage_vessel_level, "
          "voyage_vessel_exp, voyage_vessel_energy, "
          "voyage_vessel_unknown_time, "
          "core_aura_unknown_value0, core_aura_unknown_value1, "
          "core_aura_unknown_value2, "
          "core_aura_level, core_aura_unknown_value4, core_aura_pad, "
          "core_aura_dex, core_aura_luk, core_aura_mad, "
          "core_aura_int, core_aura_str, core_aura_unknown_value11, "
          "core_aura_stat_max, core_aura_unknown_value13, "
          "core_aura_unknown_value14, "
          "core_aura_date_expire, core_aura_expire_extended, "
          "core_aura_show_remain_time, "
          "red_leaf_unknown_value0, red_leaf_unknown_value1, red_leaf_count, "
          "red_leaf_unknown_value3, red_leaf_entries, taming_mob_level, "
          "taming_mob_exp, taming_mob_fatigue, soul_mp, "
          "beauty_album_hair_slot_extend, beauty_album_face_slot_extend, "
          "rune_use_date, anti_macro_pass_count, anti_macro_fail_count, "
          "anti_macro_last_at, voyage_trade_day, voyage_union_starts, "
          "voyage_settlement_state, voyage_settlement_destination, "
          "voyage_paid_principal, voyage_denaro_due, voyage_meso_due, "
          "voyage_character_exp_due) "
          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kSelectDojangWeekOffset,
      .sql = "SELECT week_offset FROM dojang_worlds WHERE world_id = ?"},
     {.id = StatementId::kUpsertDojangWeekOffset,
      .sql = "INSERT INTO dojang_worlds (world_id, week_offset) VALUES (?, ?) "
             "ON DUPLICATE KEY UPDATE week_offset = VALUES(week_offset)"},
     {.id = StatementId::kSelectDojangRankings,
      .sql = "SELECT r.week, r.character_id, c.name, r.best_seconds, "
             "r.cleared_at, r.final_place FROM dojang_rankings r "
             "JOIN characters c ON c.id = r.character_id "
             "WHERE r.world_id = ? AND r.week BETWEEN ? AND ? "
             "ORDER BY r.week, r.best_seconds, r.cleared_at, r.character_id"},
     {.id = StatementId::kUpsertDojangRanking,
      .sql = "INSERT INTO dojang_rankings "
             "(world_id, week, character_id, best_seconds, cleared_at) "
             "VALUES (?, ?, ?, ?, ?) ON DUPLICATE KEY UPDATE "
             "cleared_at = IF(VALUES(best_seconds) < best_seconds, "
             "VALUES(cleared_at), cleared_at), "
             "best_seconds = LEAST(best_seconds, VALUES(best_seconds))"},
     {.id = StatementId::kFreezeDojangPlaces,
      .sql = "UPDATE dojang_rankings r JOIN "
             "(SELECT character_id, ROW_NUMBER() OVER "
             "(ORDER BY best_seconds, cleared_at, character_id) AS place "
             "FROM dojang_rankings WHERE world_id = ? AND week = ?) p "
             "ON r.character_id = p.character_id SET r.final_place = p.place "
             "WHERE r.world_id = ? AND r.week = ? AND r.final_place = 0"},
     {.id = StatementId::kDeleteOldDojangRankings,
      .sql = "DELETE FROM dojang_rankings WHERE world_id = ? AND week < ?"},
     {.id = StatementId::kSelectTowerRankings,
      .sql = "SELECT character_id, account_id, name, floor, time_sec, "
             "recorded_at FROM tower_rankings WHERE world_id = ? ORDER BY "
             "floor DESC, time_sec, recorded_at, character_id"},
     {.id = StatementId::kUpsertTowerRanking,
      .sql = "INSERT INTO tower_rankings (world_id, character_id, account_id, "
             "name, floor, time_sec, recorded_at) VALUES (?, ?, ?, ?, ?, ?, ?) "
             "ON DUPLICATE KEY UPDATE account_id = VALUES(account_id), "
             "name = VALUES(name), floor = VALUES(floor), "
             "time_sec = VALUES(time_sec), recorded_at = VALUES(recorded_at)"},
     {.id = StatementId::kDeleteTowerRanking,
      .sql = "DELETE FROM tower_rankings WHERE world_id = ? AND character_id "
             "= ?"},
     {.id = StatementId::kDeleteTowerRankings,
      .sql = "DELETE FROM tower_rankings WHERE world_id = ?"},
     {.id = StatementId::kSelectTowerWorldFirsts,
      .sql = "SELECT kind, character_id, name, recorded_at FROM "
             "tower_world_firsts WHERE world_id = ? ORDER BY kind"},
     {.id = StatementId::kInsertTowerWorldFirst,
      .sql = "INSERT IGNORE INTO tower_world_firsts (world_id, kind, "
             "character_id, name, recorded_at) VALUES (?, ?, ?, ?, ?)"},
     {.id = StatementId::kSelectTowerWorldFirst,
      .sql = "SELECT kind, character_id, name, recorded_at FROM "
             "tower_world_firsts WHERE world_id = ? AND kind = ?"},
     {.id = StatementId::kSelectPartiesByWorld,
      .sql = "SELECT id, leader_id, appliable, name FROM parties WHERE "
             "world_id = ? ORDER BY id"},
     {.id = StatementId::kSelectPartyMembersByWorld,
      .sql = "SELECT m.party_id, m.slot, m.character_id, c.name, c.job, "
             "c.sub_job, c.level FROM party_members m JOIN characters c ON "
             "c.id = m.character_id WHERE m.world_id = ? ORDER BY m.party_id, "
             "m.slot"},
     {.id = StatementId::kUpsertParty,
      .sql = "INSERT INTO parties (world_id, id, leader_id, appliable, name) "
             "VALUES (?, ?, ?, ?, ?) ON DUPLICATE KEY UPDATE leader_id = "
             "VALUES(leader_id), appliable = VALUES(appliable), name = "
             "VALUES(name)"},
     {.id = StatementId::kDeleteParty,
      .sql = "DELETE FROM parties WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kUpsertPartyMember,
      .sql = "INSERT INTO party_members (character_id, world_id, party_id, "
             "slot) VALUES (?, ?, ?, ?) ON DUPLICATE KEY UPDATE world_id = "
             "VALUES(world_id), party_id = VALUES(party_id), slot = "
             "VALUES(slot)"},
     {.id = StatementId::kDeletePartyMember,
      .sql = "DELETE FROM party_members WHERE character_id = ?"},
     {.id = StatementId::kSelectGuildsByWorld,
      .sql = "SELECT id, name, grade_name_1, grade_name_2, grade_name_3, "
             "grade_name_4, grade_name_5, max_member_num, mark_bg, "
             "mark_bg_color, mark, mark_color, notice, point, point_inc_time, "
             "season_point, alliance_id, alliance_seq, level, ggp, battle_sp, "
             "join_setting_set, join_setting, join_req_level FROM guilds "
             "WHERE world_id = ? ORDER BY id"},
     {.id = StatementId::kSelectGuildMembersByWorld,
      .sql = "SELECT m.guild_id, m.character_id, c.name, c.job, c.level, "
             "m.grade, m.alliance_grade, m.commitment, m.day_commitment, "
             "m.igp, m.commitment_inc_time FROM guild_members m JOIN "
             "characters c ON c.id = m.character_id WHERE m.world_id = ? "
             "ORDER BY m.guild_id, m.character_id"},
     {.id = StatementId::kSelectGuildJoinRequestsByWorld,
      .sql = "SELECT r.guild_id, r.character_id, c.name, c.job, c.level, "
             "r.requested_at FROM guild_join_requests r JOIN characters c ON "
             "c.id = r.character_id WHERE r.world_id = ? ORDER BY r.guild_id, "
             "r.character_id"},
     {.id = StatementId::kSelectGuildSkillsByWorld,
      .sql = "SELECT guild_id, skill_id, level, date_expire, buyer_name, "
             "extender_name FROM guild_skills WHERE world_id = ? ORDER BY "
             "guild_id, skill_id"},
     {.id = StatementId::kUpsertGuild,
      .sql =
          "INSERT INTO guilds (world_id, id, name, grade_name_1, "
          "grade_name_2, grade_name_3, grade_name_4, grade_name_5, "
          "max_member_num, mark_bg, mark_bg_color, mark, mark_color, "
          "notice, point, point_inc_time, season_point, alliance_id, "
          "alliance_seq, level, ggp, battle_sp, join_setting_set, "
          "join_setting, join_req_level) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) ON DUPLICATE KEY "
          "UPDATE name = VALUES(name), "
          "grade_name_1 = VALUES(grade_name_1), grade_name_2 = "
          "VALUES(grade_name_2), grade_name_3 = VALUES(grade_name_3), "
          "grade_name_4 = VALUES(grade_name_4), grade_name_5 = "
          "VALUES(grade_name_5), max_member_num = VALUES(max_member_num), "
          "mark_bg = VALUES(mark_bg), mark_bg_color = VALUES(mark_bg_color), "
          "mark = VALUES(mark), mark_color = VALUES(mark_color), notice = "
          "VALUES(notice), point = VALUES(point), point_inc_time = "
          "VALUES(point_inc_time), season_point = "
          "VALUES(season_point), alliance_id = VALUES(alliance_id), "
          "alliance_seq = VALUES(alliance_seq), level = VALUES(level), "
          "ggp = VALUES(ggp), battle_sp = VALUES(battle_sp), "
          "join_setting_set = VALUES(join_setting_set), join_setting = "
          "VALUES(join_setting), join_req_level = VALUES(join_req_level)"},
     {.id = StatementId::kUpdateGuildState,
      .sql =
          "UPDATE guilds SET name = ?, grade_name_1 = ?, grade_name_2 = ?, "
          "grade_name_3 = ?, grade_name_4 = ?, grade_name_5 = ?, notice = ?, "
          "point = ?, point_inc_time = ?, season_point = ?, level = ?, "
          "ggp = ?, battle_sp = ?, join_setting_set = ?, join_setting = ?, "
          "join_req_level = ? WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kUpdateGuildMaxMemberNum,
      .sql = "UPDATE guilds SET max_member_num = ? WHERE world_id = ? AND "
             "id = ? AND max_member_num < ?"},
     {.id = StatementId::kUpdateGuildMark,
      .sql = "UPDATE guilds SET mark_bg = ?, mark_bg_color = ?, mark = ?, "
             "mark_color = ? WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kUpdateGuildAlliance,
      .sql = "UPDATE guilds SET alliance_id = ?, alliance_seq = ? WHERE "
             "world_id = ? AND id = ?"},
     {.id = StatementId::kInsertGuild,
      .sql = "INSERT INTO guilds (world_id, id, name, grade_name_1, "
             "grade_name_2, grade_name_3, grade_name_4, grade_name_5, "
             "max_member_num, mark_bg, mark_bg_color, mark, mark_color, "
             "notice, point, point_inc_time, season_point, alliance_id, "
             "alliance_seq, level, ggp, battle_sp, join_setting_set, "
             "join_setting, join_req_level) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, "
             "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kDeleteGuild,
      .sql = "DELETE FROM guilds WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kUpsertGuildMember,
      .sql = "INSERT INTO guild_members (character_id, world_id, guild_id, "
             "grade, alliance_grade, commitment, day_commitment, igp, "
             "commitment_inc_time) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?) ON "
             "DUPLICATE KEY UPDATE world_id = VALUES(world_id), guild_id = "
             "VALUES(guild_id), grade = VALUES(grade), alliance_grade = "
             "VALUES(alliance_grade), commitment = VALUES(commitment), "
             "day_commitment = VALUES(day_commitment), igp = VALUES(igp), "
             "commitment_inc_time = VALUES(commitment_inc_time)"},
     {.id = StatementId::kUpdateGuildMemberAllianceGrade,
      .sql = "UPDATE guild_members SET alliance_grade = ? WHERE "
             "character_id = ? AND world_id = ? AND guild_id = ?"},
     {.id = StatementId::kDeleteGuildMember,
      .sql = "DELETE FROM guild_members WHERE character_id = ?"},
     {.id = StatementId::kUpsertGuildJoinRequest,
      .sql = "INSERT INTO guild_join_requests (character_id, world_id, "
             "guild_id, requested_at) VALUES (?, ?, ?, ?) ON DUPLICATE KEY "
             "UPDATE world_id = VALUES(world_id), guild_id = VALUES(guild_id), "
             "requested_at = VALUES(requested_at)"},
     {.id = StatementId::kDeleteGuildJoinRequest,
      .sql = "DELETE FROM guild_join_requests WHERE character_id = ?"},
     {.id = StatementId::kUpsertGuildSkill,
      .sql = "INSERT INTO guild_skills (world_id, guild_id, skill_id, level, "
             "date_expire, buyer_name, extender_name) VALUES (?, ?, ?, ?, ?, "
             "?, ?) ON DUPLICATE KEY UPDATE level = VALUES(level), "
             "date_expire = VALUES(date_expire), buyer_name = "
             "VALUES(buyer_name), extender_name = VALUES(extender_name)"},
     {.id = StatementId::kSelectGuildMembership,
      .sql =
          "SELECT guild_id, grade FROM guild_members WHERE character_id = ?"},
     {.id = StatementId::kSelectAlliancesByWorld,
      .sql = "SELECT id, name, grade_name_1, grade_name_2, grade_name_3, "
             "grade_name_4, grade_name_5, max_member_num, notice FROM "
             "alliances WHERE world_id = ? ORDER BY id"},
     {.id = StatementId::kInsertAlliance,
      .sql = "INSERT INTO alliances (world_id, id, name, grade_name_1, "
             "grade_name_2, grade_name_3, grade_name_4, grade_name_5, "
             "max_member_num, notice) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kUpsertAlliance,
      .sql = "INSERT INTO alliances (world_id, id, name, grade_name_1, "
             "grade_name_2, grade_name_3, grade_name_4, grade_name_5, "
             "max_member_num, notice) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
             "ON DUPLICATE KEY UPDATE name = VALUES(name), grade_name_1 = "
             "VALUES(grade_name_1), grade_name_2 = VALUES(grade_name_2), "
             "grade_name_3 = VALUES(grade_name_3), grade_name_4 = "
             "VALUES(grade_name_4), grade_name_5 = VALUES(grade_name_5), "
             "max_member_num = VALUES(max_member_num), notice = "
             "VALUES(notice)"},
     {.id = StatementId::kUpdateAllianceState,
      .sql = "UPDATE alliances SET name = ?, grade_name_1 = ?, "
             "grade_name_2 = ?, grade_name_3 = ?, grade_name_4 = ?, "
             "grade_name_5 = ?, notice = ? WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kUpdateAllianceMaxMemberNum,
      .sql = "UPDATE alliances SET max_member_num = ? WHERE world_id = ? AND "
             "id = ? AND max_member_num < ?"},
     {.id = StatementId::kDeleteAlliance,
      .sql = "DELETE FROM alliances WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kSelectAllianceMaxMemberNum,
      .sql = "SELECT max_member_num FROM alliances WHERE world_id = ? AND "
             "id = ?"},
     {.id = StatementId::kSelectGuildPaidState,
      .sql = "SELECT max_member_num, mark_bg, mark_bg_color, mark, "
             "mark_color FROM guilds WHERE world_id = ? AND id = ?"},
     {.id = StatementId::kSelectGuildBbsRecordsByWorld,
      .sql = "SELECT record_id, guild_id, poster_id, title, body, emoticon, "
             "is_notice, posted_at FROM guild_bbs_records WHERE world_id = ? "
             "ORDER BY record_id"},
     {.id = StatementId::kSelectGuildBbsRepliesByWorld,
      .sql = "SELECT reply_id, record_id, poster_id, text, posted_at FROM "
             "guild_bbs_replies WHERE world_id = ? ORDER BY reply_id"},
     {.id = StatementId::kUpsertGuildBbsRecord,
      .sql = "INSERT INTO guild_bbs_records (world_id, record_id, guild_id, "
             "poster_id, title, body, emoticon, is_notice, posted_at) VALUES "
             "(?, ?, ?, ?, ?, ?, ?, ?, ?) ON DUPLICATE KEY UPDATE title = "
             "VALUES(title), body = VALUES(body), emoticon = VALUES(emoticon), "
             "is_notice = VALUES(is_notice)"},
     {.id = StatementId::kDeleteGuildBbsRecord,
      .sql = "DELETE FROM guild_bbs_records WHERE world_id = ? AND "
             "record_id = ?"},
     {.id = StatementId::kInsertGuildBbsReply,
      .sql =
          "INSERT IGNORE INTO guild_bbs_replies (world_id, reply_id, "
          "record_id, poster_id, text, posted_at) VALUES (?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kDeleteGuildBbsReply,
      .sql = "DELETE FROM guild_bbs_replies WHERE world_id = ? AND "
             "reply_id = ?"},
     {.id = StatementId::kInsertPendingMoney,
      .sql = "INSERT IGNORE INTO pending_money (character_id, request_id, "
             "source, money, created_at) VALUES (?, ?, ?, ?, ?)"},
     {.id = StatementId::kSelectPendingMoney,
      .sql = "SELECT money FROM pending_money WHERE character_id = ? AND "
             "request_id = ?"},
     {.id = StatementId::kSelectPendingMoneyByCharacter,
      .sql = "SELECT request_id, money FROM pending_money WHERE "
             "character_id = ? ORDER BY request_id FOR UPDATE"},
     {.id = StatementId::kDeletePendingMoney,
      .sql = "DELETE FROM pending_money WHERE character_id = ? AND "
             "request_id = ?"},
     {.id = StatementId::kSelectCharacterMoneyForUpdate,
      .sql = "SELECT money, save_seq FROM characters WHERE id = ? FOR UPDATE"},
     {.id = StatementId::kUpdateCharacterMoney,
      .sql = "UPDATE characters SET money = ? WHERE id = ?"},
     {.id = StatementId::kSelectAccountCharactersForSkills,
      .sql = "SELECT c.id, c.name, c.job, c.sub_job, c.level, "
             "IFNULL(s.level, 0) FROM characters c LEFT JOIN skill_records s "
             "ON s.character_id = c.id AND s.skill_id = ? WHERE "
             "c.account_id = ? AND c.world_id = ? AND c.id <> ? ORDER BY c.id"},
     {.id = StatementId::kSelectLinkedSkillsByTarget,
      .sql = "SELECT owner_character_id, target_character_id, "
             "original_skill_id FROM linked_skills WHERE "
             "target_character_id = ? ORDER BY owner_character_id"},
     {.id = StatementId::kSelectLinkTarget,
      .sql = "SELECT id, account_id, world_id, job, sub_job, name FROM "
             "characters WHERE id = ?"},
     {.id = StatementId::kSelectLinkedSkillOwner,
      .sql = "SELECT l.owner_character_id, c.name FROM linked_skills l JOIN "
             "characters c ON c.id = l.owner_character_id WHERE "
             "l.target_character_id = ? AND l.original_skill_id = ?"},
     {.id = StatementId::kUpsertLinkedSkill,
      .sql = "INSERT INTO linked_skills (owner_character_id, "
             "target_character_id, original_skill_id) VALUES (?, ?, ?) ON "
             "DUPLICATE KEY UPDATE target_character_id = "
             "VALUES(target_character_id), original_skill_id = "
             "VALUES(original_skill_id)"},
     {.id = StatementId::kSelectCashShopAccount,
      .sql = "SELECT nx_credit, maple_point, reward_point, nx_prepaid, "
             "vote_point, character_slots, buy_char_count FROM accounts "
             "WHERE id = ? FOR UPDATE"},
     {.id = StatementId::kSelectAccountWorldPoints,
      .sql = "SELECT world_id, donation_point FROM account_world_points WHERE "
             "account_id = ? ORDER BY world_id FOR UPDATE"},
     {.id = StatementId::kUpsertAccountWorldPoints,
      .sql = "INSERT INTO account_world_points (account_id, world_id, "
             "donation_point) VALUES (?, ?, ?) ON DUPLICATE KEY UPDATE "
             "donation_point = VALUES(donation_point)"},
     {.id = StatementId::kSelectAccountCharacterWorlds,
      .sql = "SELECT DISTINCT world_id FROM characters WHERE account_id = ?"},
     {.id = StatementId::kSelectCharacterSaveSeq,
      .sql = "SELECT save_seq FROM characters WHERE id = ? FOR UPDATE"},
     {.id = StatementId::kUpdateAccountCashBalance,
      .sql = "UPDATE accounts SET nx_credit = ?, maple_point = ?, "
             "reward_point = ?, nx_prepaid = ?, vote_point = ? WHERE id = ?"},
     {.id = StatementId::kUpdateAccountNxCreditIf,
      .sql =
          "UPDATE accounts SET nx_credit = ? WHERE id = ? AND nx_credit = ?"},
     {.id = StatementId::kUpdateAccountMaplePointIf,
      .sql = "UPDATE accounts SET maple_point = ? WHERE id = ? AND "
             "maple_point = ?"},
     {.id = StatementId::kUpdateAccountNxPrepaidIf,
      .sql = "UPDATE accounts SET nx_prepaid = ? WHERE id = ? AND "
             "nx_prepaid = ?"},
     {.id = StatementId::kSelectPendingCashCharges,
      .sql = "SELECT charge_id, currency, amount, world_id, source FROM "
             "cash_charges WHERE "
             "account_id = ? AND applied_at = 0 ORDER BY charge_id FOR UPDATE"},
     {.id = StatementId::kSelectCashChargeAppliedAt,
      .sql = "SELECT applied_at FROM cash_charges WHERE source = ? AND "
             "request_id = ? FOR UPDATE"},
     {.id = StatementId::kMarkCashChargeApplied,
      .sql = "UPDATE cash_charges SET applied_at = ? WHERE charge_id = ? AND "
             "applied_at = 0"},
     {.id = StatementId::kInsertCashCharge,
      .sql = "INSERT INTO cash_charges (account_id, currency, amount, source, "
             "request_id, created_at, world_id) VALUES (?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kInsertCashPurchase,
      .sql = "INSERT INTO cash_purchases (purchase_sn, account_id, "
             "character_id, gift_to_account, commodity_sn, currency, price, "
             "balance_after, created_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kCountCashLockerItems,
      .sql = "SELECT COUNT(*) FROM cash_locker_items WHERE account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kSelectCashLockerItems,
      .sql = "SELECT cash_item_sn, account_id, world_id, character_id, "
             "item_id, commodity_sn, buy_character_name, payback_rate, "
             "discount_rate, order_no, product_no, refundable, source_flag, "
             "purchase_sn, item_slot FROM cash_locker_items WHERE account_id "
             "= ? AND world_id = ? ORDER BY cash_item_sn"},
     {.id = StatementId::kInsertCashLockerItem,
      .sql = "INSERT INTO cash_locker_items (cash_item_sn, account_id, "
             "world_id, character_id, item_id, commodity_sn, "
             "buy_character_name, payback_rate, discount_rate, order_no, "
             "product_no, refundable, source_flag, purchase_sn, item_slot) "
             "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kDeleteCashLockerItem,
      .sql = "DELETE FROM cash_locker_items WHERE cash_item_sn = ? AND "
             "account_id = ?"},
     {.id = StatementId::kCountCharacterCashItems,
      .sql = "SELECT COUNT(*) FROM items WHERE character_id = ? AND "
             "cash_item_sn = ?"},
     {.id = StatementId::kSelectCharacterAccountByName,
      .sql = "SELECT id, account_id, world_id FROM characters WHERE name = ?"},
     {.id = StatementId::kSelectCashShopFavorites,
      .sql = "SELECT commodity_sn FROM cash_shop_favorites WHERE account_id = "
             "? AND world_id = ? ORDER BY added_at, commodity_sn"},
     {.id = StatementId::kInsertCashShopFavorite,
      .sql = "INSERT INTO cash_shop_favorites (account_id, world_id, "
             "commodity_sn, added_at) VALUES (?, ?, ?, ?) ON DUPLICATE KEY "
             "UPDATE added_at = added_at"},
     {.id = StatementId::kDeleteCashShopFavorite,
      .sql = "DELETE FROM cash_shop_favorites WHERE account_id = ? AND "
             "world_id = ? AND commodity_sn = ?"},
     {.id = StatementId::kSelectCashShopCart,
      .sql = "SELECT commodity_sn FROM cash_shop_cart_items WHERE account_id "
             "= ? AND world_id = ? ORDER BY slot"},
     {.id = StatementId::kDeleteCashShopCart,
      .sql = "DELETE FROM cash_shop_cart_items WHERE account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kInsertCashShopCartItem,
      .sql = "INSERT INTO cash_shop_cart_items (account_id, world_id, slot, "
             "commodity_sn) VALUES (?, ?, ?, ?)"},
     {.id = StatementId::kSelectCashShopLikes,
      .sql = "SELECT commodity_sn FROM cash_shop_likes WHERE account_id = ? "
             "ORDER BY commodity_sn"},
     {.id = StatementId::kInsertCashShopLike,
      .sql = "INSERT INTO cash_shop_likes (account_id, commodity_sn) VALUES "
             "(?, ?) ON DUPLICATE KEY UPDATE commodity_sn = commodity_sn"},
     {.id = StatementId::kDeleteCashShopLike,
      .sql = "DELETE FROM cash_shop_likes WHERE account_id = ? AND "
             "commodity_sn = ?"},
     {.id = StatementId::kSelectCashShopLikeCounts,
      .sql = "SELECT commodity_sn, COUNT(*) FROM cash_shop_likes GROUP BY "
             "commodity_sn ORDER BY commodity_sn"},
     {.id = StatementId::kSelectRewardBoxItems,
      .sql = "SELECT sn, character_id, type, item_id, item_count, maple_point, "
             "meso, exp, date_start, date_end, description FROM "
             "reward_box_items WHERE character_id = ? AND date_start <= ? AND "
             "(date_end = 0 OR date_end > ?) ORDER BY sn LIMIT ?"},
     {.id = StatementId::kInsertRewardBoxItem,
      .sql = "INSERT INTO reward_box_items (character_id, type, item_id, "
             "item_count, maple_point, meso, exp, date_start, date_end, "
             "description) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kSelectDojangGiftForUpdate,
      .sql = "SELECT gift_claimed FROM dojang_rankings WHERE character_id = ? "
             "AND week = ? AND final_place = ? FOR UPDATE"},
     {.id = StatementId::kSetDojangGiftClaimed,
      .sql = "UPDATE dojang_rankings SET gift_claimed = 1 WHERE character_id "
             "= ? AND week = ?"},
     {.id = StatementId::kRestoreRewardBoxItem,
      .sql = "INSERT INTO reward_box_items (sn, character_id, type, item_id, "
             "item_count, maple_point, meso, exp, date_start, date_end, "
             "description) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kDeleteRewardBoxItem,
      .sql = "DELETE FROM reward_box_items WHERE sn = ? AND character_id = ?"},
     {.id = StatementId::kSelectRewardBoxItemSn,
      .sql = "SELECT sn FROM reward_box_items WHERE sn = ?"},
     {.id = StatementId::kDeleteExpiredRewardBoxItems,
      .sql = "DELETE FROM reward_box_items WHERE character_id = ? AND "
             "date_end <> 0 AND date_end <= ?"},
     {.id = StatementId::kSelectCharacterCardDeck,
      .sql = "SELECT d.slot, d.character_id, c.level, c.job FROM "
             "character_card_decks d JOIN characters c ON c.id = "
             "d.character_id WHERE d.account_id = ? AND d.world_id = ? ORDER "
             "BY d.slot"},
     {.id = StatementId::kSelectCharacterCardCandidates,
      .sql = "SELECT id, level, job FROM characters WHERE account_id = ? AND "
             "world_id = ? ORDER BY id"},
     {.id = StatementId::kDeleteCharacterCardDeck,
      .sql = "DELETE FROM character_card_decks WHERE account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kInsertCharacterCardSlot,
      .sql = "INSERT INTO character_card_decks (account_id, world_id, slot, "
             "character_id) VALUES (?, ?, ?, ?)"},
     {.id = StatementId::kSelectFriends,
      .sql = "SELECT f.friend_id, c.account_id, c.name, f.flag, "
             "f.requested_at, f.friend_group, f.friend_memo FROM friends f "
             "JOIN characters c ON c.id = f.friend_id WHERE f.character_id = "
             "?"},
     {.id = StatementId::kSelectAccountFriends,
      .sql = "SELECT af.friend_account_id, af.friend_id, COALESCE(c.name, ''), "
             "af.flag, af.requested_at, af.friend_group, af.friend_nick, "
             "af.friend_memo, af.converted FROM account_friends af LEFT JOIN "
             "characters c ON c.id = af.friend_id AND c.account_id = "
             "af.friend_account_id WHERE af.account_id = ? AND af.world_id = "
             "?"},
     {.id = StatementId::kSelectMessengerMode,
      .sql = "SELECT messenger_mode FROM friend_settings WHERE character_id = "
             "?"},
     {.id = StatementId::kUpsertMessengerMode,
      .sql = "INSERT INTO friend_settings (character_id, messenger_mode) "
             "VALUES (?, ?) ON DUPLICATE KEY UPDATE messenger_mode = "
             "VALUES(messenger_mode)"},
     {.id = StatementId::kSelectFriendTarget,
      .sql = "SELECT c.id, c.account_id, c.world_id, c.name, a.grade_code FROM "
             "characters c JOIN accounts a ON a.id = c.account_id WHERE c.name "
             "= ?"},
     {.id = StatementId::kSelectFriendRow,
      .sql = "SELECT flag, requested_at, friend_group, friend_memo FROM "
             "friends WHERE character_id = ? AND friend_id = ?"},
     {.id = StatementId::kSelectAccountFriendRow,
      .sql = "SELECT friend_id, flag, requested_at, friend_group, friend_memo, "
             "converted FROM account_friends WHERE account_id = ? AND world_id "
             "= ? AND friend_account_id = ?"},
     {.id = StatementId::kCountFriendsBetweenAccounts,
      .sql = "SELECT COUNT(*) FROM friends f JOIN characters o ON o.id = "
             "f.character_id JOIN characters t ON t.id = f.friend_id WHERE "
             "o.account_id = ? AND o.world_id = ? AND t.account_id = ?"},
     {.id = StatementId::kSelectFriendCapacities,
      .sql = "SELECT c.id, e.friend_max, (SELECT COUNT(*) FROM friends f WHERE "
             "f.character_id = c.id AND f.flag <> 1), (SELECT COUNT(*) FROM "
             "friends f WHERE f.character_id = c.id AND f.flag = 1) FROM "
             "characters c JOIN character_data_ex e ON e.character_id = c.id "
             "WHERE c.account_id = ? AND c.world_id = ?"},
     {.id = StatementId::kCountAccountFriendEntries,
      .sql = "SELECT COUNT(*), CAST(COALESCE(SUM(flag = 6), 0) AS SIGNED) FROM "
             "account_friends WHERE account_id = ? AND world_id = ?"},
     {.id = StatementId::kUpsertFriend,
      .sql = "INSERT INTO friends (character_id, friend_id, flag, "
             "requested_at, friend_group, friend_memo) VALUES (?, ?, ?, ?, ?, "
             "?) ON DUPLICATE KEY UPDATE flag = VALUES(flag), requested_at = "
             "VALUES(requested_at), friend_group = VALUES(friend_group), "
             "friend_memo = VALUES(friend_memo)"},
     {.id = StatementId::kUpdateFriendFlag,
      .sql = "UPDATE friends SET flag = ?, requested_at = 0 WHERE character_id "
             "= ? AND friend_id = ?"},
     {.id = StatementId::kDeleteFriendPair,
      .sql = "DELETE FROM friends WHERE (character_id = ? AND friend_id = ?) "
             "OR (character_id = ? AND friend_id = ?)"},
     {.id = StatementId::kUpdateFriendGroup,
      .sql = "UPDATE friends SET friend_group = ? WHERE character_id = ? AND "
             "friend_id = ?"},
     {.id = StatementId::kUpdateFriendMemo,
      .sql = "UPDATE friends SET friend_memo = ? WHERE character_id = ? AND "
             "friend_id = ?"},
     {.id = StatementId::kUpsertAccountFriend,
      .sql =
          "INSERT INTO account_friends (account_id, world_id, "
          "friend_account_id, friend_id, flag, friend_group, friend_nick, "
          "friend_memo, converted, requested_at) VALUES (?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?) ON DUPLICATE KEY UPDATE friend_id = "
          "VALUES(friend_id), flag = VALUES(flag), friend_group = "
          "VALUES(friend_group), friend_nick = VALUES(friend_nick), "
          "friend_memo = VALUES(friend_memo), converted = VALUES(converted), "
          "requested_at = VALUES(requested_at)"},
     {.id = StatementId::kUpdateAccountFriendFlag,
      .sql = "UPDATE account_friends SET flag = ?, requested_at = 0, converted "
             "= 0 WHERE account_id = ? AND world_id = ? AND friend_account_id "
             "= ?"},
     {.id = StatementId::kDeleteAccountFriendPair,
      .sql = "DELETE FROM account_friends WHERE world_id = ? AND ((account_id "
             "= ? AND friend_account_id = ?) OR (account_id = ? AND "
             "friend_account_id = ?))"},
     {.id = StatementId::kUpdateAccountFriendGroup,
      .sql = "UPDATE account_friends SET friend_group = ? WHERE account_id = ? "
             "AND world_id = ? AND friend_account_id = ?"},
     {.id = StatementId::kUpdateAccountFriendNickMemo,
      .sql = "UPDATE account_friends SET friend_nick = ?, friend_memo = ? "
             "WHERE account_id = ? AND world_id = ? AND friend_account_id = ?"},
     {.id = StatementId::kUpdateAccountFriendMemo,
      .sql = "UPDATE account_friends SET friend_memo = ? WHERE account_id = ? "
             "AND world_id = ? AND friend_account_id = ?"},
     {.id = StatementId::kUpdateAccountFriendShown,
      .sql = "UPDATE account_friends SET friend_id = ? WHERE world_id = ? AND "
             "friend_account_id = ? AND converted = 0"},
     {.id = StatementId::kSelectExpiredFriends,
      .sql = "SELECT friend_id, requested_at FROM friends WHERE character_id = "
             "? AND requested_at <> 0 AND requested_at <= ?"},
     {.id = StatementId::kSelectExpiredAccountFriends,
      .sql = "SELECT friend_account_id, requested_at FROM account_friends "
             "WHERE account_id = ? AND world_id = ? AND requested_at <> 0 AND "
             "requested_at <= ?"},
     {.id = StatementId::kSelectAccountFriendsShowing,
      .sql = "SELECT account_id, friend_account_id FROM account_friends WHERE "
             "world_id = ? AND friend_id = ?"},
     {.id = StatementId::kSelectFirstCharacterOfAccount,
      .sql = "SELECT id, name FROM characters WHERE account_id = ? AND "
             "world_id = ? ORDER BY id LIMIT 1"},
     {.id = StatementId::kRepointAccountFriend,
      .sql = "UPDATE account_friends SET friend_id = ?, converted = 0 WHERE "
             "world_id = ? AND friend_account_id = ?"},
     {.id = StatementId::kInsertTrunkIfMissing,
      .sql = "INSERT IGNORE INTO trunks (account_id, world_id) VALUES (?, ?)"},
     {.id = StatementId::kSelectTrunk,
      .sql = "SELECT slot_count, money, save_seq FROM trunks WHERE account_id "
             "= ? AND world_id = ?"},
     {.id = StatementId::kSelectTrunkSaveSeq,
      .sql = "SELECT save_seq FROM trunks WHERE account_id = ? AND world_id = "
             "?"},
     {.id = StatementId::kSelectTrunkSlotCount,
      .sql = "SELECT slot_count FROM trunks WHERE account_id = ? AND world_id "
             "= ? FOR UPDATE"},
     {.id = StatementId::kSelectTrunkItems,
      .sql =
          "SELECT sn, COALESCE(character_id, 0), inventory_type, position, it"
          "em_slot_type, item_id, cash_item_sn, date_expire, bag_index, title"
          ", number, attribute, equipped_at, prev_bonus_exp_rate, ruc, cuc, s"
          "tr, dex, int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, eva, "
          "craft, speed, jump, level_up_type, level, exp, durability, iuc, pv"
          "p_damage, reduce_req, special_attribute, durability_max, inc_req, "
          "growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, ex"
          "_grade_option, item_state, grade, chuc, option1, option2, option3,"
          " option4, option5, option6, option7, socket_state, socket1, socket"
          "2, socket3, soul_option_id, soul_socket_id, soul_option, cash_opti"
          "on_sn, cash_option_expire, cash_option_grade, cash_option1, cash_o"
          "ption2, cash_option3, pet_name, pet_level, tameness, repleteness, "
          "date_dead, pet_attribute, pet_skill, remain_life, active_state, au"
          "to_buff_skill, pet_hue, giant_rate, pet_exception_list, "
          "android_skin, android_hair, android_face, android_name, donor_slots "
          "FROM items "
          "WHERE trunk_account_"
          "id = ? AND trunk_world_id = ? ORDER BY inventory_type, position"},
     {.id = StatementId::kUpdateTrunk,
      .sql = "UPDATE trunks SET money = ?, save_seq = ? WHERE account_id = ? "
             "AND world_id = ? AND save_seq < ?"},
     {.id = StatementId::kDeleteTrunkItems,
      .sql = "DELETE FROM items WHERE trunk_account_id = ? AND trunk_world_id "
             "= ?"},
     {.id = StatementId::kInsertTrunkItem,
      .sql =
          "INSERT INTO items (sn, character_id, inventory_type, position, ite"
          "m_slot_type, item_id, cash_item_sn, date_expire, bag_index, title,"
          " number, attribute, equipped_at, prev_bonus_exp_rate, ruc, cuc, st"
          "r, dex, int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, eva, c"
          "raft, speed, jump, level_up_type, level, exp, durability, iuc, pvp"
          "_damage, reduce_req, special_attribute, durability_max, inc_req, g"
          "rowth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, cuttable, ex_"
          "grade_option, item_state, grade, chuc, option1, option2, option3, "
          "option4, option5, option6, option7, socket_state, socket1, socket2"
          ", socket3, soul_option_id, soul_socket_id, soul_option, cash_optio"
          "n_sn, cash_option_expire, cash_option_grade, cash_option1, cash_op"
          "tion2, cash_option3, pet_name, pet_level, tameness, repleteness, d"
          "ate_dead, pet_attribute, pet_skill, remain_life, active_state, aut"
          "o_buff_skill, pet_hue, giant_rate, pet_exception_list, "
          "android_skin, android_hair, android_face, android_name, "
          "donor_slots, "
          "trunk_account_id, trunk_world_i"
          "d) VALUES (?, NULLIF(?, 0), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?,"
          " ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?,"
          " ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?,"
          " ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?,"
          " ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"
          " ON DUPLICATE KEY UPDATE character_id = VALUES(character_id), "
          "trunk_account_id = VALUES(trunk_account_id), trunk_world_id = "
          "VALUES(trunk_world_id), shop_account_id = NULL, shop_world_id = "
          "NULL, inventory_type = VALUES(inventory_type), position = "
          "VALUES(position), item_slot_type = VALUES(item_slot_type), item_id "
          "= VALUES(item_id), cash_item_sn = VALUES(cash_item_sn), "
          "date_expire = VALUES(date_expire), bag_index = VALUES(bag_index), "
          "title = VALUES(title), number = VALUES(number), attribute = "
          "VALUES(attribute), equipped_at = VALUES(equipped_at), "
          "prev_bonus_exp_rate = VALUES(prev_bonus_exp_rate), ruc = "
          "VALUES(ruc), cuc = VALUES(cuc), str = VALUES(str), dex = "
          "VALUES(dex), int_ = VALUES(int_), luk = VALUES(luk), max_hp = "
          "VALUES(max_hp), max_mp = VALUES(max_mp), pad = VALUES(pad), mad = "
          "VALUES(mad), pdd = VALUES(pdd), mdd = VALUES(mdd), acc = "
          "VALUES(acc), eva = VALUES(eva), craft = VALUES(craft), speed = "
          "VALUES(speed), jump = VALUES(jump), level_up_type = "
          "VALUES(level_up_type), level = VALUES(level), exp = VALUES(exp), "
          "durability = VALUES(durability), iuc = VALUES(iuc), pvp_damage = "
          "VALUES(pvp_damage), reduce_req = VALUES(reduce_req), "
          "special_attribute = VALUES(special_attribute), durability_max = "
          "VALUES(durability_max), inc_req = VALUES(inc_req), growth_enchant "
          "= VALUES(growth_enchant), ps_enchant = VALUES(ps_enchant), bdr = "
          "VALUES(bdr), imdr = VALUES(imdr), dam_r = VALUES(dam_r), stat_r = "
          "VALUES(stat_r), cuttable = VALUES(cuttable), ex_grade_option = "
          "VALUES(ex_grade_option), item_state = VALUES(item_state), grade = "
          "VALUES(grade), chuc = VALUES(chuc), option1 = VALUES(option1), "
          "option2 = VALUES(option2), option3 = VALUES(option3), option4 = "
          "VALUES(option4), option5 = VALUES(option5), option6 = "
          "VALUES(option6), option7 = VALUES(option7), socket_state = "
          "VALUES(socket_state), socket1 = VALUES(socket1), socket2 = "
          "VALUES(socket2), socket3 = VALUES(socket3), soul_option_id = "
          "VALUES(soul_option_id), soul_socket_id = VALUES(soul_socket_id), "
          "soul_option = VALUES(soul_option), cash_option_sn = "
          "VALUES(cash_option_sn), cash_option_expire = "
          "VALUES(cash_option_expire), cash_option_grade = "
          "VALUES(cash_option_grade), cash_option1 = VALUES(cash_option1), "
          "cash_option2 = VALUES(cash_option2), cash_option3 = "
          "VALUES(cash_option3), pet_name = VALUES(pet_name), pet_level = "
          "VALUES(pet_level), tameness = VALUES(tameness), repleteness = "
          "VALUES(repleteness), date_dead = VALUES(date_dead), pet_attribute "
          "= VALUES(pet_attribute), pet_skill = VALUES(pet_skill), "
          "remain_life = VALUES(remain_life), active_state = "
          "VALUES(active_state), auto_buff_skill = VALUES(auto_buff_skill), "
          "pet_hue = VALUES(pet_hue), giant_rate = VALUES(giant_rate), "
          "pet_exception_list = VALUES(pet_exception_list), android_skin = "
          "VALUES(android_skin), android_hair = VALUES(android_hair), "
          "android_face = VALUES(android_face), android_name = "
          "VALUES(android_name), donor_slots = VALUES(donor_slots)"},
     {.id = StatementId::kUpdateTrunkSlotCountIf,
      .sql = "UPDATE trunks SET slot_count = ? WHERE account_id = ? AND "
             "world_id = ? AND slot_count = ?"},
     {.id = StatementId::kUpdateInventorySlotCounts,
      .sql = "UPDATE characters SET equip_slot_count = ?, consume_slot_count = "
             "?, install_slot_count = ?, etc_slot_count = ? WHERE id = ?"},
     {.id = StatementId::kUpdateAccountCharacterSlotsIf,
      .sql = "UPDATE accounts SET character_slots = ? WHERE id = ? AND "
             "character_slots = ?"},
     {.id = StatementId::kUpdateEquipExtExpire,
      .sql = "UPDATE character_data_ex SET equip_ext_expire = ? WHERE "
             "character_id = ?"},
     {.id = StatementId::kSelectEntrustedShop,
      .sql =
          "SELECT employer_id, employer_name, template_id, title, state, "
          "channel, field_id, x, y, fh, money, opened_at, closed_at, "
          "next_sold_seq, save_seq FROM entrusted_shops WHERE account_id = ? "
          "AND world_id = ?"},
     {.id = StatementId::kSelectEntrustedShopItems,
      .sql =
          "SELECT i.sn, COALESCE(i.character_id, 0), i.inventory_type, "
          "i.position, i.item_slot_type, i.item_id, i.cash_item_sn, "
          "i.date_expire, i.bag_index, i.title, i.number, i.attribute, "
          "i.equipped_at, i.prev_bonus_exp_rate, i.ruc, i.cuc, i.str, i.dex, "
          "i.int_, i.luk, i.max_hp, i.max_mp, i.pad, i.mad, i.pdd, i.mdd, "
          "i.acc, i.eva, i.craft, i.speed, i.jump, i.level_up_type, i.level, "
          "i.exp, i.durability, i.iuc, i.pvp_damage, i.reduce_req, "
          "i.special_attribute, i.durability_max, i.inc_req, "
          "i.growth_enchant, i.ps_enchant, i.bdr, i.imdr, i.dam_r, i.stat_r, "
          "i.cuttable, i.ex_grade_option, i.item_state, i.grade, i.chuc, "
          "i.option1, i.option2, i.option3, i.option4, i.option5, i.option6, "
          "i.option7, i.socket_state, i.socket1, i.socket2, i.socket3, "
          "i.soul_option_id, i.soul_socket_id, i.soul_option, "
          "i.cash_option_sn, i.cash_option_expire, i.cash_option_grade, "
          "i.cash_option1, i.cash_option2, i.cash_option3, i.pet_name, "
          "i.pet_level, i.tameness, i.repleteness, i.date_dead, "
          "i.pet_attribute, i.pet_skill, i.remain_life, i.active_state, "
          "i.auto_buff_skill, i.pet_hue, i.giant_rate, i.pet_exception_list, "
          "i.android_skin, i.android_hair, i.android_face, i.android_name, "
          "i.donor_slots, "
          "l.slot, l.bundles, l.per_bundle, l.price FROM items i JOIN "
          "entrusted_shop_items l ON l.sn = i.sn WHERE i.shop_account_id = ? "
          "AND i.shop_world_id = ? ORDER BY l.slot"},
     {.id = StatementId::kSelectEntrustedShopSold,
      .sql =
          "SELECT seq, item_id, quantity, money, buyer FROM "
          "entrusted_shop_sold WHERE account_id = ? AND world_id = ? ORDER BY "
          "seq"},
     {.id = StatementId::kSelectEntrustedShopBlacklist,
      .sql =
          "SELECT name FROM entrusted_shop_blacklist WHERE account_id = ? AND "
          "world_id = ? ORDER BY name"},
     {.id = StatementId::kInsertEntrustedShop,
      .sql =
          "INSERT INTO entrusted_shops (account_id, world_id, employer_id, "
          "employer_name, template_id, title, state, channel, field_id, x, y, "
          "fh, money, opened_at, closed_at, next_sold_seq, save_seq) VALUES "
          "(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 0)"},
     {.id = StatementId::kUpdateEntrustedShop,
      .sql =
          "UPDATE entrusted_shops SET employer_id = ?, employer_name = ?, "
          "template_id = ?, title = ?, state = ?, channel = ?, field_id = ?, "
          "x = ?, y = ?, fh = ?, money = ?, opened_at = ?, closed_at = ?, "
          "next_sold_seq = ?, save_seq = ? WHERE account_id = ? AND world_id "
          "= ? AND save_seq < ?"},
     {.id = StatementId::kSelectEntrustedShopSaveSeq,
      .sql = "SELECT save_seq FROM entrusted_shops WHERE account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kDeleteEntrustedShop,
      .sql =
          "DELETE FROM entrusted_shops WHERE account_id = ? AND world_id = ?"},
     {.id = StatementId::kDeleteEntrustedShopListings,
      .sql =
          "DELETE FROM entrusted_shop_items WHERE account_id = ? AND world_id "
          "= ?"},
     {.id = StatementId::kDeleteEntrustedShopItems,
      .sql =
          "DELETE FROM items WHERE shop_account_id = ? AND shop_world_id = ?"},
     {.id = StatementId::kDeleteEntrustedShopSold,
      .sql =
          "DELETE FROM entrusted_shop_sold WHERE account_id = ? AND world_id "
          "= ?"},
     {.id = StatementId::kDeleteEntrustedShopBlacklist,
      .sql = "DELETE FROM entrusted_shop_blacklist WHERE account_id = ? AND "
             "world_id = ?"},
     {.id = StatementId::kInsertEntrustedShopItem,
      .sql =
          "INSERT INTO items (sn, character_id, inventory_type, position, "
          "item_slot_type, item_id, cash_item_sn, date_expire, bag_index, "
          "title, number, attribute, equipped_at, prev_bonus_exp_rate, ruc, "
          "cuc, str, dex, int_, luk, max_hp, max_mp, pad, mad, pdd, mdd, acc, "
          "eva, craft, speed, jump, level_up_type, level, exp, durability, "
          "iuc, pvp_damage, reduce_req, special_attribute, durability_max, "
          "inc_req, growth_enchant, ps_enchant, bdr, imdr, dam_r, stat_r, "
          "cuttable, ex_grade_option, item_state, grade, chuc, option1, "
          "option2, option3, option4, option5, option6, option7, "
          "socket_state, socket1, socket2, socket3, soul_option_id, "
          "soul_socket_id, soul_option, cash_option_sn, cash_option_expire, "
          "cash_option_grade, cash_option1, cash_option2, cash_option3, "
          "pet_name, pet_level, tameness, repleteness, date_dead, "
          "pet_attribute, pet_skill, remain_life, active_state, "
          "auto_buff_skill, pet_hue, giant_rate, pet_exception_list, "
          "android_skin, android_hair, android_face, android_name, "
          "donor_slots, "
          "shop_account_id, shop_world_id) VALUES (?, NULLIF(?, 0), ?, ?, ?, "
          "?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
          "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) ON "
          "DUPLICATE KEY "
          "UPDATE character_id = VALUES(character_id), trunk_account_id = "
          "NULL, trunk_world_id = NULL, shop_account_id = "
          "VALUES(shop_account_id), shop_world_id = VALUES(shop_world_id), "
          "inventory_type = VALUES(inventory_type), position = "
          "VALUES(position), item_slot_type = VALUES(item_slot_type), item_id "
          "= VALUES(item_id), cash_item_sn = VALUES(cash_item_sn), "
          "date_expire = VALUES(date_expire), bag_index = VALUES(bag_index), "
          "title = VALUES(title), number = VALUES(number), attribute = "
          "VALUES(attribute), equipped_at = VALUES(equipped_at), "
          "prev_bonus_exp_rate = VALUES(prev_bonus_exp_rate), ruc = "
          "VALUES(ruc), cuc = VALUES(cuc), str = VALUES(str), dex = "
          "VALUES(dex), int_ = VALUES(int_), luk = VALUES(luk), max_hp = "
          "VALUES(max_hp), max_mp = VALUES(max_mp), pad = VALUES(pad), mad = "
          "VALUES(mad), pdd = VALUES(pdd), mdd = VALUES(mdd), acc = "
          "VALUES(acc), eva = VALUES(eva), craft = VALUES(craft), speed = "
          "VALUES(speed), jump = VALUES(jump), level_up_type = "
          "VALUES(level_up_type), level = VALUES(level), exp = VALUES(exp), "
          "durability = VALUES(durability), iuc = VALUES(iuc), pvp_damage = "
          "VALUES(pvp_damage), reduce_req = VALUES(reduce_req), "
          "special_attribute = VALUES(special_attribute), durability_max = "
          "VALUES(durability_max), inc_req = VALUES(inc_req), growth_enchant "
          "= VALUES(growth_enchant), ps_enchant = VALUES(ps_enchant), bdr = "
          "VALUES(bdr), imdr = VALUES(imdr), dam_r = VALUES(dam_r), stat_r = "
          "VALUES(stat_r), cuttable = VALUES(cuttable), ex_grade_option = "
          "VALUES(ex_grade_option), item_state = VALUES(item_state), grade = "
          "VALUES(grade), chuc = VALUES(chuc), option1 = VALUES(option1), "
          "option2 = VALUES(option2), option3 = VALUES(option3), option4 = "
          "VALUES(option4), option5 = VALUES(option5), option6 = "
          "VALUES(option6), option7 = VALUES(option7), socket_state = "
          "VALUES(socket_state), socket1 = VALUES(socket1), socket2 = "
          "VALUES(socket2), socket3 = VALUES(socket3), soul_option_id = "
          "VALUES(soul_option_id), soul_socket_id = VALUES(soul_socket_id), "
          "soul_option = VALUES(soul_option), cash_option_sn = "
          "VALUES(cash_option_sn), cash_option_expire = "
          "VALUES(cash_option_expire), cash_option_grade = "
          "VALUES(cash_option_grade), cash_option1 = VALUES(cash_option1), "
          "cash_option2 = VALUES(cash_option2), cash_option3 = "
          "VALUES(cash_option3), pet_name = VALUES(pet_name), pet_level = "
          "VALUES(pet_level), tameness = VALUES(tameness), repleteness = "
          "VALUES(repleteness), date_dead = VALUES(date_dead), pet_attribute "
          "= VALUES(pet_attribute), pet_skill = VALUES(pet_skill), "
          "remain_life = VALUES(remain_life), active_state = "
          "VALUES(active_state), auto_buff_skill = VALUES(auto_buff_skill), "
          "pet_hue = VALUES(pet_hue), giant_rate = VALUES(giant_rate), "
          "pet_exception_list = VALUES(pet_exception_list), android_skin = "
          "VALUES(android_skin), android_hair = VALUES(android_hair), "
          "android_face = VALUES(android_face), android_name = "
          "VALUES(android_name), donor_slots = VALUES(donor_slots)"},
     {.id = StatementId::kInsertEntrustedShopListing,
      .sql =
          "INSERT INTO entrusted_shop_items (sn, account_id, world_id, slot, "
          "bundles, per_bundle, price) VALUES (?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kInsertEntrustedShopSold,
      .sql = "INSERT INTO entrusted_shop_sold (account_id, world_id, seq, "
             "item_id, quantity, money, buyer) VALUES (?, ?, ?, ?, ?, ?, ?)"},
     {.id = StatementId::kInsertEntrustedShopBlacklist,
      .sql =
          "INSERT INTO entrusted_shop_blacklist (account_id, world_id, name) "
          "VALUES (?, ?, ?)"},
     {.id = StatementId::kCloseOpenEntrustedShops,
      .sql = "UPDATE entrusted_shops SET state = ?, closed_at = ?, save_seq = "
             "save_seq + 1 WHERE world_id = ? AND channel = ? AND state = ?"},
     {.id = StatementId::kSelectStarPlanetRound,
      .sql = "SELECT round_id, ends_at FROM star_planet_round WHERE world_id "
             "= ?"},
     {.id = StatementId::kUpsertStarPlanetRound,
      .sql = "INSERT INTO star_planet_round (world_id, round_id, ends_at) "
             "VALUES (?, ?, ?) ON DUPLICATE KEY UPDATE ends_at = "
             "IF(VALUES(round_id) >= round_id, VALUES(ends_at), ends_at), "
             "round_id = GREATEST(round_id, VALUES(round_id))"},
     {.id = StatementId::kSelectStarPlanetMembers,
      .sql = "SELECT m.character_id, c.name, m.star_point, m.round_star_point, "
             "m.packed_look FROM star_planet_members m JOIN characters c ON "
             "c.id = m.character_id WHERE m.world_id = ?"},
     {.id = StatementId::kUpsertStarPlanetMember,
      .sql = "INSERT INTO star_planet_members (character_id, world_id, "
             "star_point, round_star_point, packed_look) VALUES (?, ?, ?, ?, "
             "?) ON DUPLICATE KEY UPDATE world_id = VALUES(world_id), "
             "star_point = VALUES(star_point), round_star_point = "
             "VALUES(round_star_point), packed_look = VALUES(packed_look)"},
     {.id = StatementId::kSettleStarPlanetMember,
      .sql = "UPDATE star_planet_members SET star_point = ?, round_star_point "
             "= 0 WHERE character_id = ?"},
     {.id = StatementId::kSelectStarPlanetGameScores,
      .sql = "SELECT character_id, game_id, score FROM star_planet_game_scores "
             "WHERE world_id = ?"},
     {.id = StatementId::kUpsertStarPlanetGameScore,
      .sql = "INSERT INTO star_planet_game_scores (character_id, game_id, "
             "world_id, score) VALUES (?, ?, ?, ?) ON DUPLICATE KEY UPDATE "
             "world_id = VALUES(world_id), score = VALUES(score)"},
     {.id = StatementId::kDeleteStarPlanetGameScores,
      .sql = "DELETE FROM star_planet_game_scores WHERE world_id = ?"},
     {.id = StatementId::kSelectStarPlanetShiningStars,
      .sql = "SELECT character_id, round_id, notice_type, notice_rank FROM "
             "star_planet_shining_stars WHERE world_id = ?"},
     {.id = StatementId::kDeleteStarPlanetShiningStars,
      .sql = "DELETE FROM star_planet_shining_stars WHERE world_id = ?"},
     {.id = StatementId::kInsertStarPlanetShiningStar,
      .sql = "INSERT INTO star_planet_shining_stars (character_id, world_id, "
             "round_id, notice_type, notice_rank) VALUES (?, ?, ?, ?, ?) ON "
             "DUPLICATE KEY UPDATE world_id = VALUES(world_id), round_id = "
             "VALUES(round_id), notice_type = VALUES(notice_type), "
             "notice_rank = VALUES(notice_rank)"},
     {.id = StatementId::kSelectAccountStarPlanet,
      .sql = "SELECT reward_day, reward_point FROM account_star_planet WHERE "
             "account_id = ? AND world_id = ?"},
     {.id = StatementId::kUpsertAccountStarPlanet,
      .sql = "INSERT INTO account_star_planet (account_id, world_id, "
             "reward_day, reward_point) VALUES (?, ?, ?, ?) ON DUPLICATE KEY "
             "UPDATE reward_day = VALUES(reward_day), reward_point = "
             "VALUES(reward_point)"},
     {.id = StatementId::kSelectStarFriends,
      .sql = "SELECT s.friend_id, c.account_id, c.name, s.flag FROM "
             "star_friends s JOIN characters c ON c.id = s.friend_id WHERE "
             "s.character_id = ? ORDER BY s.flag, c.name"},
     {.id = StatementId::kSelectStarFriendTarget,
      .sql = "SELECT c.id, c.account_id, c.world_id, c.name, a.grade_code FROM "
             "characters c JOIN accounts a ON a.id = c.account_id WHERE c.name "
             "= ?"},
     {.id = StatementId::kCountStarFriends,
      .sql = "SELECT COUNT(*) FROM star_friends WHERE character_id = ? AND "
             "flag = ?"},
     {.id = StatementId::kUpsertStarFriend,
      .sql = "INSERT INTO star_friends (character_id, friend_id, flag) VALUES "
             "(?, ?, ?) ON DUPLICATE KEY UPDATE flag = VALUES(flag)"},
     {.id = StatementId::kDeleteStarFriend,
      .sql = "DELETE FROM star_friends WHERE character_id = ? AND friend_id = "
             "?"},
     {.id = StatementId::kSelectStarFriendPoints,
      .sql = "SELECT s.friend_id, COALESCE(p.star_point, 0), "
             "COALESCE(g.game_id, 0), COALESCE(g.high_score, 0) FROM "
             "star_friends s LEFT JOIN character_star_planet p ON "
             "p.character_id = s.friend_id LEFT JOIN "
             "character_star_planet_games g ON g.character_id = s.friend_id "
             "WHERE s.character_id = ? AND s.flag = ?"},
#define LONEMS_RECORD_STATEMENTS(Type, member, table, columns, placeholders)   \
  {.id = StatementId::kSelect##Type##Records,                                  \
   .sql =                                                                      \
       "SELECT " columns " FROM " table " WHERE character_id = ? ORDER BY 1"}, \
      {.id = StatementId::kDelete##Type##Records,                              \
       .sql = "DELETE FROM " table " WHERE character_id = ?"},                 \
      {.id = StatementId::kInsert##Type##Records,                              \
       .sql = "INSERT INTO " table " (character_id, " columns                  \
              ") VALUES (?, " placeholders ")"},
     LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_STATEMENTS)
         LONEMS_KEY_MAPPED_TABLES(LONEMS_RECORD_STATEMENTS)
#undef LONEMS_RECORD_STATEMENTS
    }};

constexpr bool StatementsInOrder() {
  for (size_t i = 0; i < kStatements.size(); ++i) {
    if (std::to_underlying(kStatements[i].id) != i) {
      return false;
    }
  }
  return true;
}

static_assert(StatementsInOrder(),
              "kStatements must list every StatementId in enum order");

}  // namespace

std::string_view StatementSql(const StatementId id) {
  return kStatements[std::to_underlying(id)].sql;
}

}  // namespace lonems::db
