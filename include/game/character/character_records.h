#ifndef LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

#include "db/character_record_tables.h"
#include "game/constants/character/timed_record_constants.h"
#include "net/packet.h"
#include "util/fixed_string.h"

namespace lonems::game::character {

inline constexpr size_t kRecordNameLength = 13;
inline constexpr size_t kRecordTextLength = 255;
// CharacterData::DecodeUnk2679Record 0x6CA2D0: New Year card buffer size
inline constexpr size_t kNewYearCardMessageLength = 121;
inline constexpr size_t kJournalLookLength = 1024;
inline constexpr size_t kMonsterLifeKeyLength = 64;
inline constexpr size_t kRewardGradeCount = 64;
// RedLeafFriendshipInfo::Decode 0x6B5910: 4 key/point pairs after 4 u32s
inline constexpr size_t kRedLeafFriendshipEntriesLength = 32;

using RecordName = util::FixedString<kRecordNameLength>;
using RecordText = util::FixedString<kRecordTextLength>;

// m_lTour: ZList<long>, ordered in the database by seq
struct Tour {
  uint16_t seq = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(seq, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mCoolTimeOver: ZMap<long, FILETIME>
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

// CharacterData +1986 (GMS only): Potion Pot, keyed by character id
struct PotionPot {
  int32_t unknown_value0 = 0;
  int32_t character_id = 0;
  int32_t max_value = 0;
  int32_t hp = 0;
  int32_t mp = 0;
  int64_t unknown_date_20 = 0;
  int64_t date_expire = 0;

  LONEMS_COLUMNS(unknown_value0, character_id, max_value, hp, mp,
                 unknown_date_20, date_expire)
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

// aMonsterBattleSkillID: ZArray<long>
struct MonsterBattleSkill {
  uint16_t seq = 0;
  int32_t skill_id = 0;

  LONEMS_COLUMNS(seq, skill_id)
};

// BagData::nBagItemID. The bag's items live in the tab's inventory
struct ItemBag {
  uint8_t inventory_type = 0;
  uint8_t bag_index = 0;
  int32_t bag_item_id = 0;

  LONEMS_COLUMNS(inventory_type, bag_index, bag_item_id)
};

// mConsumeItemLimit: ZMap<long, FILETIME>
struct ConsumeItemLimit {
  int32_t item_id = 0;
  int64_t limit_at = 0;

  LONEMS_COLUMNS(item_id, limit_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mCashItemCoolTime: ZMap<unsigned __int64, FILETIME>
struct CashItemCoolTime {
  int64_t key = 0;
  int64_t ends_at = 0;

  LONEMS_COLUMNS(key, ends_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_ItemPotSlot, where slot is the aItemPotSlot index (1-3)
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

// mSkillCooltime: remain in seconds, minutes for 10001075 (0xCF6E09)
struct SkillCooltime {
  int32_t skill_id = 0;
  int32_t remain = 0;

  LONEMS_COLUMNS(skill_id, remain)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mLinkedSkillLevelUp: std::map<long, long>, a u16 level on the wire
struct LinkedSkillLevelUp {
  int32_t skill_id = 0;
  int16_t level = 0;

  LONEMS_COLUMNS(skill_id, level)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3063 (GMS only): ZMap<ZXString, ZXString>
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

// GW_CoupleRecord: one 33-byte DecodeBuffer
struct CoupleRecord {
  uint32_t pair_character_id = 0;
  RecordName pair_character_name;
  int64_t sn = 0;
  int64_t pair_sn = 0;

  LONEMS_COLUMNS(pair_character_id, pair_character_name, sn, pair_sn)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// GW_FriendRecord: one 37-byte DecodeBuffer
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

// GW_MarriageRecord: one 48-byte DecodeBuffer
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

// adwMapTransfer (0), Ex (1), Premium (2), GMS Hyper Teleport Rock (3)
struct MapTransfer {
  uint8_t list = 0;
  uint8_t slot = 0;
  uint32_t field_id = 0;

  LONEMS_COLUMNS(list, slot, field_id)
};

// The last fame this character gave a target, the client keeps none of it
struct FameRecord {
  uint32_t target_id = 0;
  int64_t given_at = 0;

  LONEMS_COLUMNS(target_id, given_at)
};

// GW_MonsterBookCard. The client adds 2380000 to card_id
struct MonsterBookCard {
  uint16_t card_id = 0;
  uint8_t count = 0;

  LONEMS_COLUMNS(card_id, count)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3007 (GMS only): activated Monster Book set ids (0xB18180)
struct MonsterBookSetActivation {
  uint16_t set_id = 0;

  LONEMS_COLUMNS(set_id)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// dword_1ADCFBC: record +44 of a familiar that never expires, in 2079
inline constexpr int64_t kFamiliarNoExpire = 150842304000000000;

// CharacterData +3031 (GMS only): 54-byte familiars (0x6B9590), by familiar id
struct FamiliarRecord {
  uint32_t unknown_value0 = 0;
  uint32_t familiar_id = 0;
  RecordName name;
  uint8_t unknown_flag_21 = 0;
  uint16_t max_vitality = 0;
  uint32_t fatigue = 0;
  int64_t last_inc_date = 0;
  int64_t unknown_date_36 = 0;
  int64_t date_expire = 0;
  uint16_t vitality = 0;

  LONEMS_COLUMNS(unknown_value0, familiar_id, name, unknown_flag_21,
                 max_vitality, fatigue, last_inc_date, unknown_date_36,
                 date_expire, vitality)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +2679 (GMS only): GW_NewYearCardRecord (0x6CA2D0, LP173)
struct NewYearCardRecord {
  uint16_t seq = 0;
  uint32_t sn = 0;
  uint32_t owner_character_id = 0;
  RecordName sender_name;
  uint8_t sender_discard = 0;
  int64_t date_sent = 0;
  uint32_t target_id = 0;
  RecordName target_name;
  uint8_t target_discard = 0;
  uint8_t target_received = 0;
  int64_t date_received = 0;
  util::FixedString<kNewYearCardMessageLength> content;

  LONEMS_COLUMNS(seq, sn, owner_character_id, sender_name, sender_discard,
                 date_sent, target_id, target_name, target_discard,
                 target_received, date_received, content)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mJournalAvatarData: ZMap<long, AvatarLook>, look holds it encoded
struct JournalAvatar {
  int32_t key = 0;
  util::FixedBytes<kJournalLookLength> look;

  LONEMS_COLUMNS(key, look)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// mSignAccountRecord: ZMap<unsigned long, int>
struct SignAccountRecord {
  uint32_t key = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3247 (GMS only): mQuestComplete format, read after it
struct SupplementalQuestComplete {
  uint16_t quest_id = 0;
  int64_t completed_at = 0;

  LONEMS_COLUMNS(quest_id, completed_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// BuyLimitData. GW_NpcShopBuyLimit groups them by npc_id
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

// aStealMemoryInfo[job_level][slot]
struct StealMemory {
  uint8_t job_level = 0;
  uint8_t slot = 0;
  int32_t skill_id = 0;

  LONEMS_COLUMNS(job_level, slot, skill_id)
};

// mStealSkillInfo: Impeccable Memory skill -> stolen skill
struct StealSkill {
  int32_t skill_id = 0;
  int32_t stolen_skill_id = 0;

  LONEMS_COLUMNS(skill_id, stolen_skill_id)
};

// GW_CharacterPotentialSkill, keyed by nPos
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

// MONSTERLIFE_INVITEINFO under its string key
struct MonsterLifeInviteInfo {
  util::FixedString<kMonsterLifeKeyLength> key;
  uint32_t owner_account_id = 0;
  RecordName owner_name;
  util::FixedBytes<kRewardGradeCount> reward_grades;

  LONEMS_COLUMNS(key, owner_account_id, owner_name, reward_grades)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_mEntryRecord[key][entry] = value
struct EntryRecord {
  uint16_t key = 0;
  int32_t entry = 0;
  int32_t value = 0;

  LONEMS_COLUMNS(key, entry, value)
};

using TimedRecordKey = util::FixedString<constants::kMaxTimedRecordKeyLength>;

struct TimedRecord {
  TimedRecordKey record_key;
  uint8_t period_kind = 0;
  int32_t period = 0;
  int64_t value = 0;

  LONEMS_COLUMNS(record_key, period_kind, period, value)
};

// GW_Core in m_aCoreCircuit (slot_type 0) or m_aCoreInven (1)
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

// m_mTextEquipInfo: std::map<long, ZXString>
struct TextEquipInfo {
  int32_t key = 0;
  RecordText text;

  LONEMS_COLUMNS(key, text)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// m_aVoyageLicense entry (CharacterData::DecodeVoyageLicense 0x6B5860)
struct VoyageLicense {
  uint16_t seq = 0;
  uint8_t destination = 0;
  uint32_t voyage_count = 0;
  uint32_t unknown_value2 = 0;

  LONEMS_COLUMNS(seq, destination, voyage_count, unknown_value2)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData::DecodeVoyageRecord 0x6B58E0: trade goods bought today
struct VoyageRecord {
  uint16_t seq = 0;
  uint32_t item_id = 0;
  uint32_t count = 0;
  int64_t recorded_at = 0;

  LONEMS_COLUMNS(seq, item_id, count, recorded_at)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct VoyageSettlementItem {
  uint16_t seq = 0;
  uint32_t item_id = 0;
  uint32_t quantity = 0;

  LONEMS_COLUMNS(seq, item_id, quantity)
};

// CharacterData +3836 (GMS only): level-up present step -> coin (LP728)
struct LevelUpPresentCoin {
  uint16_t key = 0;
  uint16_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3836 (GMS only): level-up present step -> gift id (LP726)
struct LevelUpPresentGift {
  uint16_t key = 0;
  uint32_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CharacterData +3551 (GMS only): u16 pairs the client never reads
struct UnknownShortMap3551 {
  uint16_t key = 0;
  uint16_t value = 0;

  LONEMS_COLUMNS(key, value)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CWvsContext::OnEventNameTag 0x168BDA0 reads 5 categories
inline constexpr size_t kEventNameTagCategoryCount = 5;
// CUIEventNameTag::SetEventNameTagState 0xEE7E60 needs a 10-digit state
inline constexpr size_t kEventNameTagsPerCategory = 10;
// CUser::DrawNameTags_Nick 0x1426720 draws no tag for a category at -1
inline constexpr int8_t kNoEventNameTag = -1;

// CWvsContext +0x77EC / +0x77F0 per category, LP 283 (not CharacterData)
struct EventNameTag {
  uint8_t category = 0;
  util::FixedString<kEventNameTagsPerCategory> tag_states;
  int8_t active_tag = kNoEventNameTag;

  LONEMS_COLUMNS(category, tag_states, active_tag)
  void Encode(net::OutPacket& packet) const;
};

// CharacterBlackList: one sTargetIGN, CWvsContext+31244 (not CharacterData)
struct BlackListTarget {
  RecordName target_ign;

  LONEMS_COLUMNS(target_ign)
};

// CCashShop LoadWish_Done 0x5D87D0 and SetWish_Done 0x5DA040 read 10 u32
inline constexpr size_t kWishListCount = 10;

// CCashShop::m_nWishList: one commodity SN per slot (not CharacterData)
struct WishItem {
  uint8_t slot = 0;
  int32_t commodity_sn = 0;

  LONEMS_COLUMNS(slot, commodity_sn)
};

// BeautyAlbum SaveResponse 0x590920: a saved look, not CharacterData
struct BeautyAlbumSlot {
  int32_t slot = 0;
  int32_t look = 0;
  uint8_t mix_base_hair_color = 0;
  uint8_t mix_add_hair_color = 0;
  uint8_t mix_hair_base_prob = 0;

  LONEMS_COLUMNS(slot, look, mix_base_hair_color, mix_add_hair_color,
                 mix_hair_base_prob)
};

inline constexpr size_t kTheSeedPillsLength = 5;
inline constexpr size_t kTheSeedLogRowLength = 8;
inline constexpr size_t kTheSeedLogRows = 50;
inline constexpr size_t kTheSeedLogLength =
    kTheSeedLogRows * kTheSeedLogRowLength;

// Server-only. A Tower of Oz run checkpoint or an unshown result, 0 or 1 row
struct TheSeedRecord {
  uint8_t phase = 0;
  uint8_t floor = 0;
  uint8_t floors_cleared_top = 0;
  uint32_t remain_ms = 0;
  uint32_t init_ms = 0;
  uint32_t elapsed_ms = 0;
  uint32_t top_elapsed_ms = 0;
  uint32_t points_earned = 0;
  uint64_t exp_earned = 0;
  int32_t box_item_id = 0;
  uint8_t end_reason = 0;
  uint8_t set_best = 0;
  // The stone indexes the run started with
  util::FixedBytes<kTheSeedPillsLength> pills;
  // Per floor: u16 seconds, u16 kills, u16 deaths, u16 pills, little endian
  util::FixedBytes<kTheSeedLogLength> log;

  LONEMS_COLUMNS(phase, floor, floors_cleared_top, remain_ms, init_ms,
                 elapsed_ms, top_elapsed_ms, points_earned, exp_earned,
                 box_item_id, end_reason, set_best, pills, log)
};

// At most one row. Times are Unix millis, days are StarPlanetDay values
struct StarPlanetRecord {
  int32_t star_point = 0;
  int32_t round_star_point = 0;
  int32_t settled_round = 0;
  int64_t shining_star_expire = 0;
  int32_t shining_star_count = 0;
  uint8_t notice_pending = 0;
  int32_t notice_type = 0;
  int32_t notice_rank = 0;
  int32_t return_field = 0;
  uint8_t return_portal = 0;
  int64_t matching_penalty_until = 0;
  int32_t matching_penalty_seconds = 0;
  int32_t daily_day = 0;
  int32_t daily_star_point = 0;
  int32_t exp_gauge_redeemed_day = 0;
  int64_t screen_message_at = 0;

  friend bool operator==(const StarPlanetRecord&,
                         const StarPlanetRecord&) = default;

  LONEMS_COLUMNS(star_point, round_star_point, settled_round,
                 shining_star_expire, shining_star_count, notice_pending,
                 notice_type, notice_rank, return_field, return_portal,
                 matching_penalty_until, matching_penalty_seconds, daily_day,
                 daily_star_point, exp_gauge_redeemed_day, screen_message_at)
};

// option_owned bit n is option n of UIMiniGame.img custom element info
struct StarPlanetGameRecord {
  uint8_t game_id = 0;
  int32_t rank_score = 0;
  int32_t play_count = 0;
  int32_t rank_sum = 0;
  int32_t win_count = 0;
  int32_t lose_count = 0;
  int32_t draw_count = 0;
  int64_t high_score = 0;
  uint16_t option_owned = 1;
  uint8_t option_selected = 0;

  LONEMS_COLUMNS(game_id, rank_score, play_count, rank_sum, win_count,
                 lose_count, draw_count, high_score, option_owned,
                 option_selected)
};

#define LONEMS_RECORD_MEMBER(Type, member, ...) std::vector<Type> member;

// Every list-shaped CharacterData record, one vector per database table
struct CharacterRecords {
  LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_MEMBER)
};

#undef LONEMS_RECORD_MEMBER

[[nodiscard]] EventNameTag GetEventNameTag(const CharacterRecords& records,
                                           uint8_t category);

// GW_WildHunterInfo: nRidingType, nIdx and adwCapturedMob[5]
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

// MonsterBattle_MobSkillSlot: dwCharacterID and three BMSkillSlot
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

// CharacterData +3672 (GMS only): Effect/BasicEff.img effect and damage skin
struct BasicEffDamageSkin {
  int32_t effect_on = 0;
  int32_t effect_serial = 0;
  int64_t unknown_effect_time = 0;
  RecordText effect_name;
  int32_t damage_skin_id = 0;

  LONEMS_COLUMNS(effect_on, effect_serial, unknown_effect_time, effect_name,
                 damage_skin_id)
  void Encode(net::OutPacket& packet) const;
  // CUserRemote::Init 0x1571810 reads it without the FILETIME
  void EncodeForRemote(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// FarmUserInfo (decoded fields, the rest is client UI state)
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

// CharacterData::DecodeVoyageVessel 0x6B5890: Commerci, leading has_vessel
struct VoyageVessel {
  uint8_t has_vessel = 0;
  uint8_t rank = 0;
  uint32_t level = 0;
  uint32_t exp = 0;
  uint32_t energy = 0;
  int64_t unknown_time = 0;

  LONEMS_COLUMNS(has_vessel, rank, level, exp, energy, unknown_time)
  void Encode(net::OutPacket& packet) const;
  // The LP 347 vessel body, which has no presence byte
  void EncodeBody(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

enum class VoyageSettlementState : uint8_t {
  kNone = 0,
  // Departed: paid_principal is refunded if the voyage never completes
  kUnderway = 1,
  kPayable = 2,
};

struct VoyageSettlement {
  uint8_t state = 0;
  uint8_t destination = 0;
  uint32_t paid_principal = 0;
  uint32_t denaro_due = 0;
  int64_t meso_due = 0;
  int64_t character_exp_due = 0;

  [[nodiscard]] VoyageSettlementState settlement_state() const {
    return static_cast<VoyageSettlementState>(state);
  }
  LONEMS_COLUMNS(state, destination, paid_principal, denaro_due, meso_due,
                 character_exp_due)
};

// CharacterData +555 (GMS only): Core Aura (0x6B49A0, CUICoreAura) + a u8
struct CoreAura {
  int32_t unknown_value0 = 0;
  int32_t unknown_value1 = 0;
  int32_t unknown_value2 = 0;
  int32_t level = 0;
  int32_t unknown_value4 = 0;
  int32_t pad = 0;
  int32_t dex = 0;
  int32_t luk = 0;
  int32_t mad = 0;
  int32_t int_ = 0;
  int32_t str = 0;
  int32_t unknown_value11 = 0;
  int32_t stat_max = 0;
  int32_t unknown_value13 = 0;
  int32_t unknown_value14 = 0;
  int64_t date_expire = 0;
  uint8_t expire_extended = 0;
  uint8_t show_remain_time = 0;

  LONEMS_COLUMNS(unknown_value0, unknown_value1, unknown_value2, level,
                 unknown_value4, pad, dex, luk, mad, int_, str, unknown_value11,
                 stat_max, unknown_value13, unknown_value14, date_expire,
                 expire_extended, show_remain_time)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// CWvsContext::OnSetTamingMobInfo 0x16D54E0 and CUserRemote::Init +0xB56C
struct TamingMobInfo {
  int32_t level = 0;
  int32_t exp = 0;
  int32_t fatigue = 0;

  LONEMS_COLUMNS(level, exp, fatigue)
};

// CharacterData +3295: Red Leaf friendship, 4 x (u32 mob id, u32 points)
struct RedLeafFriendshipInfo {
  uint32_t unknown_value0 = 0;
  int32_t unknown_value1 = 0;
  int32_t count = 0;
  int32_t unknown_value3 = 0;
  util::FixedBytes<kRedLeafFriendshipEntriesLength> entries;

  LONEMS_COLUMNS(unknown_value0, unknown_value1, count, unknown_value3, entries)
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// Every single-valued CharacterData member not in characters, one row each
struct CharacterDataEx {
  uint8_t friend_max = 0;
  RecordName parent_character;
  int32_t pet_active_skill_cool_time1 = 0;
  int32_t pet_active_skill_cool_time2 = 0;
  int32_t pet_active_skill_cool_time3 = 0;
  int64_t equip_ext_expire = 0;
  int32_t monster_book_cover_id = 0;
  int32_t monster_book_selected_set_id = 0;
  int32_t honor_level = 0;
  int32_t honor_exp = 0;
  // Every Honor EXP ever gained, which the Honor Level follows
  int32_t honor_exp_earned = 0;
  int32_t return_effect_used_item_id = 0;
  int32_t memorial_cube_item_id = 0;
  int32_t memorial_cube_equip_position = 0;
  uint8_t farm_online = 0;
  uint8_t monster_life_invite_reward_grade = 0;
  uint8_t unknown_3832 = 0;
  uint8_t monster_battle_ladder_user = 0;
  WildHunterInfo wild_hunter_info;
  MonsterBattleMobSkillSlot monster_battle_skill_slot;
  MonsterBattleLadderUserInfo monster_battle_ladder_info;
  DressUpInfo dress_up_info;
  BasicEffDamageSkin basic_eff_damage_skin;
  FarmUserInfo farm_user_info;
  FarmSubInfo farm_sub_info;
  LikePoint like_point;
  VoyageVessel voyage_vessel;
  CoreAura core_aura;
  RedLeafFriendshipInfo red_leaf_friendship;
  TamingMobInfo taming_mob_info;
  // The Soul Gauge, sent as CTS SoulMP n while a Soul Weapon is worn
  uint16_t soul_mp = 0;
  // Beauty Album slots unlocked by coupons, above the base count
  int32_t beauty_album_hair_slot_extend = 0;
  int32_t beauty_album_face_slot_extend = 0;
  // KMST QR_Rune_Use_Date: Unix ms of the last liberated rune, 0 for never
  int64_t rune_use_date = 0;
  // Lie Detector history: fails count timeouts and evasions too
  uint32_t anti_macro_pass_count = 0;
  uint32_t anti_macro_fail_count = 0;
  // Unix ms of the last test's end, 0 for never
  int64_t anti_macro_last_at = 0;
  // YYYYMMDD of the Commerci trade day the daily counters belong to
  uint32_t voyage_trade_day = 0;
  uint8_t voyage_union_starts = 0;
  VoyageSettlement voyage_settlement;

  // A template, so only a file that calls it builds the tuple type
  template <int = 0>
  auto Columns() {
    return std::tuple_cat(
        std::tie(friend_max, parent_character, pet_active_skill_cool_time1,
                 pet_active_skill_cool_time2, pet_active_skill_cool_time3,
                 equip_ext_expire, monster_book_cover_id,
                 monster_book_selected_set_id, honor_level, honor_exp,
                 honor_exp_earned, return_effect_used_item_id,
                 memorial_cube_item_id, memorial_cube_equip_position,
                 farm_online, monster_life_invite_reward_grade, unknown_3832,
                 monster_battle_ladder_user),
        wild_hunter_info.Columns(), monster_battle_skill_slot.Columns(),
        monster_battle_ladder_info.Columns(), dress_up_info.Columns(),
        basic_eff_damage_skin.Columns(), farm_user_info.Columns(),
        farm_sub_info.Columns(), like_point.Columns(), voyage_vessel.Columns(),
        core_aura.Columns(), red_leaf_friendship.Columns(),
        taming_mob_info.Columns(),
        std::tie(soul_mp, beauty_album_hair_slot_extend,
                 beauty_album_face_slot_extend, rune_use_date,
                 anti_macro_pass_count, anti_macro_fail_count,
                 anti_macro_last_at, voyage_trade_day, voyage_union_starts),
        voyage_settlement.Columns());
  }
  template <int = 0>
  [[nodiscard]] auto Columns() const {
    return std::tuple_cat(
        std::tie(friend_max, parent_character, pet_active_skill_cool_time1,
                 pet_active_skill_cool_time2, pet_active_skill_cool_time3,
                 equip_ext_expire, monster_book_cover_id,
                 monster_book_selected_set_id, honor_level, honor_exp,
                 honor_exp_earned, return_effect_used_item_id,
                 memorial_cube_item_id, memorial_cube_equip_position,
                 farm_online, monster_life_invite_reward_grade, unknown_3832,
                 monster_battle_ladder_user),
        wild_hunter_info.Columns(), monster_battle_skill_slot.Columns(),
        monster_battle_ladder_info.Columns(), dress_up_info.Columns(),
        basic_eff_damage_skin.Columns(), farm_user_info.Columns(),
        farm_sub_info.Columns(), like_point.Columns(), voyage_vessel.Columns(),
        core_aura.Columns(), red_leaf_friendship.Columns(),
        taming_mob_info.Columns(),
        std::tie(soul_mp, beauty_album_hair_slot_extend,
                 beauty_album_face_slot_extend, rune_use_date,
                 anti_macro_pass_count, anti_macro_fail_count,
                 anti_macro_last_at, voyage_trade_day, voyage_union_starts),
        voyage_settlement.Columns());
  }
};

template <typename Record>
void Renumber(std::vector<Record>& records) {
  for (size_t i = 0; i < records.size(); ++i) {
    records[i].seq = static_cast<uint16_t>(i);
  }
}

// Sets seq on every list-ordered record to its index before a save
void RenumberRecords(CharacterRecords& records);

// mQuestComplete dates are YYMMDDHHMM numbers ("20%d", %04d%02d%02d%02d%02d)
[[nodiscard]] uint32_t EncodeQuestDate(int64_t unix_millis);
[[nodiscard]] int64_t DecodeQuestDate(uint32_t date);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_RECORDS_H_
