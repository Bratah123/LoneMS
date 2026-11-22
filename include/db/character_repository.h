#ifndef LONEMS_DB_CHARACTER_REPOSITORY_H_
#define LONEMS_DB_CHARACTER_REPOSITORY_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "db/account_repository.h"
#include "db/connection.h"
#include "db/linked_skill_repository.h"
#include "game/character/character_records.h"
#include "game/constants/skill/skill_constants.h"
#include "game/item/item_slot.h"
#include "user/key_mapped/key_mapped_data.h"

namespace lonems::db {

inline constexpr size_t kCharacterNameLength = 13;
inline constexpr size_t kExtendSpLength = 50;
inline constexpr size_t kItemTitleLength = 13;
// items.pet_exception_list: ten packed u32 item ids
inline constexpr size_t kPetExceptionListLength = 40;
inline constexpr size_t kQuestValueLength = 255;
inline constexpr int64_t kItemSnBlockSize = 1000;

struct Character {
  uint32_t id = 0;
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  FixedString<kCharacterNameLength> name;
  uint8_t gender = 0;
  uint8_t skin = 0;
  int32_t face = 0;
  int32_t hair = 0;
  uint8_t mix_base_hair_color = 255;
  uint8_t mix_add_hair_color = 0;
  uint8_t mix_hair_base_prob = 0;
  uint8_t level = 1;
  int16_t job = 0;
  int16_t str = 12;
  int16_t dex = 5;
  int16_t int_ = 4;
  int16_t luk = 4;
  int32_t hp = 50;
  int32_t max_hp = 50;
  int32_t mp = 5;
  int32_t max_mp = 5;
  int16_t ap = 0;
  int16_t sp = 0;
  FixedBytes<kExtendSpLength> extend_sp;
  int64_t exp = 0;
  int32_t pop = 0;
  int64_t money = 0;
  int32_t wp = 0;
  int32_t temp_exp = 0;
  uint32_t field_id = 0;
  uint8_t portal = 0;
  int32_t unknown_258 = 0;
  int16_t sub_job = 0;
  int32_t def_face_acc = 0;
  uint8_t fatigue = 0;
  int32_t last_fatigue_update_time = 0;
  int32_t charisma_exp = 0;
  int32_t insight_exp = 0;
  int32_t will_exp = 0;
  int32_t craft_exp = 0;
  int32_t sense_exp = 0;
  int32_t charm_exp = 0;
  int16_t day_limit_charisma = 0;
  int16_t day_limit_insight = 0;
  int16_t day_limit_will = 0;
  int16_t day_limit_craft = 0;
  int16_t day_limit_sense = 0;
  int16_t day_limit_charm = 0;
  uint8_t day_limit_charm_by_cash_pr = 0;
  int64_t day_limit_charm_by_cash_pr_at = 0;
  int32_t pvp_exp = 0;
  uint8_t pvp_grade = 0;
  int32_t pvp_point = 0;
  uint8_t pvp_mode_level = game::constants::kPvpModeLevel;
  uint8_t pvp_mode_type = 0;
  int32_t event_point = 0;
  uint8_t alba_activity_id = 0;
  int64_t alba_start_time = 0;
  int32_t alba_duration = 0;
  uint8_t alba_special_reward = 0;
  uint8_t equip_slot_count = 24;
  uint8_t consume_slot_count = 24;
  uint8_t install_slot_count = 24;
  uint8_t etc_slot_count = 24;
  uint8_t cash_slot_count = 96;
  uint8_t zero_is_beta = 0;
  uint32_t zero_link_cash_part = 0;
  int32_t zero_sub_hp = 0;
  int32_t zero_sub_mp = 0;
  uint8_t zero_sub_skin = 0;
  int32_t zero_sub_hair = 0;
  int32_t zero_sub_face = 0;
  int32_t zero_sub_max_hp = 0;
  int32_t zero_sub_max_mp = 0;
  int32_t zero_mix_base_hair_color = 0;
  int32_t zero_mix_add_hair_color = 0;
  int32_t zero_mix_hair_base_prob = 0;
  uint8_t on_family = 0;
  int32_t tot_rank = 0;
  int32_t tot_rank_gap = 0;
  int32_t world_rank = 0;
  int32_t world_rank_gap = 0;
  int64_t reserved_delete_at = 0;
  int32_t trade_money_day = 0;
  int64_t trade_money_today = 0;
  int64_t created_at = 0;
  uint64_t save_seq = 0;

