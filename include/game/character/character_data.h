#ifndef LONEMS_GAME_CHARACTER_CHARACTER_DATA_H_
#define LONEMS_GAME_CHARACTER_CHARACTER_DATA_H_

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/avatar_data.h"
#include "game/character/avatar_look.h"
#include "game/character/character_card.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "util/cow_ptr.h"

namespace lonems::db {
struct Character;
struct CharacterCardSlot;
struct CharacterRows;
struct Item;
struct QuestRecord;
struct QuestRecordEx;
struct SkillRecord;
}  // namespace lonems::db

namespace lonems::game::character {

struct SkillRecord {
  int32_t skill_id = 0;
  int32_t level = 0;
  int32_t master_level = 0;
  CompactUnixMillis date_expire = 0;
};

static_assert(sizeof(SkillRecord) == 16);

struct QuestRecord {
  uint16_t quest_id = 0;
  CompactString<9> value;
};

static_assert(sizeof(QuestRecord) == 12);

struct QuestComplete {
  uint16_t quest_id = 0;
  CompactUnixMillis completed_at = 0;
};

static_assert(sizeof(QuestComplete) == 6);

struct QuestRecordEx {
  uint16_t quest_id = 0;
  CompactString<17> value;
};

static_assert(sizeof(QuestRecordEx) == 20);

// Quest records stay sorted by quest id, like the client's ZMap
template <class Record>
[[nodiscard]] const Record* FindSorted(std::span<const Record> records,
                                       const uint16_t quest_id) {
  const auto found =
      std::ranges::lower_bound(records, quest_id, {}, &Record::quest_id);
  return found != records.end() && found->quest_id == quest_id ? &*found
                                                               : nullptr;
}

template <class Record>
[[nodiscard]] const Record* FindSorted(const CompactVec<Record>& records,
                                       const uint16_t quest_id) {
  return FindSorted(records.span(), quest_id);
}

template <class Record>
[[nodiscard]] const Record* FindSorted(const std::vector<Record>& records,
                                       const uint16_t quest_id) {
  return FindSorted(std::span<const Record>(records), quest_id);
}

// A record that is already there is replaced, as ZMap::Insert does
template <class Record, class Container>
void UpsertSorted(Container& records, Record record) {
  const std::span<const Record> view(records.data(), records.size());
  if (view.empty() || view.back().quest_id < record.quest_id) {
    records.push_back(std::move(record));
    return;
  }
  const auto found =
      std::ranges::lower_bound(view, record.quest_id, {}, &Record::quest_id);
  const auto index = static_cast<size_t>(found - view.begin());
  if (index < view.size() && view[index].quest_id == record.quest_id) {
    records[index] = std::move(record);
    return;
  }
  records.insert(std::as_const(records).begin() + index, std::move(record));
}

// sub_6BF4B0 (Zero beta look): nSubFace / nSubHair without a ZeroInfo
inline constexpr int32_t kZeroBetaDefaultFace = 21290;
inline constexpr int32_t kZeroBetaDefaultHair = 37623;

// CharacterData::Decode 0x6D0CF0 mask: the block each bit gates
namespace dbchar {
inline constexpr uint64_t kCharacter = 0x1;
inline constexpr uint64_t kMoney = 0x2;
inline constexpr uint64_t kItemSlotEquip = 0x4;
inline constexpr uint64_t kItemSlotConsume = 0x8;
inline constexpr uint64_t kItemSlotInstall = 0x10;
inline constexpr uint64_t kItemSlotEtc = 0x20;
inline constexpr uint64_t kItemSlotCash = 0x40;
inline constexpr uint64_t kInventorySize = 0x80;
inline constexpr uint64_t kSkillRecord = 0x100;
inline constexpr uint64_t kQuestRecord = 0x200;
inline constexpr uint64_t kMiniGameRecord = 0x400;
inline constexpr uint64_t kCoupleRecord = 0x800;
inline constexpr uint64_t kMapTransfer = 0x1000;
inline constexpr uint64_t kQuestComplete = 0x4000;
inline constexpr uint64_t kSkillCooltime = 0x8000;
inline constexpr uint64_t kMonsterBookCard = 0x10000;
inline constexpr uint64_t kMonsterBookCover = 0x20000;
inline constexpr uint64_t kQuestRecordEx = 0x40000;
inline constexpr uint64_t kEquipExt = 0x100000;
inline constexpr uint64_t kWildHunterInfo = 0x200000;
inline constexpr uint64_t kSupplementalQuestComplete = 0x400000;
inline constexpr uint64_t kItemPot = 0x800000;
inline constexpr uint64_t kConsumeItemLimit = 0x1000000;
inline constexpr uint64_t kExpConsumeItem = 0x2000000;
inline constexpr uint64_t kShopBuyLimit = 0x4000000;
inline constexpr uint64_t kStealSkill = 0x10000000;
inline constexpr uint64_t kStealMemory = 0x20000000;
inline constexpr uint64_t kCashItemCoolTime = 0x40000000;
inline constexpr uint64_t kCharacterPotentialSkill = 0x80000000;
inline constexpr uint64_t kHonor = 0x1ULL << 32U;
inline constexpr uint64_t kEntryRecord = 0x2ULL << 32U;
inline constexpr uint64_t kReturnEffectInfo = 0x4ULL << 32U;
inline constexpr uint64_t kDressUpInfo = 0x8ULL << 32U;
inline constexpr uint64_t kCoreInfo = 0x10ULL << 32U;
inline constexpr uint64_t kFarmPotential = 0x20ULL << 32U;
inline constexpr uint64_t kFarmUserInfo = 0x40ULL << 32U;
inline constexpr uint64_t kMemorialCubeInfo = 0x80ULL << 32U;
inline constexpr uint64_t kLikePoint = 0x400ULL << 32U;
inline constexpr uint64_t kZeroInfo = 0x800ULL << 32U;
inline constexpr uint64_t kSignAccountRecord = 0x1000ULL << 32U;
inline constexpr uint64_t kJournalAvatar = 0x2000ULL << 32U;
inline constexpr uint64_t kMonsterBattle = 0x8000ULL << 32U;
inline constexpr uint64_t kSoulCollection = 0x10000ULL << 32U;
inline constexpr uint64_t kRecord3672 = 0x20000ULL << 32U;
inline constexpr uint64_t kNewYearCard = 0x40000ULL << 32U;
inline constexpr uint64_t kShortRecord3551 = 0x80000ULL << 32U;
inline constexpr uint64_t kValue3003 = 0x100000ULL << 32U;
inline constexpr uint64_t kMonsterBookSetActivation = 0x200000ULL << 32U;
inline constexpr uint64_t kFamiliar = 0x400000ULL << 32U;
inline constexpr uint64_t kCoreAura = 0x800000ULL << 32U;
inline constexpr uint64_t kRedLeafInfo = 0x1000000ULL << 32U;
inline constexpr uint64_t kPotionPot = 0x2000000ULL << 32U;
inline constexpr uint64_t kVoyage = 0x4000000ULL << 32U;
inline constexpr uint64_t kValue3832 = 0x8000000ULL << 32U;
inline constexpr uint64_t kLevelUpPresent = 0x10000000ULL << 32U;
inline constexpr uint64_t kAll = ~0ULL;
}  // namespace dbchar

struct ZeroInfo {
  bool is_beta = false;
  uint32_t zero_link_cash_part = 0;
  int32_t sub_hp = 0;
  int32_t sub_mp = 0;
  uint8_t sub_skin = 0;
  int32_t sub_hair = kZeroBetaDefaultHair;
  int32_t sub_face = kZeroBetaDefaultFace;
  int32_t sub_max_hp = 0;
  int32_t sub_max_mp = 0;
  int32_t mix_base_hair_color = 0;
  int32_t mix_add_hair_color = 0;
  int32_t mix_hair_base_prob = 0;

