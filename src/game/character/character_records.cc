#include "game/character/character_records.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <new>
#include <span>
#include <string_view>
#include <vector>

#include "game/character/avatar_look.h"
#include "net/packet.h"
#include "util/fixed_string.h"
#include "util/time.h"

namespace lonems::game::character {

namespace {

constexpr size_t kMillisChunkBits = 8;
constexpr size_t kMillisChunkSize = size_t{1} << kMillisChunkBits;
constexpr size_t kMillisMaxChunks = 16384;
constexpr uint32_t kMillisNoFree = 0xFFFFFFFFU;

struct MillisCell {
  std::atomic<uint32_t> refs{0};
  uint32_t next_free = kMillisNoFree;
  int64_t value = 0;
};

struct MillisPool {
  std::mutex mutex;
  std::array<std::atomic<MillisCell*>, kMillisMaxChunks> chunks{};
  uint32_t allocated = 0;
  uint32_t free_head = kMillisNoFree;

  [[nodiscard]] MillisCell& CellAt(uint32_t index) noexcept {
    MillisCell* chunk = chunks[index >> kMillisChunkBits].load(
        std::memory_order_acquire);
    return chunk[index & (kMillisChunkSize - 1U)];
  }
};

MillisPool& GetMillisPool() noexcept {
  // NOLINTNEXTLINE(cppcoreguidelines-owning-memory,bugprone-unhandled-exception-at-new)
  static auto* const pool = new MillisPool();
  return *pool;
}

}  // namespace

uint32_t CompactUnixMillis::AllocPool(const int64_t ms) {
  MillisPool& pool = GetMillisPool();
  const std::scoped_lock lock(pool.mutex);
  uint32_t index = kMillisNoFree;
  if (pool.free_head != kMillisNoFree) {
    index = pool.free_head;
    MillisCell& cell = pool.CellAt(index);
    pool.free_head = cell.next_free;
    cell.value = ms;
    cell.refs.store(1, std::memory_order_release);
    return index;
  }
  index = pool.allocated;
  const uint32_t chunk_id = index >> kMillisChunkBits;
  if (chunk_id >= kMillisMaxChunks) [[unlikely]] {
    throw std::bad_alloc();
  }
  const uint32_t offset = index & (kMillisChunkSize - 1U);
  if (offset == 0) {
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    auto* chunk = new MillisCell[kMillisChunkSize];
    chunk[0].value = ms;
    chunk[0].refs.store(1, std::memory_order_relaxed);
    pool.chunks[chunk_id].store(chunk, std::memory_order_release);
    pool.allocated = index + 1U;
    return index;
  }
  MillisCell& cell = pool.CellAt(index);
  cell.value = ms;
  cell.refs.store(1, std::memory_order_release);
  pool.allocated = index + 1U;
  return index;
}

void CompactUnixMillis::RetainPool(const uint32_t index) noexcept {
  GetMillisPool().CellAt(index).refs.fetch_add(1, std::memory_order_relaxed);
}

void CompactUnixMillis::ReleasePool(const uint32_t index) noexcept {
  MillisPool& pool = GetMillisPool();
  MillisCell& cell = pool.CellAt(index);
  if (cell.refs.fetch_sub(1, std::memory_order_acq_rel) != 1) {
    return;
  }
  const std::scoped_lock lock(pool.mutex);
  cell.next_free = pool.free_head;
  pool.free_head = index;
}

int64_t CompactUnixMillis::ReadPool(const uint32_t index) noexcept {
  return GetMillisPool().CellAt(index).value;
}

namespace {

constexpr int32_t kQuestDateBaseYear = 2000;
constexpr uint32_t kQuestDateYearScale = 100000000;
constexpr uint32_t kQuestDateMonthScale = 1000000;
constexpr uint32_t kQuestDateDayScale = 10000;
constexpr uint32_t kQuestDateHourScale = 100;

void EncodeTime(net::OutPacket& packet, const int64_t unix_millis) {
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(unix_millis)));
}

int64_t DecodeTime(net::InPacket& packet) {
  return util::FromFileTime(static_cast<int64_t>(packet.Decode8()));
}

template <size_t N>
void EncodeName(net::OutPacket& packet, const util::FixedString<N>& name) {
  packet.EncodeFixedStr(name.view(), N);
}