  auto Columns() {
    return std::tie(
        id, account_id, world_id, name, gender, skin, face, hair,
        mix_base_hair_color, mix_add_hair_color, mix_hair_base_prob, level, job,
        str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, extend_sp, exp,
        pop, money, wp, temp_exp, field_id, portal, unknown_258, sub_job,
        def_face_acc, fatigue, last_fatigue_update_time, charisma_exp,
        insight_exp, will_exp, craft_exp, sense_exp, charm_exp,
        day_limit_charisma, day_limit_insight, day_limit_will, day_limit_craft,
        day_limit_sense, day_limit_charm, day_limit_charm_by_cash_pr,
        day_limit_charm_by_cash_pr_at, pvp_exp, pvp_grade, pvp_point,
        pvp_mode_level, pvp_mode_type, event_point, alba_activity_id,
        alba_start_time, alba_duration, alba_special_reward, equip_slot_count,
        consume_slot_count, install_slot_count, etc_slot_count, cash_slot_count,
        zero_is_beta, zero_link_cash_part, zero_sub_hp, zero_sub_mp,
        zero_sub_skin, zero_sub_hair, zero_sub_face, zero_sub_max_hp,
        zero_sub_max_mp, zero_mix_base_hair_color, zero_mix_add_hair_color,
        zero_mix_hair_base_prob, on_family, tot_rank, tot_rank_gap, world_rank,
        world_rank_gap, reserved_delete_at, trade_money_day, trade_money_today,
        created_at, save_seq);
  }
  [[nodiscard]] auto Columns() const {
    return std::tie(
        id, account_id, world_id, name, gender, skin, face, hair,
        mix_base_hair_color, mix_add_hair_color, mix_hair_base_prob, level, job,
        str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, extend_sp, exp,
        pop, money, wp, temp_exp, field_id, portal, unknown_258, sub_job,
        def_face_acc, fatigue, last_fatigue_update_time, charisma_exp,
        insight_exp, will_exp, craft_exp, sense_exp, charm_exp,
        day_limit_charisma, day_limit_insight, day_limit_will, day_limit_craft,
        day_limit_sense, day_limit_charm, day_limit_charm_by_cash_pr,
        day_limit_charm_by_cash_pr_at, pvp_exp, pvp_grade, pvp_point,
        pvp_mode_level, pvp_mode_type, event_point, alba_activity_id,
        alba_start_time, alba_duration, alba_special_reward, equip_slot_count,
        consume_slot_count, install_slot_count, etc_slot_count, cash_slot_count,
        zero_is_beta, zero_link_cash_part, zero_sub_hp, zero_sub_mp,
        zero_sub_skin, zero_sub_hair, zero_sub_face, zero_sub_max_hp,
        zero_sub_max_mp, zero_mix_base_hair_color, zero_mix_add_hair_color,
        zero_mix_hair_base_prob, on_family, tot_rank, tot_rank_gap, world_rank,
        world_rank_gap, reserved_delete_at, trade_money_day, trade_money_today,
        created_at, save_seq);
  }
  [[nodiscard]] auto InsertParams() const {
    return std::tie(
        account_id, world_id, name, gender, skin, face, hair,
        mix_base_hair_color, mix_add_hair_color, mix_hair_base_prob, level, job,
        str, dex, int_, luk, hp, max_hp, mp, max_mp, ap, sp, extend_sp, exp,
        pop, money, wp, temp_exp, field_id, portal, unknown_258, sub_job,
        def_face_acc, fatigue, last_fatigue_update_time, charisma_exp,
        insight_exp, will_exp, craft_exp, sense_exp, charm_exp,
        day_limit_charisma, day_limit_insight, day_limit_will, day_limit_craft,
        day_limit_sense, day_limit_charm, day_limit_charm_by_cash_pr,
        day_limit_charm_by_cash_pr_at, pvp_exp, pvp_grade, pvp_point,
        pvp_mode_level, pvp_mode_type, event_point, alba_activity_id,
        alba_start_time, alba_duration, alba_special_reward, equip_slot_count,
        consume_slot_count, install_slot_count, etc_slot_count, cash_slot_count,
        zero_is_beta, zero_link_cash_part, zero_sub_hp, zero_sub_mp,
        zero_sub_skin, zero_sub_hair, zero_sub_face, zero_sub_max_hp,
        zero_sub_max_mp, zero_mix_base_hair_color, zero_mix_add_hair_color,
        zero_mix_hair_base_prob, on_family, tot_rank, tot_rank_gap, world_rank,
        world_rank_gap, reserved_delete_at, trade_money_day, trade_money_today,
        created_at, save_seq);
  }
  [[nodiscard]] auto UpdateParams() const {
    return std::tie(
        name, gender, skin, face, hair, mix_base_hair_color, mix_add_hair_color,
        mix_hair_base_prob, level, job, str, dex, int_, luk, hp, max_hp, mp,
        max_mp, ap, sp, extend_sp, exp, pop, money, wp, temp_exp, field_id,
        portal, unknown_258, sub_job, def_face_acc, fatigue,
        last_fatigue_update_time, charisma_exp, insight_exp, will_exp,
        craft_exp, sense_exp, charm_exp, day_limit_charisma, day_limit_insight,
        day_limit_will, day_limit_craft, day_limit_sense, day_limit_charm,
        day_limit_charm_by_cash_pr, day_limit_charm_by_cash_pr_at, pvp_exp,
        pvp_grade, pvp_point, pvp_mode_level, pvp_mode_type, event_point,
        alba_activity_id, alba_start_time, alba_duration, alba_special_reward,
        equip_slot_count, consume_slot_count, install_slot_count,
        etc_slot_count, cash_slot_count, zero_is_beta, zero_link_cash_part,
        zero_sub_hp, zero_sub_mp, zero_sub_skin, zero_sub_hair, zero_sub_face,
        zero_sub_max_hp, zero_sub_max_mp, zero_mix_base_hair_color,
        zero_mix_add_hair_color, zero_mix_hair_base_prob, on_family, tot_rank,
        tot_rank_gap, world_rank, world_rank_gap, reserved_delete_at,
        trade_money_day, trade_money_today, save_seq, id, save_seq);
  }
};

struct Item {
  int64_t sn = 0;
  uint32_t character_id = 0;
  uint8_t inventory_type = 0;
  int16_t position = 0;
  uint8_t item_slot_type = 0;
  int32_t item_id = 0;
  int64_t cash_item_sn = 0;
  int64_t date_expire = 0;
  int32_t bag_index = game::item::kNoBagIndex;
  FixedString<kItemTitleLength> title;
  uint16_t number = 1;
  int16_t attribute = 0;
  int64_t equipped_at = 0;
  int32_t prev_bonus_exp_rate = -1;
  uint8_t ruc = 0;
  uint8_t cuc = 0;
  int16_t str = 0;
  int16_t dex = 0;
  int16_t int_ = 0;
  int16_t luk = 0;
  int16_t max_hp = 0;
  int16_t max_mp = 0;
  int16_t pad = 0;
  int16_t mad = 0;
  int16_t pdd = 0;
  int16_t mdd = 0;
  int16_t acc = 0;
  int16_t eva = 0;
  int16_t craft = 0;
  int16_t speed = 0;
  int16_t jump = 0;
  uint8_t level_up_type = 0;
  uint8_t level = 0;
  int64_t exp = 0;
  int32_t durability = -1;
  int32_t iuc = 0;
  int16_t pvp_damage = 0;
  uint8_t reduce_req = 0;
  int16_t special_attribute = 0;
  int32_t durability_max = -1;
  uint8_t inc_req = 0;
  uint8_t growth_enchant = 0;
  uint8_t ps_enchant = 0;
  uint8_t bdr = 0;
  uint8_t imdr = 0;
  uint8_t dam_r = 0;
  uint8_t stat_r = 0;
  uint8_t cuttable = 0;
  int64_t ex_grade_option = 0;
  int32_t item_state = 0;
  uint8_t grade = 0;
  uint8_t chuc = 0;
  uint16_t option1 = 0;
  uint16_t option2 = 0;
  uint16_t option3 = 0;
  uint16_t option4 = 0;
  uint16_t option5 = 0;
  uint16_t option6 = 0;
  uint16_t option7 = 0;
  int16_t socket_state = 0;
  uint16_t socket1 = 0;
  uint16_t socket2 = 0;
  uint16_t socket3 = 0;
  int16_t soul_option_id = 0;
  int16_t soul_socket_id = 0;
  uint16_t soul_option = 0;
  int64_t cash_option_sn = 0;
  int64_t cash_option_expire = 0;
  int32_t cash_option_grade = 0;
  int32_t cash_option1 = 0;
  int32_t cash_option2 = 0;
  int32_t cash_option3 = 0;
  FixedString<kItemTitleLength> pet_name;
  uint8_t pet_level = 1;
  int16_t tameness = 0;
  uint8_t repleteness = 0;
  int64_t date_dead = 0;
  int16_t pet_attribute = 0;
  uint16_t pet_skill = 0;
  int32_t remain_life = 0;
  uint8_t active_state = 0;
  int32_t auto_buff_skill = 0;
  int32_t pet_hue = -1;
  int16_t giant_rate = 100;
  FixedBytes<kPetExceptionListLength> pet_exception_list;
  int16_t android_skin = 0;
  int16_t android_hair = 0;
  int16_t android_face = 0;
  FixedString<kItemTitleLength> android_name;

