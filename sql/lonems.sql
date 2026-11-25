-- LoneMS schema for MariaDB. Run once as root.

SET NAMES utf8mb4;

CREATE DATABASE lonems CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci;
-- Dev password. In production, change it here and set LONEMS_DB_PASSWORD on the server to match.
CREATE USER IF NOT EXISTS 'lonems'@'localhost' IDENTIFIED BY 'lonems';
GRANT ALL ON lonems.* TO 'lonems'@'localhost';
USE lonems;

CREATE TABLE schema_version (
  id TINYINT UNSIGNED NOT NULL DEFAULT 1,
  version INT UNSIGNED NOT NULL,
  PRIMARY KEY (id),
  CONSTRAINT schema_version_single_row CHECK (id = 1)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

INSERT INTO schema_version (id, version) VALUES (1, 46);

CREATE TABLE accounts (
  id INT UNSIGNED NOT NULL AUTO_INCREMENT,
  name VARCHAR(32) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL,
  password_hash VARCHAR(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL,
  pic_hash VARCHAR(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
  pin_hash VARCHAR(128) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
  gender TINYINT UNSIGNED NOT NULL DEFAULT 10,
  grade_code TINYINT UNSIGNED NOT NULL DEFAULT 0,
  sub_grade_code INT UNSIGNED NOT NULL DEFAULT 0,
  vip_grade INT NOT NULL DEFAULT 0,
  country_id TINYINT UNSIGNED NOT NULL DEFAULT 0,
  purchase_exp TINYINT UNSIGNED NOT NULL DEFAULT 0,
  reg_stat_id TINYINT UNSIGNED NOT NULL DEFAULT 0,
  use_day INT NOT NULL DEFAULT 0,
  is_begining_user TINYINT UNSIGNED NOT NULL DEFAULT 0,
  character_slots TINYINT UNSIGNED NOT NULL DEFAULT 4,
  buy_char_count INT NOT NULL DEFAULT 0,
  rename_count TINYINT UNSIGNED NOT NULL DEFAULT 0,
  nx_credit INT NOT NULL DEFAULT 0,
  nx_prepaid INT NOT NULL DEFAULT 0,
  maple_point INT NOT NULL DEFAULT 0,
  reward_point INT NOT NULL DEFAULT 0,
  vote_point INT NOT NULL DEFAULT 0,
  block_reason TINYINT UNSIGNED NOT NULL DEFAULT 0,
  block_expire BIGINT NOT NULL DEFAULT 0,
  chat_block_reason TINYINT UNSIGNED NOT NULL DEFAULT 0,
  chat_unblock_at BIGINT NOT NULL DEFAULT 0,
  last_login_ip VARCHAR(45) CHARACTER SET ascii COLLATE ascii_bin NOT NULL DEFAULT '',
  last_machine_id VARBINARY(16) NOT NULL DEFAULT '',
  last_login_at BIGINT NOT NULL DEFAULT 0,
  last_logout_at BIGINT NOT NULL DEFAULT 0,
  created_at BIGINT NOT NULL,
  save_seq BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (id),
  UNIQUE KEY accounts_name (name),
  KEY accounts_last_machine_id (last_machine_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE machine_blocks (
  machine_id BINARY(16) NOT NULL,
  block_reason TINYINT UNSIGNED NOT NULL DEFAULT 0,
  block_expire BIGINT NOT NULL DEFAULT 0,
  account_id INT UNSIGNED NOT NULL DEFAULT 0,
  blocked_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (machine_id),
  KEY machine_blocks_account (account_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE characters (
  id INT UNSIGNED NOT NULL AUTO_INCREMENT,
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  name VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL,
  gender TINYINT UNSIGNED NOT NULL,
  skin TINYINT UNSIGNED NOT NULL,
  face INT NOT NULL,
  hair INT NOT NULL,
  mix_base_hair_color TINYINT UNSIGNED NOT NULL DEFAULT 255,
  mix_add_hair_color TINYINT UNSIGNED NOT NULL DEFAULT 0,
  mix_hair_base_prob TINYINT UNSIGNED NOT NULL DEFAULT 0,
  level TINYINT UNSIGNED NOT NULL DEFAULT 1,
  job SMALLINT NOT NULL DEFAULT 0,
  str SMALLINT NOT NULL DEFAULT 12,
  dex SMALLINT NOT NULL DEFAULT 5,
  int_ SMALLINT NOT NULL DEFAULT 4,
  luk SMALLINT NOT NULL DEFAULT 4,
  hp INT NOT NULL DEFAULT 50,
  max_hp INT NOT NULL DEFAULT 50,
  mp INT NOT NULL DEFAULT 5,
  max_mp INT NOT NULL DEFAULT 5,
  ap SMALLINT NOT NULL DEFAULT 0,
  sp SMALLINT NOT NULL DEFAULT 0,
  extend_sp VARBINARY(50) NOT NULL DEFAULT '',
  exp BIGINT NOT NULL DEFAULT 0,
  pop INT NOT NULL DEFAULT 0,
  money BIGINT NOT NULL DEFAULT 0,
  wp INT NOT NULL DEFAULT 0,
  temp_exp INT NOT NULL DEFAULT 0,
  field_id INT UNSIGNED NOT NULL DEFAULT 0,
  portal TINYINT UNSIGNED NOT NULL DEFAULT 0,
  unknown_258 INT NOT NULL DEFAULT 0,
  sub_job SMALLINT NOT NULL DEFAULT 0,
  def_face_acc INT NOT NULL DEFAULT 0,
  fatigue TINYINT UNSIGNED NOT NULL DEFAULT 0,
  last_fatigue_update_time INT NOT NULL DEFAULT 0,
  charisma_exp INT NOT NULL DEFAULT 0,
  insight_exp INT NOT NULL DEFAULT 0,
  will_exp INT NOT NULL DEFAULT 0,
  craft_exp INT NOT NULL DEFAULT 0,
  sense_exp INT NOT NULL DEFAULT 0,
  charm_exp INT NOT NULL DEFAULT 0,
  day_limit_charisma SMALLINT NOT NULL DEFAULT 0,
  day_limit_insight SMALLINT NOT NULL DEFAULT 0,
  day_limit_will SMALLINT NOT NULL DEFAULT 0,
  day_limit_craft SMALLINT NOT NULL DEFAULT 0,
  day_limit_sense SMALLINT NOT NULL DEFAULT 0,
  day_limit_charm SMALLINT NOT NULL DEFAULT 0,
  day_limit_charm_by_cash_pr TINYINT UNSIGNED NOT NULL DEFAULT 0,
  day_limit_charm_by_cash_pr_at BIGINT NOT NULL DEFAULT 0,
  pvp_exp INT NOT NULL DEFAULT 0,
  pvp_grade TINYINT UNSIGNED NOT NULL DEFAULT 0,
  pvp_point INT NOT NULL DEFAULT 0,
  pvp_mode_level TINYINT UNSIGNED NOT NULL DEFAULT 2,
  pvp_mode_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  event_point INT NOT NULL DEFAULT 0,
  alba_activity_id TINYINT UNSIGNED NOT NULL DEFAULT 0,
  alba_start_time BIGINT NOT NULL DEFAULT 0,
  alba_duration INT NOT NULL DEFAULT 0,
  alba_special_reward TINYINT UNSIGNED NOT NULL DEFAULT 0,
  equip_slot_count TINYINT UNSIGNED NOT NULL DEFAULT 24,
  consume_slot_count TINYINT UNSIGNED NOT NULL DEFAULT 24,
  install_slot_count TINYINT UNSIGNED NOT NULL DEFAULT 24,
  etc_slot_count TINYINT UNSIGNED NOT NULL DEFAULT 24,
  cash_slot_count TINYINT UNSIGNED NOT NULL DEFAULT 96,
  zero_is_beta TINYINT UNSIGNED NOT NULL DEFAULT 0,
  zero_link_cash_part INT UNSIGNED NOT NULL DEFAULT 0,
  zero_sub_hp INT NOT NULL DEFAULT 0,
  zero_sub_mp INT NOT NULL DEFAULT 0,
  zero_sub_skin TINYINT UNSIGNED NOT NULL DEFAULT 0,
  zero_sub_hair INT NOT NULL DEFAULT 0,
  zero_sub_face INT NOT NULL DEFAULT 0,
  zero_sub_max_hp INT NOT NULL DEFAULT 0,
  zero_sub_max_mp INT NOT NULL DEFAULT 0,
  zero_mix_base_hair_color INT NOT NULL DEFAULT 0,
  zero_mix_add_hair_color INT NOT NULL DEFAULT 0,
  zero_mix_hair_base_prob INT NOT NULL DEFAULT 0,
  on_family TINYINT UNSIGNED NOT NULL DEFAULT 0,
  tot_rank INT NOT NULL DEFAULT 0,
  tot_rank_gap INT NOT NULL DEFAULT 0,
  world_rank INT NOT NULL DEFAULT 0,
  world_rank_gap INT NOT NULL DEFAULT 0,
  reserved_delete_at BIGINT NOT NULL DEFAULT 0,
  trade_money_day INT NOT NULL DEFAULT 0,
  trade_money_today BIGINT NOT NULL DEFAULT 0,
  created_at BIGINT NOT NULL,
  save_seq BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (id),
  UNIQUE KEY characters_name (name),
  KEY characters_account_world (account_id, world_id),
  CONSTRAINT characters_account FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE dojang_worlds (
  world_id TINYINT UNSIGNED NOT NULL,
  week_offset INT NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE dojang_rankings (
  character_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  week INT NOT NULL,
  best_seconds INT UNSIGNED NOT NULL,
  cleared_at BIGINT NOT NULL,
  final_place INT UNSIGNED NOT NULL DEFAULT 0,
  gift_claimed TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, week),
  KEY dojang_rankings_board (world_id, week, best_seconds),
  CONSTRAINT dojang_rankings_character FOREIGN KEY (character_id)
    REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE tower_rankings (
  world_id TINYINT UNSIGNED NOT NULL,
  character_id INT UNSIGNED NOT NULL,
  account_id INT UNSIGNED NOT NULL DEFAULT 0,
  name VARCHAR(13) NOT NULL DEFAULT '',
  floor TINYINT UNSIGNED NOT NULL DEFAULT 0,
  time_sec INT UNSIGNED NOT NULL DEFAULT 0,
  recorded_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id, character_id),
  KEY tower_rankings_board (world_id, floor, time_sec, recorded_at),
  CONSTRAINT tower_rankings_character FOREIGN KEY (character_id)
    REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE tower_world_firsts (
  world_id TINYINT UNSIGNED NOT NULL,
  kind TINYINT UNSIGNED NOT NULL,
  character_id INT UNSIGNED NOT NULL DEFAULT 0,
  name VARCHAR(13) NOT NULL DEFAULT '',
  recorded_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id, kind)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_card_decks (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL,
  character_id INT UNSIGNED NOT NULL,
  PRIMARY KEY (account_id, world_id, slot),
  UNIQUE KEY character_card_decks_unique_character (character_id),
  CONSTRAINT character_card_decks_slot CHECK (slot < 9),
  CONSTRAINT character_card_decks_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE,
  CONSTRAINT character_card_decks_character FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE SEQUENCE item_sn_sequence START WITH 1 INCREMENT BY 1000 CACHE 0;

CREATE TABLE trunks (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  slot_count TINYINT UNSIGNED NOT NULL DEFAULT 4,
  money BIGINT NOT NULL DEFAULT 0,
  save_seq BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, world_id),
  CONSTRAINT trunks_account FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE entrusted_shops (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  employer_id INT UNSIGNED NOT NULL,
  employer_name VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL DEFAULT '',
  template_id INT NOT NULL DEFAULT 0,
  title VARCHAR(50) NOT NULL DEFAULT '',
  state TINYINT UNSIGNED NOT NULL DEFAULT 0,
  channel TINYINT UNSIGNED NOT NULL DEFAULT 0,
  field_id INT NOT NULL DEFAULT 0,
  x SMALLINT NOT NULL DEFAULT 0,
  y SMALLINT NOT NULL DEFAULT 0,
  fh SMALLINT NOT NULL DEFAULT 0,
  money BIGINT NOT NULL DEFAULT 0,
  opened_at BIGINT NOT NULL DEFAULT 0,
  closed_at BIGINT NOT NULL DEFAULT 0,
  next_sold_seq INT NOT NULL DEFAULT 0,
  save_seq BIGINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, world_id),
  CONSTRAINT entrusted_shops_account FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE items (
  sn BIGINT NOT NULL,
  character_id INT UNSIGNED NULL,
  trunk_account_id INT UNSIGNED NULL,
  trunk_world_id TINYINT UNSIGNED NULL,
  shop_account_id INT UNSIGNED NULL,
  shop_world_id TINYINT UNSIGNED NULL,
  inventory_type TINYINT UNSIGNED NOT NULL,
  position SMALLINT NOT NULL,
  item_slot_type TINYINT UNSIGNED NOT NULL,
  item_id INT NOT NULL,
  cash_item_sn BIGINT NOT NULL DEFAULT 0,
  date_expire BIGINT NOT NULL DEFAULT 0,
  bag_index INT NOT NULL DEFAULT -1,
  title VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL DEFAULT '',
  number SMALLINT UNSIGNED NOT NULL DEFAULT 1,
  attribute SMALLINT NOT NULL DEFAULT 0,
  equipped_at BIGINT NOT NULL DEFAULT 0,
  prev_bonus_exp_rate INT NOT NULL DEFAULT -1,
  ruc TINYINT UNSIGNED NOT NULL DEFAULT 0,
  cuc TINYINT UNSIGNED NOT NULL DEFAULT 0,
  str SMALLINT NOT NULL DEFAULT 0,
  dex SMALLINT NOT NULL DEFAULT 0,
  int_ SMALLINT NOT NULL DEFAULT 0,
  luk SMALLINT NOT NULL DEFAULT 0,
  max_hp SMALLINT NOT NULL DEFAULT 0,
  max_mp SMALLINT NOT NULL DEFAULT 0,
  pad SMALLINT NOT NULL DEFAULT 0,
  mad SMALLINT NOT NULL DEFAULT 0,
  pdd SMALLINT NOT NULL DEFAULT 0,
  mdd SMALLINT NOT NULL DEFAULT 0,
  acc SMALLINT NOT NULL DEFAULT 0,
  eva SMALLINT NOT NULL DEFAULT 0,
  craft SMALLINT NOT NULL DEFAULT 0,
  speed SMALLINT NOT NULL DEFAULT 0,
  jump SMALLINT NOT NULL DEFAULT 0,
  level_up_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  level TINYINT UNSIGNED NOT NULL DEFAULT 0,
  exp BIGINT NOT NULL DEFAULT 0,
  durability INT NOT NULL DEFAULT -1,
  iuc INT NOT NULL DEFAULT 0,
  donor_slots TINYINT UNSIGNED NOT NULL DEFAULT 0,
  pvp_damage SMALLINT NOT NULL DEFAULT 0,
  reduce_req TINYINT UNSIGNED NOT NULL DEFAULT 0,
  special_attribute SMALLINT NOT NULL DEFAULT 0,
  durability_max INT NOT NULL DEFAULT -1,
  inc_req TINYINT UNSIGNED NOT NULL DEFAULT 0,
  growth_enchant TINYINT UNSIGNED NOT NULL DEFAULT 0,
  ps_enchant TINYINT UNSIGNED NOT NULL DEFAULT 0,
  bdr TINYINT UNSIGNED NOT NULL DEFAULT 0,
  imdr TINYINT UNSIGNED NOT NULL DEFAULT 0,
  dam_r TINYINT UNSIGNED NOT NULL DEFAULT 0,
  stat_r TINYINT UNSIGNED NOT NULL DEFAULT 0,
  cuttable TINYINT UNSIGNED NOT NULL DEFAULT 0,
  ex_grade_option BIGINT NOT NULL DEFAULT 0,
  item_state INT NOT NULL DEFAULT 0,
  grade TINYINT UNSIGNED NOT NULL DEFAULT 0,
  chuc TINYINT UNSIGNED NOT NULL DEFAULT 0,
  option1 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  option2 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  option3 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  option4 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  option5 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  option6 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  option7 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  socket_state SMALLINT NOT NULL DEFAULT 0,
  socket1 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  socket2 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  socket3 SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  soul_option_id SMALLINT NOT NULL DEFAULT 0,
  soul_socket_id SMALLINT NOT NULL DEFAULT 0,
  soul_option SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  cash_option_sn BIGINT NOT NULL DEFAULT 0,
  cash_option_expire BIGINT NOT NULL DEFAULT 0,
  cash_option_grade INT NOT NULL DEFAULT 0,
  cash_option1 INT NOT NULL DEFAULT 0,
  cash_option2 INT NOT NULL DEFAULT 0,
  cash_option3 INT NOT NULL DEFAULT 0,
  pet_name VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL DEFAULT '',
  pet_level TINYINT UNSIGNED NOT NULL DEFAULT 1,
  tameness SMALLINT NOT NULL DEFAULT 0,
  repleteness TINYINT UNSIGNED NOT NULL DEFAULT 0,
  date_dead BIGINT NOT NULL DEFAULT 0,
  pet_attribute SMALLINT NOT NULL DEFAULT 0,
  pet_skill SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  remain_life INT NOT NULL DEFAULT 0,
  active_state TINYINT UNSIGNED NOT NULL DEFAULT 0,
  auto_buff_skill INT NOT NULL DEFAULT 0,
  pet_hue INT NOT NULL DEFAULT -1,
  giant_rate SMALLINT NOT NULL DEFAULT 100,
  pet_exception_list VARBINARY(40) NOT NULL DEFAULT '',
  android_skin SMALLINT NOT NULL DEFAULT 0,
  android_hair SMALLINT NOT NULL DEFAULT 0,
  android_face SMALLINT NOT NULL DEFAULT 0,
  android_name VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL DEFAULT '',
  PRIMARY KEY (sn),
  KEY items_character (character_id, inventory_type, position),
  KEY items_trunk (trunk_account_id, trunk_world_id, inventory_type, position),
  KEY items_shop (shop_account_id, shop_world_id),
  CONSTRAINT items_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT items_trunk_owner FOREIGN KEY (trunk_account_id, trunk_world_id) REFERENCES trunks (account_id, world_id) ON DELETE CASCADE,
  CONSTRAINT items_shop_owner FOREIGN KEY (shop_account_id, shop_world_id) REFERENCES entrusted_shops (account_id, world_id) ON DELETE CASCADE,
  CONSTRAINT items_one_owner CHECK ((character_id IS NOT NULL) + (trunk_account_id IS NOT NULL) + (shop_account_id IS NOT NULL) = 1 AND (trunk_account_id IS NULL) = (trunk_world_id IS NULL) AND (shop_account_id IS NULL) = (shop_world_id IS NULL))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE entrusted_shop_items (
  sn BIGINT NOT NULL,
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL,
  bundles SMALLINT UNSIGNED NOT NULL,
  per_bundle SMALLINT UNSIGNED NOT NULL,
  price BIGINT NOT NULL,
  PRIMARY KEY (sn),
  KEY entrusted_shop_items_shop (account_id, world_id),
  CONSTRAINT entrusted_shop_items_item FOREIGN KEY (sn) REFERENCES items (sn) ON DELETE CASCADE,
  CONSTRAINT entrusted_shop_items_shop FOREIGN KEY (account_id, world_id) REFERENCES entrusted_shops (account_id, world_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE entrusted_shop_sold (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  seq INT NOT NULL,
  item_id INT NOT NULL,
  quantity SMALLINT UNSIGNED NOT NULL,
  money BIGINT NOT NULL,
  buyer VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL,
  PRIMARY KEY (account_id, world_id, seq),
  CONSTRAINT entrusted_shop_sold_shop FOREIGN KEY (account_id, world_id) REFERENCES entrusted_shops (account_id, world_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE entrusted_shop_blacklist (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  name VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL,
  PRIMARY KEY (account_id, world_id, name),
  CONSTRAINT entrusted_shop_blacklist_shop FOREIGN KEY (account_id, world_id) REFERENCES entrusted_shops (account_id, world_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE skill_records (
  character_id INT UNSIGNED NOT NULL,
  skill_id INT NOT NULL,
  level INT NOT NULL,
  master_level INT NOT NULL DEFAULT 0,
  date_expire BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, skill_id),
  CONSTRAINT skill_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE skill_macros (
  character_id INT UNSIGNED NOT NULL,
  position TINYINT UNSIGNED NOT NULL,
  name VARCHAR(13) NOT NULL DEFAULT '',
  mute TINYINT UNSIGNED NOT NULL DEFAULT 0,
  skill1 INT NOT NULL DEFAULT 0,
  skill2 INT NOT NULL DEFAULT 0,
  skill3 INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, position),
  CONSTRAINT skill_macros_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE quest_records (
  character_id INT UNSIGNED NOT NULL,
  quest_id SMALLINT UNSIGNED NOT NULL,
  state TINYINT UNSIGNED NOT NULL,
  value VARCHAR(255) NOT NULL DEFAULT '',
  date_complete BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, quest_id),
  CONSTRAINT quest_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE quest_records_ex (
  character_id INT UNSIGNED NOT NULL,
  quest_id SMALLINT UNSIGNED NOT NULL,
  value VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, quest_id),
  CONSTRAINT quest_records_ex_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_data_ex (
  character_id INT UNSIGNED NOT NULL,
  friend_max TINYINT UNSIGNED NOT NULL DEFAULT 30,
  parent_character VARCHAR(13) NOT NULL DEFAULT '',
  pet_active_skill_cool_time1 INT NOT NULL DEFAULT 0,
  pet_active_skill_cool_time2 INT NOT NULL DEFAULT 0,
  pet_active_skill_cool_time3 INT NOT NULL DEFAULT 0,
  equip_ext_expire BIGINT NOT NULL DEFAULT 0,
  monster_book_cover_id INT NOT NULL DEFAULT 0,
  monster_book_selected_set_id INT NOT NULL DEFAULT 0,
  honor_level INT NOT NULL DEFAULT 0,
  honor_exp INT NOT NULL DEFAULT 0,
  honor_exp_earned INT NOT NULL DEFAULT 0,
  return_effect_used_item_id INT NOT NULL DEFAULT 0,
  memorial_cube_item_id INT NOT NULL DEFAULT 0,
  memorial_cube_equip_position INT NOT NULL DEFAULT 0,
  farm_online TINYINT UNSIGNED NOT NULL DEFAULT 0,
  monster_life_invite_reward_grade TINYINT UNSIGNED NOT NULL DEFAULT 0,
  unknown_3832 TINYINT UNSIGNED NOT NULL DEFAULT 0,
  monster_battle_ladder_user TINYINT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_riding_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_captured_mob_index TINYINT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_captured_mob1 INT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_captured_mob2 INT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_captured_mob3 INT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_captured_mob4 INT UNSIGNED NOT NULL DEFAULT 0,
  wild_hunter_captured_mob5 INT UNSIGNED NOT NULL DEFAULT 0,
  mb_skill_slot_character_id INT UNSIGNED NOT NULL DEFAULT 0,
  mb_attack_skill_slot1 INT NOT NULL DEFAULT 0,
  mb_defence_skill_slot1 INT NOT NULL DEFAULT 0,
  mb_attack_skill_slot2 INT NOT NULL DEFAULT 0,
  mb_defence_skill_slot2 INT NOT NULL DEFAULT 0,
  mb_attack_skill_slot3 INT NOT NULL DEFAULT 0,
  mb_defence_skill_slot3 INT NOT NULL DEFAULT 0,
  mb_ladder_world_id INT NOT NULL DEFAULT 0,
  mb_ladder_account_id INT UNSIGNED NOT NULL DEFAULT 0,
  mb_ladder_character_id INT UNSIGNED NOT NULL DEFAULT 0,
  mb_ladder_point INT NOT NULL DEFAULT 0,
  mb_ladder_win INT NOT NULL DEFAULT 0,
  mb_ladder_defeat INT NOT NULL DEFAULT 0,
  mb_ladder_draw INT NOT NULL DEFAULT 0,
  mb_ladder_count_battle INT NOT NULL DEFAULT 0,
  mb_ladder_count_pvp INT NOT NULL DEFAULT 0,
  mb_ladder_bp_update_at BIGINT NOT NULL DEFAULT 0,
  mb_ladder_pvp_update_at BIGINT NOT NULL DEFAULT 0,
  mb_ladder_register_at BIGINT NOT NULL DEFAULT 0,
  dress_up_face INT NOT NULL DEFAULT 0,
  dress_up_hair INT NOT NULL DEFAULT 0,
  dress_up_clothe INT NOT NULL DEFAULT 0,
  dress_up_skin TINYINT UNSIGNED NOT NULL DEFAULT 0,
  dress_up_mix_base_hair_color INT NOT NULL DEFAULT 0,
  dress_up_mix_add_hair_color INT NOT NULL DEFAULT 0,
  dress_up_mix_hair_base_prob INT NOT NULL DEFAULT 0,
  basic_eff_on INT NOT NULL DEFAULT 0,
  basic_eff_serial INT NOT NULL DEFAULT 0,
  basic_eff_unknown_time BIGINT NOT NULL DEFAULT 0,
  basic_eff_name VARCHAR(255) NOT NULL DEFAULT '',
  damage_skin_id INT NOT NULL DEFAULT 0,
  farm_name VARCHAR(13) NOT NULL DEFAULT '',
  farm_point INT NOT NULL DEFAULT 0,
  farm_level INT NOT NULL DEFAULT 0,
  farm_exp INT NOT NULL DEFAULT 0,
  farm_deco_point INT NOT NULL DEFAULT 0,
  farm_cash INT NOT NULL DEFAULT 0,
  farm_gender TINYINT UNSIGNED NOT NULL DEFAULT 0,
  farm_theme INT NOT NULL DEFAULT 0,
  farm_slot_extend INT NOT NULL DEFAULT 0,
  farm_locker_slot_count INT NOT NULL DEFAULT 0,
  farm_last_world_id INT NOT NULL DEFAULT 0,
  farm_status INT NOT NULL DEFAULT 0,
  like_point INT NOT NULL DEFAULT 0,
  like_point_inc_at BIGINT NOT NULL DEFAULT 0,
  like_point_season INT NOT NULL DEFAULT 0,
  voyage_has_vessel TINYINT UNSIGNED NOT NULL DEFAULT 0,
  voyage_vessel_rank TINYINT UNSIGNED NOT NULL DEFAULT 0,
  voyage_vessel_level INT UNSIGNED NOT NULL DEFAULT 0,
  voyage_vessel_exp INT UNSIGNED NOT NULL DEFAULT 0,
  voyage_vessel_energy INT UNSIGNED NOT NULL DEFAULT 0,
  voyage_vessel_unknown_time BIGINT NOT NULL DEFAULT 0,
  core_aura_unknown_value0 INT NOT NULL DEFAULT 0,
  core_aura_unknown_value1 INT NOT NULL DEFAULT 0,
  core_aura_unknown_value2 INT NOT NULL DEFAULT 0,
  core_aura_level INT NOT NULL DEFAULT 0,
  core_aura_unknown_value4 INT NOT NULL DEFAULT 0,
  core_aura_pad INT NOT NULL DEFAULT 0,
  core_aura_dex INT NOT NULL DEFAULT 0,
  core_aura_luk INT NOT NULL DEFAULT 0,
  core_aura_mad INT NOT NULL DEFAULT 0,
  core_aura_int INT NOT NULL DEFAULT 0,
  core_aura_str INT NOT NULL DEFAULT 0,
  core_aura_unknown_value11 INT NOT NULL DEFAULT 0,
  core_aura_stat_max INT NOT NULL DEFAULT 0,
  core_aura_unknown_value13 INT NOT NULL DEFAULT 0,
  core_aura_unknown_value14 INT NOT NULL DEFAULT 0,
  core_aura_date_expire BIGINT NOT NULL DEFAULT 0,
  core_aura_expire_extended TINYINT UNSIGNED NOT NULL DEFAULT 0,
  core_aura_show_remain_time TINYINT UNSIGNED NOT NULL DEFAULT 0,
  red_leaf_unknown_value0 INT UNSIGNED NOT NULL DEFAULT 0,
  red_leaf_unknown_value1 INT NOT NULL DEFAULT 0,
  red_leaf_count INT NOT NULL DEFAULT 0,
  red_leaf_unknown_value3 INT NOT NULL DEFAULT 0,
  red_leaf_entries VARBINARY(32) NOT NULL DEFAULT '',
  taming_mob_level INT NOT NULL DEFAULT 0,
  taming_mob_exp INT NOT NULL DEFAULT 0,
  taming_mob_fatigue INT NOT NULL DEFAULT 0,
  soul_mp SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  beauty_album_hair_slot_extend INT NOT NULL DEFAULT 0,
  beauty_album_face_slot_extend INT NOT NULL DEFAULT 0,
  rune_use_date BIGINT NOT NULL DEFAULT 0,
  anti_macro_pass_count INT UNSIGNED NOT NULL DEFAULT 0,
  anti_macro_fail_count INT UNSIGNED NOT NULL DEFAULT 0,
  anti_macro_last_at BIGINT NOT NULL DEFAULT 0,
  voyage_trade_day INT UNSIGNED NOT NULL DEFAULT 0,
  voyage_union_starts TINYINT UNSIGNED NOT NULL DEFAULT 0,
  voyage_settlement_state TINYINT UNSIGNED NOT NULL DEFAULT 0,
  voyage_settlement_destination TINYINT UNSIGNED NOT NULL DEFAULT 0,
  voyage_paid_principal INT UNSIGNED NOT NULL DEFAULT 0,
  voyage_denaro_due INT UNSIGNED NOT NULL DEFAULT 0,
  voyage_meso_due BIGINT NOT NULL DEFAULT 0,
  voyage_character_exp_due BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  CONSTRAINT character_data_ex_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_tours (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  value INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT character_tours_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cool_time_overs (
  character_id INT UNSIGNED NOT NULL,
  cool_time_key INT NOT NULL DEFAULT 0,
  ends_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, cool_time_key),
  CONSTRAINT cool_time_overs_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE exp_consume_items (
  character_id INT UNSIGNED NOT NULL,
  item_id INT NOT NULL DEFAULT 0,
  min_level INT NOT NULL DEFAULT 0,
  max_level INT NOT NULL DEFAULT 0,
  remain_exp BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, item_id),
  CONSTRAINT exp_consume_items_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE potion_pots (
  character_id INT UNSIGNED NOT NULL,
  unknown_value0 INT NOT NULL DEFAULT 0,
  record_key INT NOT NULL DEFAULT 0,
  max_value INT NOT NULL DEFAULT 0,
  hp INT NOT NULL DEFAULT 0,
  mp INT NOT NULL DEFAULT 0,
  unknown_date_20 BIGINT NOT NULL DEFAULT 0,
  date_expire BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT potion_pots_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE monster_battle_mobs (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  mob_id INT UNSIGNED NOT NULL DEFAULT 0,
  level INT UNSIGNED NOT NULL DEFAULT 0,
  exp INT UNSIGNED NOT NULL DEFAULT 0,
  monster_ability1 INT NOT NULL DEFAULT 0,
  monster_ability2 INT NOT NULL DEFAULT 0,
  monster_ability3 INT NOT NULL DEFAULT 0,
  mob_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  main_character_id INT UNSIGNED NOT NULL DEFAULT 0,
  slot_index INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT monster_battle_mobs_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE monster_battle_skills (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  skill_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT monster_battle_skills_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE item_bags (
  character_id INT UNSIGNED NOT NULL,
  inventory_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  bag_index TINYINT UNSIGNED NOT NULL DEFAULT 0,
  bag_item_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, inventory_type, bag_index),
  CONSTRAINT item_bags_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE consume_item_limits (
  character_id INT UNSIGNED NOT NULL,
  item_id INT NOT NULL DEFAULT 0,
  limit_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, item_id),
  CONSTRAINT consume_item_limits_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_item_cool_times (
  character_id INT UNSIGNED NOT NULL,
  cool_time_key BIGINT NOT NULL DEFAULT 0,
  ends_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, cool_time_key),
  CONSTRAINT cash_item_cool_times_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE item_pot_slots (
  character_id INT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL DEFAULT 0,
  life_id INT UNSIGNED NOT NULL DEFAULT 0,
  level TINYINT UNSIGNED NOT NULL DEFAULT 0,
  last_state TINYINT UNSIGNED NOT NULL DEFAULT 0,
  satiety INT NOT NULL DEFAULT 0,
  friendly INT NOT NULL DEFAULT 0,
  remain_able_friendly INT NOT NULL DEFAULT 0,
  remain_friendly_time INT NOT NULL DEFAULT 0,
  maximum_inc_level TINYINT UNSIGNED NOT NULL DEFAULT 0,
  maximum_inc_satiety INT NOT NULL DEFAULT 0,
  last_eat_at BIGINT NOT NULL DEFAULT 0,
  last_sleep_start_at BIGINT NOT NULL DEFAULT 0,
  last_dec_satiety_at BIGINT NOT NULL DEFAULT 0,
  consumed_last_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, slot),
  CONSTRAINT item_pot_slots_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE skill_cooltimes (
  character_id INT UNSIGNED NOT NULL,
  skill_id INT NOT NULL DEFAULT 0,
  remain INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, skill_id),
  CONSTRAINT skill_cooltimes_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE linked_skills (
  owner_character_id INT UNSIGNED NOT NULL,
  target_character_id INT UNSIGNED NOT NULL,
  original_skill_id INT NOT NULL,
  PRIMARY KEY (owner_character_id),
  UNIQUE KEY linked_skills_target (target_character_id, original_skill_id),
  CONSTRAINT linked_skills_owner FOREIGN KEY (owner_character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT linked_skills_target_owner FOREIGN KEY (target_character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE quest_record_strings (
  character_id INT UNSIGNED NOT NULL,
  record_key VARCHAR(255) NOT NULL DEFAULT '',
  value VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT quest_record_strings_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE mini_game_records (
  character_id INT UNSIGNED NOT NULL,
  game_id INT NOT NULL DEFAULT 0,
  win INT NOT NULL DEFAULT 0,
  draw INT NOT NULL DEFAULT 0,
  lose INT NOT NULL DEFAULT 0,
  score INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, game_id),
  CONSTRAINT mini_game_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE couple_records (
  character_id INT UNSIGNED NOT NULL,
  pair_character_id INT UNSIGNED NOT NULL DEFAULT 0,
  pair_character_name VARCHAR(13) NOT NULL DEFAULT '',
  sn BIGINT NOT NULL DEFAULT 0,
  pair_sn BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, sn),
  CONSTRAINT couple_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE friend_records (
  character_id INT UNSIGNED NOT NULL,
  pair_character_id INT UNSIGNED NOT NULL DEFAULT 0,
  pair_character_name VARCHAR(13) NOT NULL DEFAULT '',
  sn BIGINT NOT NULL DEFAULT 0,
  pair_sn BIGINT NOT NULL DEFAULT 0,
  friend_item_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, sn),
  CONSTRAINT friend_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE marriage_records (
  character_id INT UNSIGNED NOT NULL,
  marriage_no INT UNSIGNED NOT NULL DEFAULT 0,
  groom_id INT UNSIGNED NOT NULL DEFAULT 0,
  bride_id INT UNSIGNED NOT NULL DEFAULT 0,
  status SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  groom_item_id INT NOT NULL DEFAULT 0,
  bride_item_id INT NOT NULL DEFAULT 0,
  groom_name VARCHAR(13) NOT NULL DEFAULT '',
  bride_name VARCHAR(13) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, marriage_no),
  CONSTRAINT marriage_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE fame_records (
  character_id INT UNSIGNED NOT NULL,
  target_id INT UNSIGNED NOT NULL DEFAULT 0,
  given_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, target_id),
  CONSTRAINT fame_records_character FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE map_transfers (
  character_id INT UNSIGNED NOT NULL,
  list TINYINT UNSIGNED NOT NULL DEFAULT 0,
  slot TINYINT UNSIGNED NOT NULL DEFAULT 0,
  field_id INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, list, slot),
  CONSTRAINT map_transfers_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE monster_book_cards (
  character_id INT UNSIGNED NOT NULL,
  card_id SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  count TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, card_id),
  CONSTRAINT monster_book_cards_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE monster_book_activated_sets (
  character_id INT UNSIGNED NOT NULL,
  set_id SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, set_id),
  CONSTRAINT monster_book_activated_sets_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE familiars (
  character_id INT UNSIGNED NOT NULL,
  unknown_value0 INT UNSIGNED NOT NULL DEFAULT 0,
  familiar_id INT UNSIGNED NOT NULL DEFAULT 0,
  name VARCHAR(13) NOT NULL DEFAULT '',
  unknown_flag_21 TINYINT UNSIGNED NOT NULL DEFAULT 0,
  max_vitality SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  fatigue INT UNSIGNED NOT NULL DEFAULT 0,
  last_inc_date BIGINT NOT NULL DEFAULT 0,
  unknown_date_36 BIGINT NOT NULL DEFAULT 0,
  date_expire BIGINT NOT NULL DEFAULT 0,
  vitality SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, familiar_id),
  CONSTRAINT familiars_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE new_year_card_records (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  sn INT UNSIGNED NOT NULL DEFAULT 0,
  owner_character_id INT UNSIGNED NOT NULL DEFAULT 0,
  sender_name VARCHAR(13) NOT NULL DEFAULT '',
  sender_discard TINYINT UNSIGNED NOT NULL DEFAULT 0,
  date_sent BIGINT NOT NULL DEFAULT 0,
  target_id INT UNSIGNED NOT NULL DEFAULT 0,
  target_name VARCHAR(13) NOT NULL DEFAULT '',
  target_discard TINYINT UNSIGNED NOT NULL DEFAULT 0,
  target_received TINYINT UNSIGNED NOT NULL DEFAULT 0,
  date_received BIGINT NOT NULL DEFAULT 0,
  content VARCHAR(121) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, seq),
  CONSTRAINT new_year_card_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE journal_avatars (
  character_id INT UNSIGNED NOT NULL,
  journal_key INT NOT NULL DEFAULT 0,
  look VARBINARY(1024) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, journal_key),
  CONSTRAINT journal_avatars_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE sign_account_records (
  character_id INT UNSIGNED NOT NULL,
  record_key INT UNSIGNED NOT NULL DEFAULT 0,
  value INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT sign_account_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE supplemental_quest_completes (
  character_id INT UNSIGNED NOT NULL,
  quest_id SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  completed_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, quest_id),
  CONSTRAINT supplemental_quest_completes_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE npc_shop_buy_limits (
  character_id INT UNSIGNED NOT NULL,
  npc_id INT UNSIGNED NOT NULL DEFAULT 0,
  item_index SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  item_id INT NOT NULL DEFAULT 0,
  count SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  bought_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, npc_id, item_index),
  CONSTRAINT npc_shop_buy_limits_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE steal_memories (
  character_id INT UNSIGNED NOT NULL,
  job_level TINYINT UNSIGNED NOT NULL DEFAULT 0,
  slot TINYINT UNSIGNED NOT NULL DEFAULT 0,
  skill_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, job_level, slot),
  CONSTRAINT steal_memories_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE steal_skills (
  character_id INT UNSIGNED NOT NULL,
  skill_id INT NOT NULL DEFAULT 0,
  stolen_skill_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, skill_id),
  CONSTRAINT steal_skills_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_potential_skills (
  character_id INT UNSIGNED NOT NULL,
  pos TINYINT UNSIGNED NOT NULL DEFAULT 0,
  skill_id INT NOT NULL DEFAULT 0,
  skill_level TINYINT UNSIGNED NOT NULL DEFAULT 0,
  grade TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, pos),
  CONSTRAINT character_potential_skills_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE soul_collections (
  character_id INT UNSIGNED NOT NULL,
  page SMALLINT NOT NULL DEFAULT 0,
  set_soul INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, page),
  CONSTRAINT soul_collections_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE monster_life_invites (
  character_id INT UNSIGNED NOT NULL,
  invite_key VARCHAR(64) NOT NULL DEFAULT '',
  owner_account_id INT UNSIGNED NOT NULL DEFAULT 0,
  owner_name VARCHAR(13) NOT NULL DEFAULT '',
  reward_grades VARBINARY(64) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, invite_key),
  CONSTRAINT monster_life_invites_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE entry_records (
  character_id INT UNSIGNED NOT NULL,
  record_key SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  entry INT NOT NULL DEFAULT 0,
  value INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key, entry),
  CONSTRAINT entry_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE timed_records (
  character_id INT UNSIGNED NOT NULL,
  record_key VARCHAR(48) NOT NULL,
  period_kind TINYINT UNSIGNED NOT NULL DEFAULT 0,
  period INT NOT NULL DEFAULT 0,
  value BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT timed_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cores (
  character_id INT UNSIGNED NOT NULL,
  slot_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  slot SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  core_id INT NOT NULL DEFAULT 0,
  left_count INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, slot_type, slot),
  CONSTRAINT cores_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE farm_monsters (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  monster_id INT UNSIGNED NOT NULL DEFAULT 0,
  potential_expire BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT farm_monsters_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE text_equip_infos (
  character_id INT UNSIGNED NOT NULL,
  info_key INT NOT NULL DEFAULT 0,
  text VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, info_key),
  CONSTRAINT text_equip_infos_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE voyage_licenses (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  destination TINYINT UNSIGNED NOT NULL DEFAULT 0,
  voyage_count INT UNSIGNED NOT NULL DEFAULT 0,
  unknown_value2 INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT voyage_licenses_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE voyage_records (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  item_id INT UNSIGNED NOT NULL DEFAULT 0,
  count INT UNSIGNED NOT NULL DEFAULT 0,
  recorded_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT voyage_records_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE voyage_settlement_items (
  character_id INT UNSIGNED NOT NULL,
  seq SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  item_id INT UNSIGNED NOT NULL DEFAULT 0,
  quantity INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT voyage_settlement_items_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE level_up_present_coins (
  character_id INT UNSIGNED NOT NULL,
  record_key SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  value SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT level_up_present_coins_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE level_up_present_gifts (
  character_id INT UNSIGNED NOT NULL,
  record_key SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  value INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT level_up_present_gifts_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE unknown_short_map_3551 (
  character_id INT UNSIGNED NOT NULL,
  record_key SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  value SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, record_key),
  CONSTRAINT unknown_short_map_3551_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE event_name_tags (
  character_id INT UNSIGNED NOT NULL,
  category TINYINT UNSIGNED NOT NULL DEFAULT 0,
  tag_states VARCHAR(10) NOT NULL DEFAULT '',
  active_tag TINYINT NOT NULL DEFAULT -1,
  PRIMARY KEY (character_id, category),
  CONSTRAINT event_name_tags_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE wish_items (
  character_id INT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL DEFAULT 0,
  commodity_sn INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, slot),
  CONSTRAINT wish_items_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE black_list (
  character_id INT UNSIGNED NOT NULL,
  target_ign VARCHAR(13) CHARACTER SET ascii COLLATE ascii_general_ci NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, target_ign),
  CONSTRAINT black_list_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE beauty_album_slots (
  character_id INT UNSIGNED NOT NULL,
  slot INT NOT NULL DEFAULT 0,
  look INT NOT NULL DEFAULT 0,
  mix_base_hair_color TINYINT UNSIGNED NOT NULL DEFAULT 0,
  mix_add_hair_color TINYINT UNSIGNED NOT NULL DEFAULT 0,
  mix_hair_base_prob TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, slot),
  CONSTRAINT beauty_album_slots_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_the_seed (
  character_id INT UNSIGNED NOT NULL,
  phase TINYINT UNSIGNED NOT NULL DEFAULT 0,
  floor TINYINT UNSIGNED NOT NULL DEFAULT 0,
  floors_cleared_top TINYINT UNSIGNED NOT NULL DEFAULT 0,
  remain_ms INT UNSIGNED NOT NULL DEFAULT 0,
  init_ms INT UNSIGNED NOT NULL DEFAULT 0,
  elapsed_ms INT UNSIGNED NOT NULL DEFAULT 0,
  top_elapsed_ms INT UNSIGNED NOT NULL DEFAULT 0,
  points_earned INT UNSIGNED NOT NULL DEFAULT 0,
  exp_earned BIGINT UNSIGNED NOT NULL DEFAULT 0,
  box_item_id INT NOT NULL DEFAULT 0,
  end_reason TINYINT UNSIGNED NOT NULL DEFAULT 0,
  set_best TINYINT UNSIGNED NOT NULL DEFAULT 0,
  pills VARBINARY(5) NOT NULL DEFAULT '',
  log VARBINARY(400) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id),
  CONSTRAINT character_the_seed_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE func_key_mapped (
  character_id INT UNSIGNED NOT NULL,
  layout TINYINT UNSIGNED NOT NULL DEFAULT 0,
  key_index TINYINT UNSIGNED NOT NULL DEFAULT 0,
  type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, layout, key_index),
  CONSTRAINT func_key_mapped_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE quickslot_key_mapped (
  character_id INT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL DEFAULT 0,
  key_code INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, slot),
  CONSTRAINT quickslot_key_mapped_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE macro_sys_data (
  character_id INT UNSIGNED NOT NULL,
  seq TINYINT UNSIGNED NOT NULL DEFAULT 0,
  name VARCHAR(12) NOT NULL DEFAULT '',
  mute TINYINT UNSIGNED NOT NULL DEFAULT 0,
  skill1 INT NOT NULL DEFAULT 0,
  skill2 INT NOT NULL DEFAULT 0,
  skill3 INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, seq),
  CONSTRAINT macro_sys_data_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE pet_consume_items (
  character_id INT UNSIGNED NOT NULL,
  consume_type TINYINT UNSIGNED NOT NULL DEFAULT 0,
  item_id INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, consume_type),
  CONSTRAINT pet_consume_items_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE parties (
  world_id TINYINT UNSIGNED NOT NULL,
  id INT UNSIGNED NOT NULL,
  leader_id INT UNSIGNED NOT NULL DEFAULT 0,
  appliable TINYINT UNSIGNED NOT NULL DEFAULT 0,
  name VARBINARY(64) NOT NULL DEFAULT '',
  PRIMARY KEY (world_id, id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE party_members (
  character_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  party_id INT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  UNIQUE KEY party_members_slot (world_id, party_id, slot),
  CONSTRAINT party_members_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT party_members_party FOREIGN KEY (world_id, party_id) REFERENCES parties (world_id, id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE guilds (
  world_id TINYINT UNSIGNED NOT NULL,
  id INT UNSIGNED NOT NULL,
  name VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_1 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_2 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_3 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_4 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_5 VARBINARY(32) NOT NULL DEFAULT '',
  max_member_num INT UNSIGNED NOT NULL DEFAULT 0,
  mark_bg SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  mark_bg_color TINYINT UNSIGNED NOT NULL DEFAULT 0,
  mark SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  mark_color TINYINT UNSIGNED NOT NULL DEFAULT 0,
  notice VARBINARY(256) NOT NULL DEFAULT '',
  point INT NOT NULL DEFAULT 0,
  point_inc_time BIGINT NOT NULL DEFAULT 0,
  season_point INT NOT NULL DEFAULT 0,
  alliance_id INT UNSIGNED NOT NULL DEFAULT 0,
  alliance_seq INT UNSIGNED NOT NULL DEFAULT 0,
  level TINYINT UNSIGNED NOT NULL DEFAULT 0,
  ggp INT NOT NULL DEFAULT 0,
  battle_sp INT NOT NULL DEFAULT 0,
  join_setting_set TINYINT UNSIGNED NOT NULL DEFAULT 0,
  join_setting TINYINT UNSIGNED NOT NULL DEFAULT 0,
  join_req_level INT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id, id),
  UNIQUE KEY guilds_name (world_id, name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE guild_members (
  character_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  guild_id INT UNSIGNED NOT NULL,
  grade TINYINT UNSIGNED NOT NULL DEFAULT 0,
  alliance_grade INT NOT NULL DEFAULT 0,
  commitment INT NOT NULL DEFAULT 0,
  day_commitment INT NOT NULL DEFAULT 0,
  igp INT NOT NULL DEFAULT 0,
  commitment_inc_time BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  KEY guild_members_guild (world_id, guild_id),
  CONSTRAINT guild_members_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT guild_members_guild FOREIGN KEY (world_id, guild_id) REFERENCES guilds (world_id, id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE guild_join_requests (
  character_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  guild_id INT UNSIGNED NOT NULL,
  requested_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  KEY guild_join_requests_guild (world_id, guild_id),
  CONSTRAINT guild_join_requests_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT guild_join_requests_guild FOREIGN KEY (world_id, guild_id) REFERENCES guilds (world_id, id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE guild_skills (
  world_id TINYINT UNSIGNED NOT NULL,
  guild_id INT UNSIGNED NOT NULL,
  skill_id INT NOT NULL,
  level SMALLINT UNSIGNED NOT NULL DEFAULT 0,
  date_expire BIGINT NOT NULL DEFAULT 0,
  buyer_name VARBINARY(13) NOT NULL DEFAULT '',
  extender_name VARBINARY(13) NOT NULL DEFAULT '',
  PRIMARY KEY (world_id, guild_id, skill_id),
  CONSTRAINT guild_skills_guild FOREIGN KEY (world_id, guild_id) REFERENCES guilds (world_id, id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE guild_bbs_records (
  world_id TINYINT UNSIGNED NOT NULL,
  record_id INT UNSIGNED NOT NULL,
  guild_id INT UNSIGNED NOT NULL,
  poster_id INT UNSIGNED NOT NULL DEFAULT 0,
  title VARBINARY(64) NOT NULL DEFAULT '',
  body VARBINARY(1024) NOT NULL DEFAULT '',
  emoticon INT UNSIGNED NOT NULL DEFAULT 0,
  is_notice TINYINT UNSIGNED NOT NULL DEFAULT 0,
  posted_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id, record_id),
  KEY guild_bbs_records_guild (world_id, guild_id),
  CONSTRAINT guild_bbs_records_guild FOREIGN KEY (world_id, guild_id) REFERENCES guilds (world_id, id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE guild_bbs_replies (
  world_id TINYINT UNSIGNED NOT NULL,
  reply_id INT UNSIGNED NOT NULL,
  record_id INT UNSIGNED NOT NULL,
  poster_id INT UNSIGNED NOT NULL DEFAULT 0,
  text VARBINARY(64) NOT NULL DEFAULT '',
  posted_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id, reply_id),
  KEY guild_bbs_replies_record (world_id, record_id),
  CONSTRAINT guild_bbs_replies_record FOREIGN KEY (world_id, record_id) REFERENCES guild_bbs_records (world_id, record_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE pending_money (
  character_id INT UNSIGNED NOT NULL,
  request_id BIGINT UNSIGNED NOT NULL,
  source TINYINT UNSIGNED NOT NULL DEFAULT 0,
  money BIGINT NOT NULL DEFAULT 0,
  created_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, request_id),
  CONSTRAINT pending_money_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE alliances (
  world_id TINYINT UNSIGNED NOT NULL,
  id INT UNSIGNED NOT NULL,
  name VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_1 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_2 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_3 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_4 VARBINARY(32) NOT NULL DEFAULT '',
  grade_name_5 VARBINARY(32) NOT NULL DEFAULT '',
  max_member_num INT UNSIGNED NOT NULL DEFAULT 0,
  notice VARBINARY(256) NOT NULL DEFAULT '',
  PRIMARY KEY (world_id, id),
  UNIQUE KEY alliances_name (world_id, name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_locker_items (
  cash_item_sn BIGINT NOT NULL,
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  character_id INT UNSIGNED NOT NULL DEFAULT 0,
  item_id INT NOT NULL,
  commodity_sn INT NOT NULL DEFAULT 0,
  buy_character_name VARCHAR(13) NOT NULL DEFAULT '',
  payback_rate INT NOT NULL DEFAULT 0,
  discount_rate INT NOT NULL DEFAULT 0,
  order_no INT NOT NULL DEFAULT 0,
  product_no INT NOT NULL DEFAULT 0,
  refundable TINYINT UNSIGNED NOT NULL DEFAULT 0,
  source_flag TINYINT UNSIGNED NOT NULL DEFAULT 0,
  purchase_sn BIGINT NOT NULL DEFAULT 0,
  item_slot VARBINARY(512) NOT NULL,
  PRIMARY KEY (cash_item_sn),
  KEY cash_locker_items_account (account_id, world_id),
  CONSTRAINT cash_locker_items_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_purchases (
  purchase_sn BIGINT NOT NULL,
  account_id INT UNSIGNED NOT NULL,
  character_id INT UNSIGNED NOT NULL,
  gift_to_account INT UNSIGNED NOT NULL DEFAULT 0,
  commodity_sn INT NOT NULL,
  currency TINYINT UNSIGNED NOT NULL,
  price INT NOT NULL,
  balance_after INT NOT NULL,
  created_at BIGINT NOT NULL,
  PRIMARY KEY (purchase_sn),
  KEY cash_purchases_account (account_id, created_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_charges (
  charge_id BIGINT NOT NULL AUTO_INCREMENT,
  account_id INT UNSIGNED NOT NULL,
  currency TINYINT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL DEFAULT 0,
  amount INT NOT NULL,
  source VARCHAR(32) NOT NULL DEFAULT '',
  request_id BIGINT NOT NULL,
  created_at BIGINT NOT NULL,
  applied_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (charge_id),
  UNIQUE KEY cash_charges_request (source, request_id),
  KEY cash_charges_pending (account_id, applied_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE account_world_points (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  donation_point INT NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, world_id),
  CONSTRAINT account_world_points_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE account_services (
  account_id INT UNSIGNED NOT NULL,
  scope SMALLINT UNSIGNED NOT NULL,
  service VARCHAR(32) NOT NULL,
  expires_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, scope, service),
  CONSTRAINT account_services_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_shop_favorites (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  commodity_sn INT NOT NULL,
  added_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, world_id, commodity_sn),
  CONSTRAINT cash_shop_favorites_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_shop_cart_items (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  slot TINYINT UNSIGNED NOT NULL,
  commodity_sn INT NOT NULL,
  PRIMARY KEY (account_id, world_id, slot),
  CONSTRAINT cash_shop_cart_items_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE cash_shop_likes (
  account_id INT UNSIGNED NOT NULL,
  commodity_sn INT NOT NULL,
  PRIMARY KEY (account_id, commodity_sn),
  KEY cash_shop_likes_commodity (commodity_sn),
  CONSTRAINT cash_shop_likes_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE friends (
  character_id INT UNSIGNED NOT NULL,
  friend_id INT UNSIGNED NOT NULL,
  flag TINYINT UNSIGNED NOT NULL DEFAULT 2,
  requested_at BIGINT NOT NULL DEFAULT 0,
  friend_group VARBINARY(16) NOT NULL DEFAULT '',
  friend_memo VARBINARY(255) NOT NULL DEFAULT '',
  PRIMARY KEY (character_id, friend_id),
  KEY friends_friend (friend_id),
  CONSTRAINT friends_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT friends_friend FOREIGN KEY (friend_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE account_friends (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  friend_account_id INT UNSIGNED NOT NULL,
  friend_id INT UNSIGNED NOT NULL DEFAULT 0,
  flag TINYINT UNSIGNED NOT NULL DEFAULT 5,
  friend_group VARBINARY(16) NOT NULL DEFAULT '',
  friend_nick VARBINARY(12) NOT NULL DEFAULT '',
  friend_memo VARBINARY(255) NOT NULL DEFAULT '',
  converted TINYINT UNSIGNED NOT NULL DEFAULT 0,
  requested_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, world_id, friend_account_id),
  KEY account_friends_friend (friend_account_id),
  KEY account_friends_world_friend (world_id, friend_account_id),
  KEY account_friends_shown (friend_id),
  CONSTRAINT account_friends_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE,
  CONSTRAINT account_friends_friend FOREIGN KEY (friend_account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE friend_settings (
  character_id INT UNSIGNED NOT NULL,
  messenger_mode TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  CONSTRAINT friend_settings_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE reward_box_items (
  sn INT UNSIGNED NOT NULL AUTO_INCREMENT,
  character_id INT UNSIGNED NOT NULL,
  type TINYINT UNSIGNED NOT NULL,
  item_id INT NOT NULL DEFAULT 0,
  item_count INT NOT NULL DEFAULT 0,
  maple_point INT NOT NULL DEFAULT 0,
  meso INT NOT NULL DEFAULT 0,
  exp INT NOT NULL DEFAULT 0,
  date_start BIGINT NOT NULL DEFAULT 0,
  date_end BIGINT NOT NULL DEFAULT 0,
  description VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (sn),
  KEY reward_box_items_character (character_id, sn),
  CONSTRAINT reward_box_items_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_star_planet (
  character_id INT UNSIGNED NOT NULL,
  star_point INT NOT NULL DEFAULT 0,
  round_star_point INT NOT NULL DEFAULT 0,
  settled_round INT NOT NULL DEFAULT 0,
  shining_star_expire BIGINT NOT NULL DEFAULT 0,
  shining_star_count INT NOT NULL DEFAULT 0,
  notice_pending TINYINT UNSIGNED NOT NULL DEFAULT 0,
  notice_type INT NOT NULL DEFAULT 0,
  notice_rank INT NOT NULL DEFAULT 0,
  return_field INT NOT NULL DEFAULT 0,
  return_portal TINYINT UNSIGNED NOT NULL DEFAULT 0,
  matching_penalty_until BIGINT NOT NULL DEFAULT 0,
  matching_penalty_seconds INT NOT NULL DEFAULT 0,
  daily_day INT NOT NULL DEFAULT 0,
  daily_star_point INT NOT NULL DEFAULT 0,
  exp_gauge_redeemed_day INT NOT NULL DEFAULT 0,
  screen_message_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  CONSTRAINT character_star_planet_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE character_star_planet_games (
  character_id INT UNSIGNED NOT NULL,
  game_id TINYINT UNSIGNED NOT NULL,
  rank_score INT NOT NULL DEFAULT 0,
  play_count INT NOT NULL DEFAULT 0,
  rank_sum INT NOT NULL DEFAULT 0,
  win_count INT NOT NULL DEFAULT 0,
  lose_count INT NOT NULL DEFAULT 0,
  draw_count INT NOT NULL DEFAULT 0,
  high_score BIGINT NOT NULL DEFAULT 0,
  option_owned SMALLINT UNSIGNED NOT NULL DEFAULT 1,
  option_selected TINYINT UNSIGNED NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, game_id),
  CONSTRAINT character_star_planet_games_game CHECK (game_id < 10),
  CONSTRAINT character_star_planet_games_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE account_star_planet (
  account_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  reward_day INT NOT NULL DEFAULT 0,
  reward_point INT NOT NULL DEFAULT 0,
  PRIMARY KEY (account_id, world_id),
  CONSTRAINT account_star_planet_owner FOREIGN KEY (account_id) REFERENCES accounts (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE star_planet_round (
  world_id TINYINT UNSIGNED NOT NULL,
  round_id INT NOT NULL DEFAULT 1,
  ends_at BIGINT NOT NULL DEFAULT 0,
  PRIMARY KEY (world_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE star_planet_members (
  character_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  star_point INT NOT NULL DEFAULT 0,
  round_star_point INT NOT NULL DEFAULT 0,
  packed_look BINARY(24) NOT NULL DEFAULT 0x000000000000000000000000000000000000000000000000,
  PRIMARY KEY (character_id),
  KEY star_planet_members_board (world_id, star_point),
  CONSTRAINT star_planet_members_character FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE star_planet_game_scores (
  character_id INT UNSIGNED NOT NULL,
  game_id TINYINT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  score INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id, game_id),
  KEY star_planet_game_scores_board (world_id, game_id, score),
  CONSTRAINT star_planet_game_scores_character FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE star_planet_shining_stars (
  character_id INT UNSIGNED NOT NULL,
  world_id TINYINT UNSIGNED NOT NULL,
  round_id INT NOT NULL DEFAULT 0,
  notice_type INT NOT NULL DEFAULT 0,
  notice_rank INT NOT NULL DEFAULT 0,
  PRIMARY KEY (character_id),
  KEY star_planet_shining_stars_world (world_id),
  CONSTRAINT star_planet_shining_stars_character FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;

CREATE TABLE star_friends (
  character_id INT UNSIGNED NOT NULL,
  friend_id INT UNSIGNED NOT NULL,
  flag TINYINT UNSIGNED NOT NULL DEFAULT 1,
  PRIMARY KEY (character_id, friend_id),
  KEY star_friends_friend (friend_id),
  CONSTRAINT star_friends_flag CHECK (flag IN (1, 2)),
  CONSTRAINT star_friends_owner FOREIGN KEY (character_id) REFERENCES characters (id) ON DELETE CASCADE,
  CONSTRAINT star_friends_friend FOREIGN KEY (friend_id) REFERENCES characters (id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_general_ci;
