#ifndef LONEMS_DB_CHARACTER_RECORD_TABLES_H_
#define LONEMS_DB_CHARACTER_RECORD_TABLES_H_

// T(Type, member, table, columns, placeholders); columns follow Columns().
#define LONEMS_CHARACTER_RECORD_TABLES(T)                                      \
  T(Tour, tours, "character_tours", "seq, value", "?, ?")                      \
  T(CoolTimeOver, cool_time_overs, "cool_time_overs",                          \
    "cool_time_key, ends_at", "?, ?")                                          \
  T(ExpConsumeItem, exp_consume_items, "exp_consume_items",                    \
    "item_id, min_level, max_level, remain_exp", "?, ?, ?, ?")                 \
  T(ExpConsumeRecord, exp_consume_records, "exp_consume_records",              \
    "value0, record_key, value2, value3, value4, time0, time1",                \
    "?, ?, ?, ?, ?, ?, ?")                                                     \
  T(MonsterBattleMobInfo, monster_battle_mobs, "monster_battle_mobs",          \
    "seq, mob_id, level, exp, monster_ability1, monster_ability2, "            \
    "monster_ability3, mob_type, main_character_id, slot_index",               \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                            \
  T(MonsterBattleSkill, monster_battle_skills, "monster_battle_skills",        \
    "seq, skill_id", "?, ?")                                                   \
  T(ItemBag, item_bags, "item_bags", "inventory_type, bag_index, bag_item_id", \
    "?, ?, ?")                                                                 \
  T(ConsumeItemLimit, consume_item_limits, "consume_item_limits",              \
    "item_id, limit_at", "?, ?")                                               \
  T(CashItemCoolTime, cash_item_cool_times, "cash_item_cool_times",            \
    "cool_time_key, ends_at", "?, ?")                                          \
  T(ItemPotSlot, item_pot_slots, "item_pot_slots",                             \
    "slot, life_id, level, last_state, satiety, friendly, "                    \
    "remain_able_friendly, remain_friendly_time, maximum_inc_level, "          \
    "maximum_inc_satiety, last_eat_at, last_sleep_start_at, "                  \
    "last_dec_satiety_at, consumed_last_at",                                   \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                \
  T(SkillCooltime, skill_cooltimes, "skill_cooltimes", "skill_id, remain",     \
    "?, ?")                                                                    \
  T(LinkedSkillLevelUp, linked_skill_level_ups, "linked_skill_level_ups",      \
    "skill_id, level", "?, ?")                                                 \
  T(QuestRecordString, quest_record_strings, "quest_record_strings",           \
    "record_key, value", "?, ?")                                               \
  T(MiniGameRecord, mini_game_records, "mini_game_records",                    \
    "game_id, win, draw, lose, score", "?, ?, ?, ?, ?")                        \
  T(CoupleRecord, couple_records, "couple_records",                            \
    "pair_character_id, pair_character_name, sn, pair_sn", "?, ?, ?, ?")       \
  T(FriendRecord, friend_records, "friend_records",                            \
    "pair_character_id, pair_character_name, sn, pair_sn, friend_item_id",     \
    "?, ?, ?, ?, ?")                                                           \
  T(MarriageRecord, marriage_records, "marriage_records",                      \
    "marriage_no, groom_id, bride_id, status, groom_item_id, "                 \
    "bride_item_id, groom_name, bride_name",                                   \
    "?, ?, ?, ?, ?, ?, ?, ?")                                                  \
  T(MapTransfer, map_transfers, "map_transfers", "list, slot, field_id",       \
    "?, ?, ?")                                                                 \
  T(MonsterBookCard, monster_book_cards, "monster_book_cards",                 \
    "card_id, count", "?, ?")                                                  \
  T(MonsterBookCardId, monster_book_card_ids, "monster_book_card_ids",         \
    "card_id", "?")                                                            \
  T(MonsterBookRecord, monster_book_records, "monster_book_records",           \
    "value0, record_key, name, value3, value4, value5, time0, time1, "         \
    "time2, value9",                                                           \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                            \
  T(DeliveryRecord, delivery_records, "delivery_records",                      \
    "seq, delivery_id, value1, sender_name, sender_flag, sent_at, value5, "    \
    "receiver_name, receiver_flag, delivered, delivered_at, message",          \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                      \
  T(JournalAvatar, journal_avatars, "journal_avatars", "journal_key, look",    \
    "?, ?")                                                                    \
  T(SignAccountRecord, sign_account_records, "sign_account_records",           \
    "record_key, value", "?, ?")                                               \
  T(QuestCompleteRecord, quest_complete_records, "quest_complete_records",     \
    "quest_id, completed_at", "?, ?")                                          \
  T(BuyLimitData, npc_shop_buy_limits, "npc_shop_buy_limits",                  \
    "npc_id, item_index, item_id, count, bought_at", "?, ?, ?, ?, ?")          \
  T(StealMemory, steal_memories, "steal_memories",                             \
    "job_level, slot, skill_id", "?, ?, ?")                                    \
  T(StealSkill, steal_skills, "steal_skills", "skill_id, stolen_skill_id",     \
    "?, ?")                                                                    \
  T(CharacterPotentialSkill, character_potential_skills,                       \
    "character_potential_skills", "pos, skill_id, skill_level, grade",         \
    "?, ?, ?, ?")                                                              \
  T(SoulCollection, soul_collections, "soul_collections", "page, set_soul",    \
    "?, ?")                                                                    \
  T(MonsterLifeInviteInfo, monster_life_invites, "monster_life_invites",       \
    "invite_key, owner_account_id, owner_name, reward_grades", "?, ?, ?, ?")   \
  T(EntryRecord, entry_records, "entry_records", "record_key, entry, value",   \
    "?, ?, ?")                                                                 \
  T(Core, cores, "cores", "slot_type, slot, core_id, left_count",              \
    "?, ?, ?, ?")                                                              \
  T(FarmMonster, farm_monsters, "farm_monsters",                               \
    "seq, monster_id, potential_expire", "?, ?, ?")                            \
  T(TextEquipInfo, text_equip_infos, "text_equip_infos", "info_key, text",     \
    "?, ?")                                                                    \
  T(VoyageLicense, voyage_licenses, "voyage_licenses",                         \
    "seq, destination, value1, value2", "?, ?, ?, ?")                          \
  T(VoyageRecord, voyage_records, "voyage_records",                            \
    "seq, value0, count, recorded_at", "?, ?, ?, ?")                           \
  T(ShortRecord3836, short_records_3836, "short_records_3836",                 \
    "record_key, value", "?, ?")                                               \
  T(IntRecord3836, int_records_3836, "int_records_3836", "record_key, value",  \
    "?, ?")                                                                    \
  T(ShortRecord3551, short_records_3551, "short_records_3551",                 \
    "record_key, value", "?, ?")

#endif  // LONEMS_DB_CHARACTER_RECORD_TABLES_H_