  friend bool operator==(const ZeroInfo&, const ZeroInfo&) = default;
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

struct Rank {
  int32_t tot_rank = 0;
  int32_t tot_rank_gap = 0;
  int32_t world_rank = 0;
  int32_t world_rank_gap = 0;

  [[nodiscard]] bool ranked() const { return tot_rank != 0 || world_rank != 0; }

  void Encode(net::OutPacket& packet) const;
};

// One entry of a bonus map, keyed by skill
struct SkillLevelValue {
  int32_t skill_id = 0;
  int32_t value = 0;
};

// The members sub_14CF8F0 and sub_1497790 rebuild, never saved
struct SkillLevelBonus {
  // mSkillRecordEx +2218, sorted by skill
  std::vector<SkillLevelValue> record_ex;
  // mSkillRecordEx2 +2242, sorted by skill
  std::vector<SkillLevelValue> record_ex2;
  // The +2538 map GetPassiveSkillLevelUpBonus 0xC77710 sums, sorted by skill
  std::vector<SkillLevelValue> passive;
  // +2126 CTS CombatOrders n, raises the cap of combatOrders skills
  int32_t combat_orders = 0;
  // +2142 CTS 45 n, added to every skill level
  int32_t skill_level_bonus = 0;

  void Clear() {
    record_ex.clear();
    record_ex2.clear();
    passive.clear();
    combat_orders = 0;
    skill_level_bonus = 0;
  }
  [[nodiscard]] bool IsDefault() const noexcept {
    return record_ex.empty() && record_ex2.empty() && passive.empty() &&
           combat_orders == 0 && skill_level_bonus == 0;
  }
};

// What the account's other characters give this one, built at load
struct AccountSkills {
  // Link copies and the blessings, encoded after the character's own records
  std::vector<SkillRecord> records;
  // mLinkedSkillLevelUp, the CharacterData L100 block
  std::vector<LinkedSkillLevelUp> linked_skill_level_ups;
  // sLinkedCharacter, the Blessing of the Fairy tooltip name
  RecordName linked_character;
  // sTopCygnusCharacter, the Empress's Blessing tooltip name
  RecordName top_cygnus_character;