  auto Columns() {
    return std::tie(
        sn, character_id, inventory_type, position, item_slot_type, item_id,
        cash_item_sn, date_expire, bag_index, title, number, attribute,
        equipped_at, prev_bonus_exp_rate, ruc, cuc, str, dex, int_, luk, max_hp,
        max_mp, pad, mad, pdd, mdd, acc, eva, craft, speed, jump, level_up_type,
        level, exp, durability, iuc, pvp_damage, reduce_req, special_attribute,
        durability_max, inc_req, growth_enchant, ps_enchant, bdr, imdr, dam_r,
        stat_r, cuttable, ex_grade_option, item_state, grade, chuc, option1,
        option2, option3, option4, option5, option6, option7, socket_state,
        socket1, socket2, socket3, soul_option_id, soul_socket_id, soul_option,
        cash_option_sn, cash_option_expire, cash_option_grade, cash_option1,
        cash_option2, cash_option3, pet_name, pet_level, tameness, repleteness,
        date_dead, pet_attribute, pet_skill, remain_life, active_state,
        auto_buff_skill, pet_hue, giant_rate, pet_exception_list, android_skin,
        android_hair, android_face, android_name);
  }
  [[nodiscard]] auto Columns() const {
    return std::tie(
        sn, character_id, inventory_type, position, item_slot_type, item_id,
        cash_item_sn, date_expire, bag_index, title, number, attribute,
        equipped_at, prev_bonus_exp_rate, ruc, cuc, str, dex, int_, luk, max_hp,
        max_mp, pad, mad, pdd, mdd, acc, eva, craft, speed, jump, level_up_type,
        level, exp, durability, iuc, pvp_damage, reduce_req, special_attribute,
        durability_max, inc_req, growth_enchant, ps_enchant, bdr, imdr, dam_r,
        stat_r, cuttable, ex_grade_option, item_state, grade, chuc, option1,
        option2, option3, option4, option5, option6, option7, socket_state,
        socket1, socket2, socket3, soul_option_id, soul_socket_id, soul_option,
        cash_option_sn, cash_option_expire, cash_option_grade, cash_option1,
        cash_option2, cash_option3, pet_name, pet_level, tameness, repleteness,
        date_dead, pet_attribute, pet_skill, remain_life, active_state,
        auto_buff_skill, pet_hue, giant_rate, pet_exception_list, android_skin,
        android_hair, android_face, android_name);
  }
};

struct SkillRecord {
  uint32_t character_id = 0;
  int32_t skill_id = 0;
  int32_t level = 0;
  int32_t master_level = 0;
  int64_t date_expire = 0;

