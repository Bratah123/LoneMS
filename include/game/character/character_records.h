#ifndef LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

#include "db/character_record_tables.h"
#include "net/packet.h"
#include "util/fixed_string.h"

namespace lonems::game::character {

inline constexpr size_t kRecordNameLength = 13;
inline constexpr size_t kRecordTextLength = 255;
// sub_6CA2D0 copies the delivery message into a 121-byte buffer.
inline constexpr size_t kDeliveryMessageLength = 121;
inline constexpr size_t kJournalLookLength = 1024;
inline constexpr size_t kMonsterLifeKeyLength = 64;
inline constexpr size_t kRewardGradeCount = 64;
// RunnerGameRecord::Decode 0x6B5910: 32 bytes after the four u32 values.
inline constexpr size_t kRunnerRecordTailLength = 32;

using RecordName = util::FixedString<kRecordNameLength>;
using RecordText = util::FixedString<kRecordTextLength>;

// m_lTour: ZList<long>; seq keeps the list order in the database.
struct Tour {
  uint16_t seq = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(seq, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mCoolTimeOver: ZMap<long, FILETIME>.
struct CoolTimeOver {
  int32_t key = 0;
  int64_t ends_at = 0;

  LONEMS_COLUMNS(key, ends_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct ExpConsumeItem {
  int32_t item_id = 0;
  int32_t min_level = 0;
  int32_t max_level = 0;
  int64_t remain_exp = 0;

  LONEMS_COLUMNS(item_id, min_level, max_level, remain_exp)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +1986 (GMS only): keyed by the second u32.
struct ExpConsumeRecord {
  int32_t value0 = 0;
  int32_t key = 0;
  int32_t value2 = 0;
  int32_t value3 = 0;
  int32_t value4 = 0;
  int64_t time0 = 0;
  int64_t time1 = 0;

  LONEMS_COLUMNS(value0, key, value2, value3, value4, time0, time1)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct MonsterBattleMobInfo {
  uint16_t seq = 0;
  uint32_t mob_id = 0;
  uint32_t level = 0;
  uint32_t exp = 0;
  int32_t monster_ability1 = 0;
  int32_t monster_ability2 = 0;
  int32_t monster_ability3 = 0;
  uint8_t mob_type = 0;
  uint32_t main_character_id = 0;
  int32_t slot_index = 0;

  LONEMS_COLUMNS(seq, mob_id, level, exp, monster_ability1, monster_ability2,
                 monster_ability3, mob_type, main_character_id, slot_index)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// aMonsterBattleSkillID: ZArray<long>.
struct MonsterBattleSkill {
  uint16_t seq = 0;
  int32_t skill_id = 0;

  LONEMS_COLUMNS(seq, skill_id)
};

// BagData::nBagItemID; the bag's items live in the tab's inventory.
struct ItemBag {
  uint8_t inventory_type = 0;
  uint8_t bag_index = 0;
  int32_t bag_item_id = 0;

  LONEMS_COLUMNS(inventory_type, bag_index, bag_item_id)
};

// mConsumeItemLimit: ZMap<long, FILETIME>.
struct ConsumeItemLimit {
  int32_t item_id = 0;
  int64_t limit_at = 0;

  LONEMS_COLUMNS(item_id, limit_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mCashItemCoolTime: ZMap<unsigned __int64, FILETIME>.
struct CashItemCoolTime {
  int64_t key = 0;
  int64_t ends_at = 0;

  LONEMS_COLUMNS(key, ends_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_ItemPotSlot; slot is the aItemPotSlot index (1-3).
struct ItemPotSlot {
  uint8_t slot = 0;
  uint32_t life_id = 0;
  uint8_t level = 0;
  uint8_t last_state = 0;
  int32_t satiety = 0;
  int32_t friendly = 0;
  int32_t remain_able_friendly = 0;
  int32_t remain_friendly_time = 0;
  uint8_t maximum_inc_level = 0;
  int32_t maximum_inc_satiety = 0;
  int64_t last_eat_at = 0;
  int64_t last_sleep_start_at = 0;
  int64_t last_dec_satiety_at = 0;
  int64_t consumed_last_at = 0;

  LONEMS_COLUMNS(slot, life_id, level, last_state, satiety, friendly,
                 remain_able_friendly, remain_friendly_time, maximum_inc_level,
                 maximum_inc_satiety, last_eat_at, last_sleep_start_at,
                 last_dec_satiety_at, consumed_last_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mSkillCooltime: ZMap<long, long>; the unit of remain is not traced.
struct SkillCooltime {
  int32_t skill_id = 0;
  int32_t remain = 0;

  LONEMS_COLUMNS(skill_id, remain)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mLinkedSkillLevelUp: std::map<long, long>, a u16 level on the wire.
struct LinkedSkillLevelUp {
  int32_t skill_id = 0;
  int16_t level = 0;

  LONEMS_COLUMNS(skill_id, level)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3063 (GMS only): ZMap<ZXString, ZXString>.
struct QuestRecordString {
  RecordText key;
  RecordText value;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct MiniGameRecord {
  int32_t game_id = 0;
  int32_t win = 0;
  int32_t draw = 0;
  int32_t lose = 0;
  int32_t score = 0;

  LONEMS_COLUMNS(game_id, win, draw, lose, score)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_CoupleRecord: one 33-byte DecodeBuffer.
struct CoupleRecord {
  uint32_t pair_character_id = 0;
  RecordName pair_character_name;
  int64_t sn = 0;
  int64_t pair_sn = 0;

  LONEMS_COLUMNS(pair_character_id, pair_character_name, sn, pair_sn)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_FriendRecord: one 37-byte DecodeBuffer.
struct FriendRecord {
  uint32_t pair_character_id = 0;
  RecordName pair_character_name;
  int64_t sn = 0;
  int64_t pair_sn = 0;
  int32_t friend_item_id = 0;

  LONEMS_COLUMNS(pair_character_id, pair_character_name, sn, pair_sn,
                 friend_item_id)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_MarriageRecord: one 48-byte DecodeBuffer.
struct MarriageRecord {
  uint32_t marriage_no = 0;
  uint32_t groom_id = 0;
  uint32_t bride_id = 0;
  uint16_t status = 0;
  int32_t groom_item_id = 0;
  int32_t bride_item_id = 0;
  RecordName groom_name;
  RecordName bride_name;

  LONEMS_COLUMNS(marriage_no, groom_id, bride_id, status, groom_item_id,
                 bride_item_id, groom_name, bride_name)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// adwMapTransfer (list 0), Ex (1), Premium (2) and the GMS fourth list (3).
struct MapTransfer {
  uint8_t list = 0;
  uint8_t slot = 0;
  uint32_t field_id = 0;

  LONEMS_COLUMNS(list, slot, field_id)
};

// GW_MonsterBookCard; the client adds 2380000 to card_id.
struct MonsterBookCard {
  uint16_t card_id = 0;
  uint8_t count = 0;

  LONEMS_COLUMNS(card_id, count)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3007 (GMS only): GW_MonsterBookCard ids.
struct MonsterBookCardId {
  uint16_t card_id = 0;

  LONEMS_COLUMNS(card_id)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3031 (GMS only), 54 bytes (sub_6B9590), keyed by key.
struct MonsterBookRecord {
  uint32_t value0 = 0;
  uint32_t key = 0;
  RecordName name;
  uint8_t value3 = 0;
  uint16_t value4 = 0;
  uint32_t value5 = 0;
  int64_t time0 = 0;
  int64_t time1 = 0;
  int64_t time2 = 0;
  uint16_t value9 = 0;

  LONEMS_COLUMNS(value0, key, name, value3, value4, value5, time0, time1, time2,
                 value9)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +2679 (GMS only, sub_6CA2D0): logged as Delivered/Going.
struct DeliveryRecord {
  uint16_t seq = 0;
  uint32_t delivery_id = 0;
  uint32_t value1 = 0;
  RecordName sender_name;
  uint8_t sender_flag = 0;
  int64_t sent_at = 0;
  uint32_t value5 = 0;
  RecordName receiver_name;
  uint8_t receiver_flag = 0;
  uint8_t delivered = 0;
  int64_t delivered_at = 0;
  util::FixedString<kDeliveryMessageLength> message;

  LONEMS_COLUMNS(seq, delivery_id, value1, sender_name, sender_flag, sent_at,
                 value5, receiver_name, receiver_flag, delivered, delivered_at,
                 message)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mJournalAvatarData: ZMap<long, AvatarLook>; look is an encoded AvatarLook.
struct JournalAvatar {
  int32_t key = 0;
  util::FixedBytes<kJournalLookLength> look;

  LONEMS_COLUMNS(key, look)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mSignAccountRecord: ZMap<unsigned long, int>.
struct SignAccountRecord {
  uint32_t key = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3247 (GMS only): same format as mQuestComplete.
struct QuestCompleteRecord {
  uint16_t quest_id = 0;
  int64_t completed_at = 0;

  LONEMS_COLUMNS(quest_id, completed_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// BuyLimitData; GW_NpcShopBuyLimit groups them by npc_id.
struct BuyLimitData {
  uint32_t npc_id = 0;
  uint16_t item_index = 0;
  int32_t item_id = 0;
  uint16_t count = 0;
  int64_t bought_at = 0;

  LONEMS_COLUMNS(npc_id, item_index, item_id, count, bought_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// aStealMemoryInfo[job_level][slot].
struct StealMemory {
  uint8_t job_level = 0;
  uint8_t slot = 0;
  int32_t skill_id = 0;

  LONEMS_COLUMNS(job_level, slot, skill_id)
};

// mStealSkillInfo: Impeccable Memory skill -> stolen skill.
struct StealSkill {
  int32_t skill_id = 0;
  int32_t stolen_skill_id = 0;

  LONEMS_COLUMNS(skill_id, stolen_skill_id)
};

// GW_CharacterPotentialSkill, keyed by nPos.
struct CharacterPotentialSkill {
  uint8_t pos = 0;
  int32_t skill_id = 0;
  uint8_t skill_level = 0;
  uint8_t grade = 0;

  LONEMS_COLUMNS(pos, skill_id, skill_level, grade)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct SoulCollection {
  int16_t page = 0;
  int32_t set_soul = 0;

  LONEMS_COLUMNS(page, set_soul)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// MONSTERLIFE_INVITEINFO under its string key.
struct MonsterLifeInviteInfo {
  util::FixedString<kMonsterLifeKeyLength> key;
  uint32_t owner_account_id = 0;
  RecordName owner_name;
  util::FixedBytes<kRewardGradeCount> reward_grades;

  LONEMS_COLUMNS(key, owner_account_id, owner_name, reward_grades)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mEntryRecord[key][entry] = value.
struct EntryRecord {
  uint16_t key = 0;
  int32_t entry = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(key, entry, value)
};

// GW_Core in m_aCoreCircuit (slot_type 0) or m_aCoreInven (1).
struct Core {
  uint8_t slot_type = 0;
  uint16_t slot = 0;
  int32_t core_id = 0;
  int32_t left_count = 0;

  LONEMS_COLUMNS(slot_type, slot, core_id, left_count)
};

struct FarmMonster {
  uint16_t seq = 0;
  uint32_t monster_id = 0;
  int64_t potential_expire = 0;

  LONEMS_COLUMNS(seq, monster_id, potential_expire)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mTextEquipInfo: std::map<long, ZXString>.
struct TextEquipInfo {
  int32_t key = 0;
  RecordText text;

  LONEMS_COLUMNS(key, text)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_aVoyageLicense entry (sub_6B5860).
struct VoyageLicense {
  uint16_t seq = 0;
  uint8_t destination = 0;
  uint32_t value1 = 0;
  uint32_t value2 = 0;

  LONEMS_COLUMNS(seq, destination, value1, value2)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_aVoyageRecord entry (sub_6B58E0).
struct VoyageRecord {
  uint16_t seq = 0;
  uint32_t value0 = 0;
  uint32_t count = 0;
  int64_t recorded_at = 0;

  LONEMS_COLUMNS(seq, value0, count, recorded_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3836 (GMS only), first map: u16 -> u16.
struct ShortRecord3836 {
  uint16_t key = 0;
  uint16_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3836 (GMS only), second map: u16 -> u32.
struct IntRecord3836 {
  uint16_t key = 0;
  uint32_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3551 (GMS only): ZMap<long, long>, u16 pairs on the wire.
struct ShortRecord3551 {
  uint16_t key = 0;
  uint16_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

#define LONEMS_RECORD_MEMBER(Type, member, ...) std::vector<Type> member;

// Every list-shaped CharacterData record, one vector per database table.
struct CharacterRecords {
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_MEMBER)
};

#undef LONEMS_RECORD_MEMBER

// GW_WildHunterInfo: nRidingType, nIdx and adwCapturedMob[5].
struct WildHunterInfo {
  uint8_t riding_type = 0;
  uint8_t captured_mob_index = 0;
  uint32_t captured_mob1 = 0;
  uint32_t captured_mob2 = 0;
  uint32_t captured_mob3 = 0;
  uint32_t captured_mob4 = 0;
  uint32_t captured_mob5 = 0;

  LONEMS_COLUMNS(riding_type, captured_mob_index, captured_mob1, captured_mob2,
                 captured_mob3, captured_mob4, captured_mob5)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// MonsterBattle_MobSkillSlot: dwCharacterID and three BMSkillSlot.
struct MonsterBattleMobSkillSlot {
  uint32_t character_id = 0;
  int32_t attack_skill_slot1 = 0;
  int32_t defence_skill_slot1 = 0;
  int32_t attack_skill_slot2 = 0;
  int32_t defence_skill_slot2 = 0;
  int32_t attack_skill_slot3 = 0;
  int32_t defence_skill_slot3 = 0;

  LONEMS_COLUMNS(character_id, attack_skill_slot1, defence_skill_slot1,
                 attack_skill_slot2, defence_skill_slot2, attack_skill_slot3,
                 defence_skill_slot3)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct MonsterBattleLadderUserInfo {
  int32_t world_id = 0;
  uint32_t account_id = 0;
  uint32_t character_id = 0;
  int32_t point = 0;
  int32_t win = 0;
  int32_t defeat = 0;
  int32_t draw = 0;
  int32_t count_battle = 0;
  int32_t count_pvp = 0;
  int64_t bp_update_at = 0;
  int64_t pvp_update_at = 0;
  int64_t register_at = 0;

  LONEMS_COLUMNS(world_id, account_id, character_id, point, win, defeat, draw,
                 count_battle, count_pvp, bp_update_at, pvp_update_at,
                 register_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct DressUpInfo {
  int32_t face = 0;
  int32_t hair = 0;
  int32_t clothe = 0;
  uint8_t skin = 0;
  int32_t mix_base_hair_color = 0;
  int32_t mix_add_hair_color = 0;
  int32_t mix_hair_base_prob = 0;

  LONEMS_COLUMNS(face, hair, clothe, skin, mix_base_hair_color,
                 mix_add_hair_color, mix_hair_base_prob)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3672 (GMS only, sub_6CC5E0).
struct Record3672 {
  int32_t value0 = 0;
  int32_t value1 = 0;
  int64_t time = 0;
  RecordText text;
  int32_t value4 = 0;

  LONEMS_COLUMNS(value0, value1, time, text, value4)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// FarmUserInfo (decoded fields; the rest is client UI state).
struct FarmUserInfo {
  RecordName farm_name;
  int32_t farm_point = 0;
  int32_t farm_level = 0;
  int32_t farm_exp = 0;
  int32_t deco_point = 0;
  int32_t farm_cash = 0;
  uint8_t farm_gender = 0;
  int32_t farm_theme = 0;
  int32_t slot_extend = 0;
  int32_t locker_slot_count = 0;

  LONEMS_COLUMNS(farm_name, farm_point, farm_level, farm_exp, deco_point,
                 farm_cash, farm_gender, farm_theme, slot_extend,
                 locker_slot_count)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct FarmSubInfo {
  int32_t last_world_id = 0;
  int32_t status = 0;

  LONEMS_COLUMNS(last_world_id, status)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct LikePoint {
  int32_t point = 0;
  int64_t inc_at = 0;
  int32_t season = 0;

  LONEMS_COLUMNS(point, inc_at, season)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_pVoyageVessel (Commerci, sub_6B5890); has_vessel is the leading u8.
struct VoyageVessel {
  uint8_t has_vessel = 0;
  uint8_t value0 = 0;
  uint32_t value1 = 0;
  uint32_t value2 = 0;
  uint32_t value3 = 0;
  int64_t time = 0;

  LONEMS_COLUMNS(has_vessel, value0, value1, value2, value3, time)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +555 (GMS only, 0x6B49A0) plus the u8 after it.
struct Info555 {
  int32_t value0 = 0;
  int32_t value1 = 0;
  int32_t value2 = 0;
  int32_t value3 = 0;
  int32_t value4 = 0;
  int32_t value5 = 0;
  int32_t value6 = 0;
  int32_t value7 = 0;
  int32_t value8 = 0;
  int32_t value9 = 0;
  int32_t value10 = 0;
  int32_t value11 = 0;
  int32_t value12 = 0;
  int32_t value13 = 0;
  int32_t value14 = 0;
  int64_t time = 0;
  uint8_t flag = 0;
  uint8_t trailing_value = 0;

  LONEMS_COLUMNS(value0, value1, value2, value3, value4, value5, value6, value7,
                 value8, value9, value10, value11, value12, value13, value14,
                 time, flag, trailing_value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// RunnerGameRecord: four u32 values and 32 bytes not traced in v162.4.
struct RunnerGameRecord {
  uint32_t character_id = 0;
  int32_t last_score = 0;
  int32_t highscore = 0;
  int32_t runner_point = 0;
  util::FixedBytes<kRunnerRecordTailLength> tail;

  LONEMS_COLUMNS(character_id, last_score, highscore, runner_point, tail)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// Every single-valued CharacterData member not in characters, one row each.
struct CharacterDataEx {
  uint8_t friend_max = 0;
  RecordName linked_character;
  RecordName top_cygnus_character;
  RecordName parent_character;
  uint8_t combat_orders = 0;
  uint8_t value_2142 = 0;
  int32_t pet_active_skill_cool_time1 = 0;
  int32_t pet_active_skill_cool_time2 = 0;
  int32_t pet_active_skill_cool_time3 = 0;
  int64_t equip_ext_expire = 0;
  int32_t monster_book_cover_id = 0;
  int32_t value_3003 = 0;
  int32_t honor_level = 0;
  int32_t honor_exp = 0;
  int32_t return_effect_used_item_id = 0;
  int32_t memorial_cube_item_id = 0;
  int32_t memorial_cube_equip_position = 0;
  uint8_t farm_online = 0;
  uint8_t monster_life_invite_reward_grade = 0;
  uint8_t value_3832 = 0;
  uint8_t monster_battle_ladder_user = 0;
  WildHunterInfo wild_hunter_info;
  MonsterBattleMobSkillSlot monster_battle_skill_slot;
  MonsterBattleLadderUserInfo monster_battle_ladder_info;
  DressUpInfo dress_up_info;
  Record3672 record_3672;
  FarmUserInfo farm_user_info;
  FarmSubInfo farm_sub_info;
  LikePoint like_point;
  VoyageVessel voyage_vessel;
  Info555 info_555;
  RunnerGameRecord runner_record;

  auto Columns() {
    return std::tuple_cat(
        std::tie(friend_max, linked_character, top_cygnus_character,
                 parent_character, combat_orders, value_2142,
                 pet_active_skill_cool_time1, pet_active_skill_cool_time2,
                 pet_active_skill_cool_time3, equip_ext_expire,
                 monster_book_cover_id, value_3003, honor_level, honor_exp,
                 return_effect_used_item_id, memorial_cube_item_id,
                 memorial_cube_equip_position, farm_online,
                 monster_life_invite_reward_grade, value_3832,
                 monster_battle_ladder_user),
        wild_hunter_info.Columns(), monster_battle_skill_slot.Columns(),
        monster_battle_ladder_info.Columns(), dress_up_info.Columns(),
        record_3672.Columns(), farm_user_info.Columns(),
        farm_sub_info.Columns(), like_point.Columns(), voyage_vessel.Columns(),
        info_555.Columns(), runner_record.Columns());
  }
  [[nodiscard]] auto Columns() const {
    return std::tuple_cat(
        std::tie(friend_max, linked_character, top_cygnus_character,
                 parent_character, combat_orders, value_2142,
                 pet_active_skill_cool_time1, pet_active_skill_cool_time2,
                 pet_active_skill_cool_time3, equip_ext_expire,
                 monster_book_cover_id, value_3003, honor_level, honor_exp,
                 return_effect_used_item_id, memorial_cube_item_id,
                 memorial_cube_equip_position, farm_online,
                 monster_life_invite_reward_grade, value_3832,
                 monster_battle_ladder_user),
        wild_hunter_info.Columns(), monster_battle_skill_slot.Columns(),
        monster_battle_ladder_info.Columns(), dress_up_info.Columns(),
        record_3672.Columns(), farm_user_info.Columns(),
        farm_sub_info.Columns(), like_point.Columns(), voyage_vessel.Columns(),
        info_555.Columns(), runner_record.Columns());
  }
};

// Sets seq on every list-ordered record to its index before a save.
void RenumberRecords(CharacterRecords& records);

// mQuestComplete dates are YYMMDDHHMM numbers ("20%d", %04d%02d%02d%02d%02d).
[[nodiscard]] uint32_t EncodeQuestDate(int64_t unix_millis);
[[nodiscard]] int64_t DecodeQuestDate(uint32_t date);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_