template <size_t N>
void DecodeName(net::InPacket& packet, util::FixedString<N>& name) {
  name.assign(packet.DecodeFixedStr(N));
}

template <size_t N>
void DecodeText(net::InPacket& packet, util::FixedString<N>& text) {
  text.assign(packet.DecodeStr());
}

template <size_t N>
void DecodeCompactText(net::InPacket& packet, CompactString<N>& text,
                       const size_t max_len) {
  const std::string_view decoded = packet.DecodeStr();
  text.assign(decoded.substr(0, std::min(decoded.size(), max_len)));
}

}  // namespace

namespace {

template <typename Record>
void Renumber(CompactVec<Record>& records) {
  if (records.empty()) {
    return;
  }
  Record* data = records.data();
  const size_t n = records.size();
  for (size_t i = 0; i < n; ++i) {
    data[i].seq = static_cast<uint16_t>(i);
  }
}

}  // namespace

void RenumberRecords(CharacterRecords& records) {
  Renumber(records.tours);
  Renumber(records.monster_battle_mobs);
  Renumber(records.monster_battle_skills);
  Renumber(records.new_year_card_records);
  Renumber(records.farm_monsters);
  Renumber(records.voyage_licenses);
  Renumber(records.voyage_records);
}

uint32_t EncodeQuestDate(const int64_t unix_millis) {
  if (unix_millis == 0) {
    return 0;
  }
  const std::chrono::sys_time<std::chrono::milliseconds> time{
      std::chrono::milliseconds(unix_millis)};
  const auto day = std::chrono::floor<std::chrono::days>(time);
  const std::chrono::year_month_day date(day);
  const std::chrono::hh_mm_ss clock(
      std::chrono::floor<std::chrono::minutes>(time - day));
  const auto year = static_cast<uint32_t>(static_cast<int32_t>(date.year()) -
                                          kQuestDateBaseYear);
  return (year * kQuestDateYearScale) +
         (static_cast<uint32_t>(date.month()) * kQuestDateMonthScale) +
         (static_cast<uint32_t>(date.day()) * kQuestDateDayScale) +
         (static_cast<uint32_t>(clock.hours().count()) * kQuestDateHourScale) +
         static_cast<uint32_t>(clock.minutes().count());
}

int64_t DecodeQuestDate(const uint32_t date) {
  if (date == 0) {
    return 0;
  }
  const auto year =
      static_cast<int32_t>(date / kQuestDateYearScale) + kQuestDateBaseYear;
  const uint32_t month = (date / kQuestDateMonthScale) % kQuestDateHourScale;
  const uint32_t day = (date / kQuestDateDayScale) % kQuestDateHourScale;
  const uint32_t hour = (date / kQuestDateHourScale) % kQuestDateHourScale;
  const uint32_t minute = date % kQuestDateHourScale;
  const std::chrono::sys_days days = std::chrono::year(year) /
                                     std::chrono::month(month) /
                                     std::chrono::day(day);
  const auto time =
      days + std::chrono::hours(hour) + std::chrono::minutes(minute);
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             time.time_since_epoch())
      .count();
}

void Tour::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(value));
}

void Tour::Decode(net::InPacket& packet) {
  value = static_cast<int32_t>(packet.Decode4());
}

void CoolTimeOver::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(key));
  EncodeTime(packet, ends_at);
}

void CoolTimeOver::Decode(net::InPacket& packet) {
  key = static_cast<int32_t>(packet.Decode4());
  ends_at = DecodeTime(packet);
}

void ExpConsumeItem::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(min_level));
  packet.Encode4(static_cast<uint32_t>(max_level));
  packet.Encode8(static_cast<uint64_t>(remain_exp));
}

void ExpConsumeItem::Decode(net::InPacket& packet) {
  item_id = static_cast<int32_t>(packet.Decode4());
  min_level = static_cast<int32_t>(packet.Decode4());
  max_level = static_cast<int32_t>(packet.Decode4());
  remain_exp = static_cast<int64_t>(packet.Decode8());
}