  [[nodiscard]] bool Empty() const noexcept {
    return records.empty() && linked_skill_level_ups.empty() &&
           linked_character.empty() && top_cygnus_character.empty();
  }
};

class CharacterData {
 public:
  [[nodiscard]] static CharacterData FromRows(
      const db::Character& character, std::span<const db::Item> items,
      std::span<const db::SkillRecord> skill_records,
      std::span<const db::QuestRecord> quest_records,
      std::span<const db::QuestRecordEx> quest_records_ex,
      int64_t account_last_logout);

  [[nodiscard]] static CharacterData FromRows(const db::CharacterRows& rows,
                                              int64_t account_last_logout);

  [[nodiscard]] db::CharacterRows ToRows(uint64_t save_seq) const;

  void Encode(net::OutPacket& packet, uint64_t flags) const;
  void Decode(net::InPacket& packet);

  [[nodiscard]] uint32_t id() const { return character_stat_.character_id; }
  [[nodiscard]] uint32_t account_id() const { return account_id_; }
  [[nodiscard]] uint8_t world_id() const { return world_id_; }
  [[nodiscard]] const CharacterStat& character_stat() const {
    return character_stat_;
  }
  [[nodiscard]] CharacterStat& mutable_character_stat() {
    return character_stat_;
  }
  [[nodiscard]] const inventory::Inventory& inventory(
      inventory::InventoryType type) const {
    return inventories_[static_cast<size_t>(type)];
  }
  [[nodiscard]] inventory::Inventory& mutable_inventory(
      inventory::InventoryType type) {
    return inventories_[static_cast<size_t>(type)];
  }
  [[nodiscard]] std::span<const SkillRecord> skill_records() const {
    return skill_records_;
  }
  [[nodiscard]] std::span<const QuestRecord> quest_records() const {
    return quest_records_;
  }
  [[nodiscard]] std::span<const QuestComplete> quest_complete() const {
    return quest_complete_;
  }
  [[nodiscard]] std::span<const QuestRecordEx> quest_records_ex() const {
    return quest_records_ex_;
  }
  [[nodiscard]] const ZeroInfo& zero_info() const;
  [[nodiscard]] ZeroInfo& mutable_zero_info();
  [[nodiscard]] bool has_ex() const noexcept { return static_cast<bool>(ex_); }
  [[nodiscard]] const CharacterDataEx& ex() const;
  [[nodiscard]] CharacterDataEx& mutable_ex() { return ex_.GetOrCreate(); }
  [[nodiscard]] bool has_records() const noexcept {
    return static_cast<bool>(records_);
  }
  [[nodiscard]] const CharacterRecords& records() const;
  [[nodiscard]] CharacterRecords& mutable_records() {
    return records_.GetOrCreate();
  }
  [[nodiscard]] const CharacterCardDeck& character_card_deck() const;
  void set_character_card_deck(const CharacterCardDeck& deck);
  [[nodiscard]] const Rank& rank() const { return rank_; }
  [[nodiscard]] bool on_family() const { return on_family_; }
  [[nodiscard]] int64_t reserved_delete_at() const {
    return reserved_delete_at_;
  }
  [[nodiscard]] int64_t created_at() const { return created_at_; }
  [[nodiscard]] uint64_t save_seq() const { return save_seq_; }
  [[nodiscard]] uint64_t TakeSaveSeq() {
    db_populated_mask_ |= ComputeDbPopulatedMask();
    return ++save_seq_;
  }
  [[nodiscard]] uint64_t db_populated_mask() const noexcept {
    return db_populated_mask_;
  }
  void set_db_populated_mask(uint64_t mask) noexcept {
    db_populated_mask_ = mask;
  }
  void AddDbPopulatedMask(uint64_t mask) noexcept {
    db_populated_mask_ |= mask;
  }
  [[nodiscard]] uint64_t ComputeDbPopulatedMask() const noexcept;
  [[nodiscard]] bool AddPendingMoneyClaim(uint64_t request_id);
  [[nodiscard]] std::span<const uint64_t> pending_money_claims() const {
    return pending_money_claims_;
  }