  auto Columns() {
    return std::tie(character_id, skill_id, level, master_level, date_expire);
  }
  [[nodiscard]] auto Columns() const {
    return std::tie(character_id, skill_id, level, master_level, date_expire);
  }
};

struct QuestRecord {
  uint32_t character_id = 0;
  uint16_t quest_id = 0;
  uint8_t state = 0;
  FixedString<kQuestValueLength> value;
  int64_t date_complete = 0;

  auto Columns() {
    return std::tie(character_id, quest_id, state, value, date_complete);
  }
  [[nodiscard]] auto Columns() const {
    return std::tie(character_id, quest_id, state, value, date_complete);
  }
};

struct QuestRecordEx {
  uint32_t character_id = 0;
  uint16_t quest_id = 0;
  FixedString<kQuestValueLength> value;

  auto Columns() { return std::tie(character_id, quest_id, value); }
  [[nodiscard]] auto Columns() const {
    return std::tie(character_id, quest_id, value);
  }
};

// One slot of an account's deck in a world with the carded character's stats
struct CharacterCardSlot {
  uint8_t slot = 0;
  uint32_t character_id = 0;
  uint8_t level = 0;
  int16_t job = 0;

  LONEMS_COLUMNS(slot, character_id, level, job)
};

struct CharacterCardCandidateRow {
  uint32_t id = 0;
  uint8_t level = 0;
  int16_t job = 0;