void PotionPot::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(unknown_value0));
  packet.Encode4(static_cast<uint32_t>(character_id));
  packet.Encode4(static_cast<uint32_t>(max_value));
  packet.Encode4(static_cast<uint32_t>(hp));
  packet.Encode4(static_cast<uint32_t>(mp));
  EncodeTime(packet, unknown_date_20);
  EncodeTime(packet, date_expire);
}

void PotionPot::Decode(net::InPacket& packet) {
  unknown_value0 = static_cast<int32_t>(packet.Decode4());
  character_id = static_cast<int32_t>(packet.Decode4());
  max_value = static_cast<int32_t>(packet.Decode4());
  hp = static_cast<int32_t>(packet.Decode4());
  mp = static_cast<int32_t>(packet.Decode4());
  unknown_date_20 = DecodeTime(packet);
  date_expire = DecodeTime(packet);
}

void MonsterBattleMobInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(mob_id);
  packet.Encode4(level);
  packet.Encode4(exp);
  packet.Encode4(static_cast<uint32_t>(monster_ability1));
  packet.Encode4(static_cast<uint32_t>(monster_ability2));
  packet.Encode4(static_cast<uint32_t>(monster_ability3));
  packet.Encode1(mob_type);
  packet.Encode4(main_character_id);
  packet.Encode4(static_cast<uint32_t>(slot_index));
}

void MonsterBattleMobInfo::Decode(net::InPacket& packet) {
  mob_id = packet.Decode4();
  level = packet.Decode4();
  exp = packet.Decode4();
  monster_ability1 = static_cast<int32_t>(packet.Decode4());
  monster_ability2 = static_cast<int32_t>(packet.Decode4());
  monster_ability3 = static_cast<int32_t>(packet.Decode4());
  mob_type = packet.Decode1();
  main_character_id = packet.Decode4();
  slot_index = static_cast<int32_t>(packet.Decode4());
}

void ConsumeItemLimit::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(item_id));
  EncodeTime(packet, limit_at);
}

void ConsumeItemLimit::Decode(net::InPacket& packet) {
  item_id = static_cast<int32_t>(packet.Decode4());
  limit_at = DecodeTime(packet);
}

void CashItemCoolTime::Encode(net::OutPacket& packet) const {
  packet.Encode8(static_cast<uint64_t>(key));
  EncodeTime(packet, ends_at);
}

void CashItemCoolTime::Decode(net::InPacket& packet) {
  key = static_cast<int64_t>(packet.Decode8());
  ends_at = DecodeTime(packet);
}

void ItemPotSlot::Encode(net::OutPacket& packet) const {
  packet.Encode4(life_id);
  packet.Encode1(level);
  packet.Encode1(last_state);
  packet.Encode4(static_cast<uint32_t>(satiety));
  packet.Encode4(static_cast<uint32_t>(friendly));
  packet.Encode4(static_cast<uint32_t>(remain_able_friendly));
  packet.Encode4(static_cast<uint32_t>(remain_friendly_time));
  packet.Encode1(maximum_inc_level);
  packet.Encode4(static_cast<uint32_t>(maximum_inc_satiety));
  EncodeTime(packet, last_eat_at);
  EncodeTime(packet, last_sleep_start_at);
  EncodeTime(packet, last_dec_satiety_at);
  EncodeTime(packet, consumed_last_at);
}

void ItemPotSlot::Decode(net::InPacket& packet) {
  life_id = packet.Decode4();
  level = packet.Decode1();
  last_state = packet.Decode1();
  satiety = static_cast<int32_t>(packet.Decode4());
  friendly = static_cast<int32_t>(packet.Decode4());
  remain_able_friendly = static_cast<int32_t>(packet.Decode4());
  remain_friendly_time = static_cast<int32_t>(packet.Decode4());
  maximum_inc_level = packet.Decode1();
  maximum_inc_satiety = static_cast<int32_t>(packet.Decode4());
  last_eat_at = DecodeTime(packet);
  last_sleep_start_at = DecodeTime(packet);
  last_dec_satiety_at = DecodeTime(packet);
  consumed_last_at = DecodeTime(packet);
}

void SkillCooltime::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode4(static_cast<uint32_t>(remain));
}

void SkillCooltime::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  remain = static_cast<int32_t>(packet.Decode4());
}

void LinkedSkillLevelUp::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode2(static_cast<uint16_t>(level));
}