  [[nodiscard]] const item::ItemSlot* GetItem(inventory::InventoryType type,
                                              int16_t position) const;
  [[nodiscard]] std::string_view GetQuestEx(uint16_t quest_id,
                                            std::string_view key) const;
  [[nodiscard]] std::string_view GetQuest(uint16_t quest_id) const;
  void SetQuest(uint16_t quest_id, std::string_view value);
  bool RemoveQuest(uint16_t quest_id);
  [[nodiscard]] const QuestComplete* GetQuestComplete(uint16_t quest_id) const;
  [[nodiscard]] bool HasQuestCompleted(uint16_t quest_id) const;
  void SetQuestComplete(uint16_t quest_id, int64_t completed_at);
  bool RemoveQuestComplete(uint16_t quest_id);
  // Replaces or appends key=value and returns the whole QuestEx record
  [[nodiscard]] std::string_view SetQuestEx(uint16_t quest_id,
                                            std::string_view key,
                                            std::string_view value);
  [[nodiscard]] std::string_view GetQuestExValue(uint16_t quest_id) const;
  // The character's own record, then one the account gives
  [[nodiscard]] const SkillRecord* GetSkillRecord(int32_t skill_id) const;
  void SetSkillRecord(const SkillRecord& record);
  // False when the character has no own record of the skill
  bool RemoveSkillRecord(int32_t skill_id);
  [[nodiscard]] bool has_skill_level_bonus() const noexcept {
    return static_cast<bool>(skill_level_bonus_);
  }
  void clear_skill_level_bonus() noexcept { skill_level_bonus_.reset(); }
  [[nodiscard]] const SkillLevelBonus& skill_level_bonus() const;
  [[nodiscard]] SkillLevelBonus& mutable_skill_level_bonus() {
    return skill_level_bonus_.GetOrCreate();
  }
  [[nodiscard]] const AccountSkills& account_skills() const;
  [[nodiscard]] AccountSkills& mutable_account_skills() {
    return account_skills_.GetOrCreate();
  }
  void set_account_skills(AccountSkills skills);
  [[nodiscard]] std::span<const SkillRecord> account_skill_records() const {
    return account_skills_
               ? std::span<const SkillRecord>(account_skills_->records)
               : std::span<const SkillRecord>{};
  }

