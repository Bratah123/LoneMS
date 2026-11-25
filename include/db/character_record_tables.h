#ifndef LONEMS_DB_CHARACTER_RECORD_TABLES_H_
#define LONEMS_DB_CHARACTER_RECORD_TABLES_H_

// T(Type, member, table, columns, placeholders), columns as in Columns()
#define LONEMS_CHARACTER_RECORD_TABLES(T)                                      \
  T(Tour, tours, "character_tours", "seq, value", "?, ?")                      \
  T(CoolTimeOver, cool_time_overs, "cool_time_overs",                          \
    "cool_time_key, ends_at", "?, ?")                                          \
  T(ExpConsumeItem, exp_consume_items, "exp_consume_items",                    \
    "item_id, min_level, max_level, remain_exp", "?, ?, ?, ?")                 \
  T(PotionPot, potion_pots, "potion_pots",                                     \
    "unknown_value0, record_key, max_value, hp, mp, unknown_date_20, "         \
    "date_expire",                                                             \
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
  T(FameRecord, fame_records, "fame_records", "target_id, given_at", "?, ?")   \
  T(MonsterBookCard, monster_book_cards, "monster_book_cards",                 \
    "card_id, count", "?, ?")                                                  \
  T(MonsterBookSetActivation, monster_book_activated_sets,                     \
    "monster_book_activated_sets", "set_id", "?")                              \
  T(FamiliarRecord, familiars, "familiars",                                    \
    "unknown_value0, familiar_id, name, unknown_flag_21, max_vitality, "       \
    "fatigue, last_inc_date, unknown_date_36, "                                \
    "date_expire, vitality",                                                   \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                            \
  T(NewYearCardRecord, new_year_card_records, "new_year_card_records",         \
    "seq, sn, owner_character_id, sender_name, sender_discard, date_sent, "    \
    "target_id, target_name, target_discard, target_received, date_received, " \
    "content",                                                                 \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                      \
  T(JournalAvatar, journal_avatars, "journal_avatars", "journal_key, look",    \
    "?, ?")                                                                    \
  T(SignAccountRecord, sign_account_records, "sign_account_records",           \
    "record_key, value", "?, ?")                                               \
  T(SupplementalQuestComplete, supplemental_quest_completes,                   \
    "supplemental_quest_completes", "quest_id, completed_at", "?, ?")          \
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
  T(TimedRecord, timed_records, "timed_records",                               \
    "record_key, period_kind, period, value", "?, ?, ?, ?")                    \
  T(Core, cores, "cores", "slot_type, slot, core_id, left_count",              \
    "?, ?, ?, ?")                                                              \
  T(FarmMonster, farm_monsters, "farm_monsters",                               \
    "seq, monster_id, potential_expire", "?, ?, ?")                            \
  T(TextEquipInfo, text_equip_infos, "text_equip_infos", "info_key, text",     \
    "?, ?")                                                                    \
  T(VoyageLicense, voyage_licenses, "voyage_licenses",                         \
    "seq, destination, voyage_count, unknown_value2", "?, ?, ?, ?")            \
  T(VoyageRecord, voyage_records, "voyage_records",                            \
    "seq, item_id, count, recorded_at", "?, ?, ?, ?")                          \
  T(VoyageSettlementItem, voyage_settlement_items, "voyage_settlement_items",  \
    "seq, item_id, quantity", "?, ?, ?")                                       \
  T(LevelUpPresentCoin, level_up_present_coins, "level_up_present_coins",      \
    "record_key, value", "?, ?")                                               \
  T(LevelUpPresentGift, level_up_present_gifts, "level_up_present_gifts",      \
    "record_key, value", "?, ?")                                               \
  T(UnknownShortMap3551, unknown_short_map_3551, "unknown_short_map_3551",     \
    "record_key, value", "?, ?")                                               \
  T(EventNameTag, event_name_tags, "event_name_tags",                          \
    "category, tag_states, active_tag", "?, ?, ?")                             \
  T(WishItem, wish_items, "wish_items", "slot, commodity_sn", "?, ?")          \
  T(BlackListTarget, black_list, "black_list", "target_ign", "?")              \
  T(BeautyAlbumSlot, beauty_album_slots, "beauty_album_slots",                 \
    "slot, look, mix_base_hair_color, mix_add_hair_color, "                    \
    "mix_hair_base_prob",                                                      \
    "?, ?, ?, ?, ?")                                                           \
  T(TheSeedRecord, the_seed_records, "character_the_seed",                     \
    "phase, floor, floors_cleared_top, remain_ms, init_ms, elapsed_ms, "       \
    "top_elapsed_ms, points_earned, exp_earned, box_item_id, end_reason, "     \
    "set_best, pills, log",                                                    \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                                \
  T(StarPlanetRecord, star_planet_records, "character_star_planet",            \
    "star_point, round_star_point, settled_round, shining_star_expire, "       \
    "shining_star_count, notice_pending, notice_type, notice_rank, "           \
    "return_field, return_portal, matching_penalty_until, "                    \
    "matching_penalty_seconds, daily_day, daily_star_point, "                  \
    "exp_gauge_redeemed_day, screen_message_at",                               \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?")                          \
  T(StarPlanetGameRecord, star_planet_games, "character_star_planet_games",    \
    "game_id, rank_score, play_count, rank_sum, win_count, lose_count, "       \
    "draw_count, high_score, option_owned, option_selected",                   \
    "?, ?, ?, ?, ?, ?, ?, ?, ?, ?")

#endif  // LONEMS_DB_CHARACTER_RECORD_TABLES_H_