void LinkedSkillLevelUp::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  level = static_cast<int16_t>(packet.Decode2());
}

void QuestRecordString::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(key.view());
  packet.EncodeStr(value.view());
}

void QuestRecordString::Decode(net::InPacket& packet) {
  DecodeText(packet, key);
  DecodeText(packet, value);
}

void MiniGameRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(game_id));
  packet.Encode4(static_cast<uint32_t>(win));
  packet.Encode4(static_cast<uint32_t>(draw));
  packet.Encode4(static_cast<uint32_t>(lose));
  packet.Encode4(static_cast<uint32_t>(score));
}

void MiniGameRecord::Decode(net::InPacket& packet) {
  game_id = static_cast<int32_t>(packet.Decode4());
  win = static_cast<int32_t>(packet.Decode4());
  draw = static_cast<int32_t>(packet.Decode4());
  lose = static_cast<int32_t>(packet.Decode4());
  score = static_cast<int32_t>(packet.Decode4());
}

void CoupleRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(pair_character_id);
  EncodeName(packet, pair_character_name);
  packet.Encode8(static_cast<uint64_t>(sn));
  packet.Encode8(static_cast<uint64_t>(pair_sn));
}

void CoupleRecord::Decode(net::InPacket& packet) {
  pair_character_id = packet.Decode4();
  DecodeName(packet, pair_character_name);
  sn = static_cast<int64_t>(packet.Decode8());
  pair_sn = static_cast<int64_t>(packet.Decode8());
}

void FriendRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(pair_character_id);
  EncodeName(packet, pair_character_name);
  packet.Encode8(static_cast<uint64_t>(sn));
  packet.Encode8(static_cast<uint64_t>(pair_sn));
  packet.Encode4(static_cast<uint32_t>(friend_item_id));
}

void FriendRecord::Decode(net::InPacket& packet) {
  pair_character_id = packet.Decode4();
  DecodeName(packet, pair_character_name);
  sn = static_cast<int64_t>(packet.Decode8());
  pair_sn = static_cast<int64_t>(packet.Decode8());
  friend_item_id = static_cast<int32_t>(packet.Decode4());
}

void MarriageRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(marriage_no);
  packet.Encode4(groom_id);
  packet.Encode4(bride_id);
  packet.Encode2(status);
  packet.Encode4(static_cast<uint32_t>(groom_item_id));
  packet.Encode4(static_cast<uint32_t>(bride_item_id));
  EncodeName(packet, groom_name);
  EncodeName(packet, bride_name);
}

void MarriageRecord::Decode(net::InPacket& packet) {
  marriage_no = packet.Decode4();
  groom_id = packet.Decode4();
  bride_id = packet.Decode4();
  status = packet.Decode2();
  groom_item_id = static_cast<int32_t>(packet.Decode4());
  bride_item_id = static_cast<int32_t>(packet.Decode4());
  DecodeName(packet, groom_name);
  DecodeName(packet, bride_name);
}

void MonsterBookCard::Encode(net::OutPacket& packet) const {
  packet.Encode2(card_id);
  packet.Encode1(count);
}

void MonsterBookCard::Decode(net::InPacket& packet) {
  card_id = packet.Decode2();
  count = packet.Decode1();
}

void MonsterBookSetActivation::Encode(net::OutPacket& packet) const {
  packet.Encode2(set_id);
}

void MonsterBookSetActivation::Decode(net::InPacket& packet) {
  set_id = packet.Decode2();
}

void FamiliarRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(unknown_value0);
  packet.Encode4(familiar_id);
  EncodeName(packet, name);
  packet.Encode1(unknown_flag_21);
  packet.Encode2(max_vitality);
  packet.Encode4(fatigue);
  EncodeTime(packet, last_inc_date);
  EncodeTime(packet, unknown_date_36);
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(date_expire, kFamiliarNoExpire)));
  packet.Encode2(vitality);
}

void FamiliarRecord::Decode(net::InPacket& packet) {
  unknown_value0 = packet.Decode4();
  familiar_id = packet.Decode4();
  DecodeName(packet, name);
  unknown_flag_21 = packet.Decode1();
  max_vitality = packet.Decode2();
  fatigue = packet.Decode4();
  last_inc_date = DecodeTime(packet);
  unknown_date_36 = DecodeTime(packet);
  date_expire = util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                                   kFamiliarNoExpire);
  vitality = packet.Decode2();
}

void NewYearCardRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(sn);
  packet.Encode4(owner_character_id);
  packet.EncodeStr(sender_name.view());
  packet.Encode1(sender_discard);
  EncodeTime(packet, date_sent);
  packet.Encode4(target_id);
  packet.EncodeStr(target_name.view());
  packet.Encode1(target_discard);
  packet.Encode1(target_received);
  EncodeTime(packet, date_received);
  packet.EncodeStr(content.view());
}

void NewYearCardRecord::Decode(net::InPacket& packet) {
  sn = packet.Decode4();
  owner_character_id = packet.Decode4();
  DecodeText(packet, sender_name);
  sender_discard = packet.Decode1();
  date_sent = DecodeTime(packet);
  target_id = packet.Decode4();
  DecodeText(packet, target_name);
  target_discard = packet.Decode1();
  target_received = packet.Decode1();
  date_received = DecodeTime(packet);
  DecodeText(packet, content);
}

void JournalAvatar::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(key));
  packet.EncodeBuffer(look.view());
}

void JournalAvatar::Decode(net::InPacket& packet) {
  key = static_cast<int32_t>(packet.Decode4());
  const size_t start = packet.offset();
  AvatarLook avatar_look;
  avatar_look.Decode(packet);
  look.assign(packet.data().subspan(start, packet.offset() - start));
}

void SignAccountRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(key);
  packet.Encode4(static_cast<uint32_t>(value));
}

void SignAccountRecord::Decode(net::InPacket& packet) {
  key = packet.Decode4();
  value = static_cast<int32_t>(packet.Decode4());
}

void SupplementalQuestComplete::Encode(net::OutPacket& packet) const {
  packet.Encode2(quest_id);
  packet.Encode4(EncodeQuestDate(completed_at));
}

void SupplementalQuestComplete::Decode(net::InPacket& packet) {
  quest_id = packet.Decode2();
  completed_at = DecodeQuestDate(packet.Decode4());
}

void BuyLimitData::Encode(net::OutPacket& packet) const {
  packet.Encode4(npc_id);
  packet.Encode2(item_index);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode2(count);
  EncodeTime(packet, bought_at);
}

void BuyLimitData::Decode(net::InPacket& packet) {
  npc_id = packet.Decode4();
  item_index = packet.Decode2();
  item_id = static_cast<int32_t>(packet.Decode4());
  count = packet.Decode2();
  bought_at = DecodeTime(packet);
}

void CharacterPotentialSkill::Encode(net::OutPacket& packet) const {
  packet.Encode1(pos);
  packet.Encode4(static_cast<uint32_t>(skill_id));
  packet.Encode1(skill_level);
  packet.Encode1(grade);
}

void CharacterPotentialSkill::Decode(net::InPacket& packet) {
  pos = packet.Decode1();
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  grade = packet.Decode1();
}

void SoulCollection::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(page));
  packet.Encode4(static_cast<uint32_t>(set_soul));
}

void SoulCollection::Decode(net::InPacket& packet) {
  page = static_cast<int16_t>(packet.Decode4());
  set_soul = static_cast<int32_t>(packet.Decode4());
}

void MonsterLifeInviteInfo::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(key.view());
  packet.Encode4(owner_account_id);
  packet.EncodeStr(owner_name.view());
  const std::span<const uint8_t> grades = reward_grades.view();
  packet.Encode4(static_cast<uint32_t>(grades.size()));
  packet.EncodeBuffer(grades);
}

void MonsterLifeInviteInfo::Decode(net::InPacket& packet) {
  DecodeText(packet, key);
  owner_account_id = packet.Decode4();
  DecodeText(packet, owner_name);
  const auto count = static_cast<int32_t>(packet.Decode4());
  reward_grades.assign(packet.DecodeBuffer(count > 0 ? count : 0));
}

void FarmMonster::Encode(net::OutPacket& packet) const {
  packet.Encode4(monster_id);
  EncodeTime(packet, potential_expire);
}

void FarmMonster::Decode(net::InPacket& packet) {
  monster_id = packet.Decode4();
  potential_expire = DecodeTime(packet);
}

void TextEquipInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(key));
  packet.EncodeStr(text.view());
}

void TextEquipInfo::Decode(net::InPacket& packet) {
  key = static_cast<int32_t>(packet.Decode4());
  DecodeText(packet, text);
}

void VoyageLicense::Encode(net::OutPacket& packet) const {
  packet.Encode1(destination);
  packet.Encode4(voyage_count);
  packet.Encode4(unknown_value2);
}

void VoyageLicense::Decode(net::InPacket& packet) {
  destination = packet.Decode1();
  voyage_count = packet.Decode4();
  unknown_value2 = packet.Decode4();
}

void VoyageRecord::Encode(net::OutPacket& packet) const {
  packet.Encode4(item_id);
  packet.Encode4(count);
  EncodeTime(packet, recorded_at);
}

void VoyageRecord::Decode(net::InPacket& packet) {
  item_id = packet.Decode4();
  count = packet.Decode4();
  recorded_at = DecodeTime(packet);
}

void LevelUpPresentCoin::Encode(net::OutPacket& packet) const {
  packet.Encode2(key);
  packet.Encode2(value);
}

void LevelUpPresentCoin::Decode(net::InPacket& packet) {
  key = packet.Decode2();
  value = packet.Decode2();
}

void LevelUpPresentGift::Encode(net::OutPacket& packet) const {
  packet.Encode2(key);
  packet.Encode4(value);
}

void LevelUpPresentGift::Decode(net::InPacket& packet) {
  key = packet.Decode2();
  value = packet.Decode4();
}

void UnknownShortMap3551::Encode(net::OutPacket& packet) const {
  packet.Encode2(key);
  packet.Encode2(value);
}

void UnknownShortMap3551::Decode(net::InPacket& packet) {
  key = packet.Decode2();
  value = packet.Decode2();
}

// GW_WildHunterInfo::Decode 0x6B4CC0: one byte holds riding type * 10 + idx
void WildHunterInfo::Encode(net::OutPacket& packet) const {
  constexpr uint8_t kRidingTypeScale = 10;
  packet.Encode1(static_cast<uint8_t>((riding_type * kRidingTypeScale) +
                                      captured_mob_index));
  packet.Encode4(captured_mob1);
  packet.Encode4(captured_mob2);
  packet.Encode4(captured_mob3);
  packet.Encode4(captured_mob4);
  packet.Encode4(captured_mob5);
}

void WildHunterInfo::Decode(net::InPacket& packet) {
  constexpr uint8_t kRidingTypeScale = 10;
  const uint8_t packed = packet.Decode1();
  riding_type = packed / kRidingTypeScale;
  captured_mob_index = packed % kRidingTypeScale;
  captured_mob1 = packet.Decode4();
  captured_mob2 = packet.Decode4();
  captured_mob3 = packet.Decode4();
  captured_mob4 = packet.Decode4();
  captured_mob5 = packet.Decode4();
}

void MonsterBattleMobSkillSlot::Encode(net::OutPacket& packet) const {
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(attack_skill_slot1));
  packet.Encode4(static_cast<uint32_t>(defence_skill_slot1));
  packet.Encode4(static_cast<uint32_t>(attack_skill_slot2));
  packet.Encode4(static_cast<uint32_t>(defence_skill_slot2));
  packet.Encode4(static_cast<uint32_t>(attack_skill_slot3));
  packet.Encode4(static_cast<uint32_t>(defence_skill_slot3));
}

void MonsterBattleMobSkillSlot::Decode(net::InPacket& packet) {
  character_id = packet.Decode4();
  attack_skill_slot1 = static_cast<int32_t>(packet.Decode4());
  defence_skill_slot1 = static_cast<int32_t>(packet.Decode4());
  attack_skill_slot2 = static_cast<int32_t>(packet.Decode4());
  defence_skill_slot2 = static_cast<int32_t>(packet.Decode4());
  attack_skill_slot3 = static_cast<int32_t>(packet.Decode4());
  defence_skill_slot3 = static_cast<int32_t>(packet.Decode4());
}

void MonsterBattleLadderUserInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(world_id));
  packet.Encode4(account_id);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(point));
  packet.Encode4(static_cast<uint32_t>(win));
  packet.Encode4(static_cast<uint32_t>(defeat));
  packet.Encode4(static_cast<uint32_t>(draw));
  packet.Encode4(static_cast<uint32_t>(count_battle));
  packet.Encode4(static_cast<uint32_t>(count_pvp));
  EncodeTime(packet, bp_update_at);
  EncodeTime(packet, pvp_update_at);
  EncodeTime(packet, register_at);
}

void MonsterBattleLadderUserInfo::Decode(net::InPacket& packet) {
  world_id = static_cast<int32_t>(packet.Decode4());
  account_id = packet.Decode4();
  character_id = packet.Decode4();
  point = static_cast<int32_t>(packet.Decode4());
  win = static_cast<int32_t>(packet.Decode4());
  defeat = static_cast<int32_t>(packet.Decode4());
  draw = static_cast<int32_t>(packet.Decode4());
  count_battle = static_cast<int32_t>(packet.Decode4());
  count_pvp = static_cast<int32_t>(packet.Decode4());
  bp_update_at = DecodeTime(packet);
  pvp_update_at = DecodeTime(packet);
  register_at = DecodeTime(packet);
}

void DressUpInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(face));
  packet.Encode4(static_cast<uint32_t>(hair));
  packet.Encode4(static_cast<uint32_t>(clothe));
  packet.Encode1(skin);
  packet.Encode4(static_cast<uint32_t>(mix_base_hair_color));
  packet.Encode4(static_cast<uint32_t>(mix_add_hair_color));
  packet.Encode4(static_cast<uint32_t>(mix_hair_base_prob));
}

void DressUpInfo::Decode(net::InPacket& packet) {
  face = static_cast<int32_t>(packet.Decode4());
  hair = static_cast<int32_t>(packet.Decode4());
  clothe = static_cast<int32_t>(packet.Decode4());
  skin = packet.Decode1();
  mix_base_hair_color = static_cast<int32_t>(packet.Decode4());
  mix_add_hair_color = static_cast<int32_t>(packet.Decode4());
  mix_hair_base_prob = static_cast<int32_t>(packet.Decode4());
}

void BasicEffDamageSkin::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(effect_on));
  packet.Encode4(static_cast<uint32_t>(effect_serial));
  EncodeTime(packet, unknown_effect_time);
  packet.EncodeStr(effect_name.view());
  packet.Encode4(static_cast<uint32_t>(damage_skin_id));
}

void BasicEffDamageSkin::EncodeForRemote(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(effect_on));
  packet.Encode4(static_cast<uint32_t>(effect_serial));
  packet.EncodeStr(effect_name.view());
  packet.Encode4(static_cast<uint32_t>(damage_skin_id));
}

void BasicEffDamageSkin::Decode(net::InPacket& packet) {
  effect_on = static_cast<int32_t>(packet.Decode4());
  effect_serial = static_cast<int32_t>(packet.Decode4());
  unknown_effect_time = DecodeTime(packet);
  DecodeCompactText(packet, effect_name, kRecordTextLength);
  damage_skin_id = static_cast<int32_t>(packet.Decode4());
}

void FarmUserInfo::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(farm_name.view());
  packet.Encode4(static_cast<uint32_t>(farm_point));
  packet.Encode4(static_cast<uint32_t>(farm_level));
  packet.Encode4(static_cast<uint32_t>(farm_exp));
  packet.Encode4(static_cast<uint32_t>(deco_point));
  packet.Encode4(static_cast<uint32_t>(farm_cash));
  packet.Encode1(farm_gender);
  packet.Encode4(static_cast<uint32_t>(farm_theme));
  packet.Encode4(static_cast<uint32_t>(slot_extend));
  packet.Encode4(static_cast<uint32_t>(locker_slot_count));
}

void FarmUserInfo::Decode(net::InPacket& packet) {
  DecodeText(packet, farm_name);
  farm_point = static_cast<int32_t>(packet.Decode4());
  farm_level = static_cast<int32_t>(packet.Decode4());
  farm_exp = static_cast<int32_t>(packet.Decode4());
  deco_point = static_cast<int32_t>(packet.Decode4());
  farm_cash = static_cast<int32_t>(packet.Decode4());
  farm_gender = packet.Decode1();
  farm_theme = static_cast<int32_t>(packet.Decode4());
  slot_extend = static_cast<int32_t>(packet.Decode4());
  locker_slot_count = static_cast<int32_t>(packet.Decode4());
}

void FarmSubInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(last_world_id));
  packet.Encode4(static_cast<uint32_t>(status));
}

void FarmSubInfo::Decode(net::InPacket& packet) {
  last_world_id = static_cast<int32_t>(packet.Decode4());
  status = static_cast<int32_t>(packet.Decode4());
}

void LikePoint::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(point));
  EncodeTime(packet, inc_at);
  packet.Encode4(static_cast<uint32_t>(season));
}

void LikePoint::Decode(net::InPacket& packet) {
  point = static_cast<int32_t>(packet.Decode4());
  inc_at = DecodeTime(packet);
  season = static_cast<int32_t>(packet.Decode4());
}

void VoyageVessel::Encode(net::OutPacket& packet) const {
  packet.Encode1(has_vessel);
  if (has_vessel == 0) {
    return;
  }
  packet.Encode1(rank);
  packet.Encode4(level);
  packet.Encode4(exp);
  packet.Encode4(energy);
  EncodeTime(packet, unknown_time);
}

void VoyageVessel::Decode(net::InPacket& packet) {
  has_vessel = packet.Decode1();
  if (has_vessel == 0) {
    return;
  }
  rank = packet.Decode1();
  level = packet.Decode4();
  exp = packet.Decode4();
  energy = packet.Decode4();
  unknown_time = DecodeTime(packet);
}

void CoreAura::Encode(net::OutPacket& packet) const {
  for (const int32_t value :
       {unknown_value0, unknown_value1, unknown_value2, level, unknown_value4,
        pad, dex, luk, mad, int_, str, unknown_value11, stat_max,
        unknown_value13, unknown_value14}) {
    packet.Encode4(static_cast<uint32_t>(value));
  }
  EncodeTime(packet, date_expire);
  packet.Encode1(expire_extended);
  packet.Encode1(show_remain_time);
}

void CoreAura::Decode(net::InPacket& packet) {
  for (int32_t* value :
       {&unknown_value0, &unknown_value1, &unknown_value2, &level,
        &unknown_value4, &pad, &dex, &luk, &mad, &int_, &str, &unknown_value11,
        &stat_max, &unknown_value13, &unknown_value14}) {
    *value = static_cast<int32_t>(packet.Decode4());
  }
  date_expire = DecodeTime(packet);
  expire_extended = packet.Decode1();
  show_remain_time = packet.Decode1();
}

void RedLeafFriendshipInfo::Encode(net::OutPacket& packet) const {
  packet.Encode4(unknown_value0);
  packet.Encode4(static_cast<uint32_t>(unknown_value1));
  packet.Encode4(static_cast<uint32_t>(count));
  packet.Encode4(static_cast<uint32_t>(unknown_value3));
  util::FixedBytes<kRedLeafFriendshipEntriesLength> padded;
  padded.assign(entries.view());
  packet.EncodeBuffer(padded.buffer);
}

void RedLeafFriendshipInfo::Decode(net::InPacket& packet) {
  unknown_value0 = packet.Decode4();
  unknown_value1 = static_cast<int32_t>(packet.Decode4());
  count = static_cast<int32_t>(packet.Decode4());
  unknown_value3 = static_cast<int32_t>(packet.Decode4());
  const std::span<const uint8_t> raw =
      packet.DecodeBuffer(kRedLeafFriendshipEntriesLength);
  if (std::ranges::any_of(raw, [](uint8_t b) { return b != 0; })) {
    entries.assign(raw);
  } else {
    entries = {};
  }
}

void EventNameTag::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(tag_states.view());
  packet.Encode1(static_cast<uint8_t>(active_tag));
}

EventNameTag GetEventNameTag(const CharacterRecords& records,
                             const uint8_t category) {
  const auto* const found = std::ranges::find(records.event_name_tags, category,
                                              &EventNameTag::category);
  if (found == records.event_name_tags.end()) {
    EventNameTag none;
    none.category = category;
    return none;
  }
  return *found;
}

}  // namespace lonems::game::character