  [[nodiscard]] AvatarLook MakeAvatarLook() const;
  [[nodiscard]] AvatarData MakeAvatarData() const;
  // The deck with this character's own card at its live level and job
  [[nodiscard]] CharacterCard MakeCharacterCard() const;
  [[nodiscard]] bool IsInCharacterCardDeck() const {
    return character_card_deck_ && character_card_deck_->Contains(id());
  }

 private:
  struct EquippedItem {
    int32_t item_id = 0;
    int32_t look_item_id = 0;
  };
  using BodyPartItems = std::array<EquippedItem, kBodyPartCount>;

  void SetZeroInfo(const ZeroInfo& info);
  [[nodiscard]] EquippedItem Equipped(int16_t position) const;
  [[nodiscard]] BodyPartItems EquippedBodyParts(int16_t offset) const;
  [[nodiscard]] AvatarLook LoadLook(const BodyPartItems& cash,
                                    bool zero_beta) const;
  [[nodiscard]] AvatarLook LoadAlphaLook() const;
  [[nodiscard]] AvatarLook LoadZeroBetaLook() const;
  void ApplyBeastTamerLook(AvatarLook& look) const;
  void ApplyActivePets(AvatarLook& look) const;
  void EncodeEquipBlock(net::OutPacket& packet) const;
  void DecodeEquipBlock(net::InPacket& packet);
  void EncodeSkillRecords(net::OutPacket& packet) const;
  void DecodeSkillRecords(net::InPacket& packet);
  void EncodeQuestRecords(net::OutPacket& packet) const;
  void DecodeQuestRecords(net::InPacket& packet);
  void EncodeBags(net::OutPacket& packet, inventory::InventoryType type) const;
  void DecodeBags(net::InPacket& packet, inventory::InventoryType type);
  void EncodeHeldItem(net::OutPacket& packet, int16_t position) const;
  [[nodiscard]] bool DecodeHeldItem(net::InPacket& packet, int16_t position);

  CharacterStat character_stat_;
  uint32_t account_id_ = 0;
  uint8_t world_id_ = 0;
  bool on_family_ = false;
  bool zero_info_zeroed_ = false;
  std::array<inventory::Inventory, inventory::kInventoryTypeCount> inventories_;
  CompactVec<SkillRecord> skill_records_;
  CompactVec<QuestRecord> quest_records_;
  CompactVec<QuestComplete> quest_complete_;
  CompactVec<QuestRecordEx> quest_records_ex_;
  util::CowPtr<ZeroInfo> zero_info_;
  util::CowPtr<CharacterDataEx> ex_;
  util::CowPtr<CharacterRecords> records_;
  util::CowPtr<SkillLevelBonus> skill_level_bonus_;
  util::CowPtr<AccountSkills> account_skills_;
  util::CowPtr<CharacterCardDeck> character_card_deck_;
  Rank rank_;
  int64_t reserved_delete_at_ = 0;
  int64_t created_at_ = 0;
  uint64_t save_seq_ = 0;
  uint64_t db_populated_mask_ = ~uint64_t{0};
  CompactVec<uint64_t> pending_money_claims_;
};

[[nodiscard]] CharacterCardDeck CharacterCardDeckFromRows(
    std::span<const db::CharacterCardSlot> slots);

// One items row. The trunk keeps its items in the same table
[[nodiscard]] db::Item MakeItemRow(uint32_t character_id,
                                   inventory::InventoryType type,
                                   const inventory::InventoryItem& entry);
[[nodiscard]] inventory::InventoryItem MakeInventoryItem(const db::Item& row);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_CHARACTER_DATA_H_