  LONEMS_COLUMNS(id, level, job)
};

// A save never writes slot_count, so it cannot undo a cash shop purchase
struct TrunkRows {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  uint8_t slot_count = 0;
  int64_t money = 0;
  uint64_t save_seq = 0;
  std::vector<Item> items;
};

// SaveCharacter never writes character_card_deck, only CP 61 does
struct CharacterRows {
  Character character;
  game::character::CharacterDataEx ex;
  game::character::CharacterRecords records;
  user::KeyMappedRecords key_mapped;
  std::vector<Item> items;
  std::vector<SkillRecord> skill_records;
  std::vector<QuestRecord> quest_records;
  std::vector<QuestRecordEx> quest_records_ex;
  std::vector<CharacterCardSlot> character_card_deck;
  // Read at load, never saved: what the account's other characters give
  std::vector<AccountCharacter> account_characters;
  std::vector<LinkedSkill> linked_skills;
  std::vector<uint64_t> claimed_pending_money;
  // Set while a trunk move is unsaved, so both owners write together
  std::optional<TrunkRows> trunk;
  // The account's Maple Points earned since its last save
  std::vector<CashCharge> cash_charges;
};

struct CharacterLookRows {
  std::vector<Character> characters;
  std::vector<Item> items;
  std::vector<QuestRecordEx> quest_records_ex;
  std::vector<CharacterCardSlot> character_card_deck;
};

[[nodiscard]] Result<CharacterLookRows> LoadCharacterLooks(
    Connection& connection, uint32_t account_id, uint8_t world_id);

[[nodiscard]] Result<std::optional<CharacterRows>> LoadCharacter(
    Connection& connection, uint32_t character_id);

[[nodiscard]] Result<uint32_t> CreateCharacter(Connection& connection,
                                               CharacterRows rows);

[[nodiscard]] Result<bool> SaveCharacter(Connection& connection,
                                         const CharacterRows& rows);

// Run inside one Transaction. Saves in id order, a stale one writes nothing
[[nodiscard]] Status SaveCharacters(Connection& connection,
                                    std::span<const CharacterRows> rows);

[[nodiscard]] Result<int64_t> AllocateItemSnBlock(Connection& connection);

[[nodiscard]] Result<std::optional<uint32_t>> FindCharacterIdByName(
    Connection& connection, std::string_view name);

[[nodiscard]] Result<uint32_t> CountCharacters(Connection& connection,
                                               uint32_t account_id,
                                               uint8_t world_id);

// Over every world. 0 when the account has no character
[[nodiscard]] Result<uint8_t> SelectAccountMaxCharacterLevel(
    Connection& connection, uint32_t account_id);

struct CharacterOwner {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
};

[[nodiscard]] Result<bool> DeleteCharacter(Connection& connection,
                                           uint32_t character_id,
                                           CharacterOwner owner);

[[nodiscard]] Result<bool> DeleteReservedCharacter(Connection& connection,
                                                   uint32_t character_id,
                                                   CharacterOwner owner,
                                                   int64_t reserved_before);

[[nodiscard]] Result<bool> CancelReservedDeleteCharacter(Connection& connection,
                                                         uint32_t character_id,
                                                         CharacterOwner owner);

[[nodiscard]] Result<bool> IsCharacterOwnedBy(Connection& connection,
                                              uint32_t character_id,
                                              CharacterOwner owner);

[[nodiscard]] Result<std::vector<CharacterCardSlot>> LoadCharacterCardDeck(
    Connection& connection, uint32_t account_id, uint8_t world_id);

[[nodiscard]] Result<std::vector<CharacterCardCandidateRow>>
LoadCharacterCardCandidates(Connection& connection, uint32_t account_id,
                            uint8_t world_id);

// Run inside Connection::Transaction, 0 marks an empty slot
[[nodiscard]] Status ReplaceCharacterCardDeck(
    Connection& connection, uint32_t account_id, uint8_t world_id,
    std::span<const uint32_t> character_ids);

}  // namespace lonems::db

#endif  // LONEMS_DB_CHARACTER_REPOSITORY_H_
