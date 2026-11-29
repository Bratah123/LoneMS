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

#include "db/character_rows.h"
#include "game/character/avatar_data.h"
#include "game/character/avatar_look.h"
#include "game/character/character_card.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/inventory/inventory.h"
#include "net/packet.h"

namespace lonems::game::character {

inline constexpr std::string_view kReturnEffectEquipKey = "return_effect_equip";

struct SkillRecord {
  int32_t skill_id = 0;
  int32_t level = 0;
  int32_t master_level = 0;
  int64_t date_expire = 0;
};

struct QuestRecord {
  uint16_t quest_id = 0;
  std::string value;
};

struct QuestComplete {
  uint16_t quest_id = 0;
  int64_t completed_at = 0;
};

struct QuestRecordEx {
  uint16_t quest_id = 0;
  std::string value;
};

// Keeps quest id order like ZMap, replacing a record that is already there
template <class Record>
void UpsertSorted(std::vector<Record>& records, Record record) {
  if (records.empty() || records.back().quest_id < record.quest_id) {
    records.push_back(std::move(record));
    return;
  }
  const auto found =
      std::ranges::lower_bound(records, record.quest_id, {}, &Record::quest_id);
  if (found != records.end() && found->quest_id == record.quest_id) {
    *found = std::move(record);
    return;
  }
  records.insert(found, std::move(record));
}

// AvatarLook::LoadZeroBeta 0x6BF4B0: nSubFace / nSubHair without a ZeroInfo
inline constexpr int32_t kZeroBetaDefaultFace = 21290;
inline constexpr int32_t kZeroBetaDefaultHair = 37623;

// AvatarLook::LoadBeastTamerEarTail 0x6CF820: QuestEx 59300 holds ear and tail
inline constexpr uint16_t kBeastTamerLookQuestId = 59300;
// 0x6CF820 -> AvatarLook +611, CUser+795 draws the ear layer while nonzero
inline constexpr std::string_view kBeastTamerEarKey = "bEar";
// 0x6CF820 -> AvatarLook +615, CUser+799 draws the tail layer while nonzero
inline constexpr std::string_view kBeastTamerTailKey = "bTail";
// 0x6CF820 -> AvatarLook +619, the Item/Cash/0501.img ear effect it draws
inline constexpr std::string_view kBeastTamerEarIdKey = "EarID";
// 0x6CF820 -> AvatarLook +623, the Item/Cash/0501.img tail effect it draws
inline constexpr std::string_view kBeastTamerTailIdKey = "TailID";
// 0x6CF820 atoi of bEar / bTail: nonzero draws the part
inline constexpr std::string_view kBeastTamerPartShown = "1";
// 0x6CF820 atoi of bEar / bTail: 0 removes the part's layer
inline constexpr std::string_view kBeastTamerPartHidden = "0";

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

// ZeroInfo::Decode 0x6B9750 u16 flags: the fields that follow, in bit order
namespace zero_info {
inline constexpr uint16_t kIsBeta = 0x1;
inline constexpr uint16_t kSubHp = 0x2;
inline constexpr uint16_t kSubMp = 0x4;
inline constexpr uint16_t kSubSkin = 0x8;
inline constexpr uint16_t kSubHair = 0x10;
inline constexpr uint16_t kSubFace = 0x20;
inline constexpr uint16_t kSubMaxHp = 0x40;
inline constexpr uint16_t kSubMaxMp = 0x80;
inline constexpr uint16_t kLinkCashPart = 0x100;
inline constexpr uint16_t kMixHair = 0x200;
inline constexpr uint16_t kAllFields = 0x3FF;
}  // namespace zero_info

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

  void Encode(net::OutPacket& packet) const;
  // Only the zero_info flags set in fields, as LP 192 carries them
  void Encode(net::OutPacket& packet, uint16_t fields) const;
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

// Rebuilt by ValidateSkillBonus 0x14CF8F0 / ValidateEquipmentSkill, unsaved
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
  [[nodiscard]] int64_t ReturnEffectEquipSn() const;
  void EncodeReturnEffectInfo(net::OutPacket& packet) const;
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
    return inventories_[std::to_underlying(type)];
  }
  [[nodiscard]] inventory::Inventory& mutable_inventory(
      inventory::InventoryType type) {
    return inventories_[std::to_underlying(type)];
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
  [[nodiscard]] const ZeroInfo& zero_info() const { return zero_info_; }
  void set_zero_info(const ZeroInfo& zero_info) { zero_info_ = zero_info; }
  [[nodiscard]] const CharacterDataEx& ex() const { return ex_; }
  [[nodiscard]] CharacterDataEx& mutable_ex() { return ex_; }
  [[nodiscard]] const CharacterRecords& records() const { return records_; }
  [[nodiscard]] CharacterRecords& mutable_records() { return records_; }
  [[nodiscard]] const CharacterCardDeck& character_card_deck() const {
    return character_card_deck_;
  }
  void set_character_card_deck(const CharacterCardDeck& deck) {
    character_card_deck_ = deck;
  }
  [[nodiscard]] const Rank& rank() const { return rank_; }
  [[nodiscard]] bool on_family() const { return on_family_; }
  [[nodiscard]] int64_t reserved_delete_at() const {
    return reserved_delete_at_;
  }
  // The day number and the mesos a low level character traded on it
  [[nodiscard]] int32_t trade_money_day() const { return trade_money_day_; }
  [[nodiscard]] int64_t trade_money_today() const { return trade_money_today_; }
  void set_trade_money(const int32_t day, const int64_t money) {
    trade_money_day_ = day;
    trade_money_today_ = money;
  }
  [[nodiscard]] int64_t created_at() const { return created_at_; }
  // GetSkillLevel 0xCDA7D6 reads CharacterData+3796 for a rune attack id
  [[nodiscard]] int32_t liberated_rune_skill_id() const {
    return liberated_rune_skill_id_;
  }
  void set_liberated_rune_skill_id(const int32_t skill_id) {
    liberated_rune_skill_id_ = skill_id;
  }
  [[nodiscard]] int32_t role_playing_character_index() const {
    return role_playing_character_index_;
  }
  void set_role_playing_character_index(const int32_t index) {
    role_playing_character_index_ = index;
  }
  [[nodiscard]] uint64_t save_seq() const { return save_seq_; }
  [[nodiscard]] uint64_t TakeSaveSeq() { return ++save_seq_; }
  [[nodiscard]] bool AddPendingMoneyClaim(uint64_t request_id);
  [[nodiscard]] std::span<const uint64_t> pending_money_claims() const {
    return pending_money_claims_;
  }

  [[nodiscard]] const item::ItemSlot* GetItem(inventory::InventoryType type,
                                              int16_t position) const;
  [[nodiscard]] const item::ItemSlot* GetEquippedItem(item::BodyPart part,
                                                      bool cash) const;
  // The non-cash equip worn at the part, 0 when there is none
  [[nodiscard]] int32_t GetNormalEquipItemId(item::BodyPart part) const;
  [[nodiscard]] std::string_view GetQuestEx(uint16_t quest_id,
                                            std::string_view key) const;
  [[nodiscard]] std::string_view GetQuest(uint16_t quest_id) const;
  void SetQuest(uint16_t quest_id, std::string_view value);
  bool RemoveQuest(uint16_t quest_id);
  void SetQuestComplete(uint16_t quest_id, int64_t completed_at);
  bool RemoveQuestComplete(uint16_t quest_id);
  // Replaces or appends key=value and returns the whole QuestEx record
  [[nodiscard]] std::string_view SetQuestEx(uint16_t quest_id,
                                            std::string_view key,
                                            std::string_view value);
  [[nodiscard]] std::string_view GetQuestExValue(uint16_t quest_id) const;
  bool RemoveQuestEx(uint16_t quest_id);
  bool RemoveQuestExKey(uint16_t quest_id, std::string_view key);
  // The character's own record, then one the account gives
  [[nodiscard]] const SkillRecord* GetSkillRecord(int32_t skill_id) const;
  void SetSkillRecord(const SkillRecord& record);
  // False when the character has no own record of the skill
  bool RemoveSkillRecord(int32_t skill_id);
  [[nodiscard]] const SkillLevelBonus& skill_level_bonus() const {
    return skill_level_bonus_;
  }
  [[nodiscard]] SkillLevelBonus& mutable_skill_level_bonus() {
    return skill_level_bonus_;
  }
  [[nodiscard]] const AccountSkills& account_skills() const {
    return account_skills_;
  }
  [[nodiscard]] AccountSkills& mutable_account_skills() {
    return account_skills_;
  }
  [[nodiscard]] std::span<const SkillRecord> account_skill_records() const {
    return account_skills_.records;
  }

  [[nodiscard]] AvatarLook MakeAvatarLook() const;
  [[nodiscard]] AvatarData MakeAvatarData() const;
  // AvatarLook::LoadByMode 0x6D04E0: ChangeDress for a dressed AB
  [[nodiscard]] AvatarLook MakeAvatarLook(bool dressed) const;
  [[nodiscard]] AvatarData MakeAvatarData(bool dressed) const;
  // The deck with this character's own card at its live level and job
  [[nodiscard]] CharacterCard MakeCharacterCard() const;
  [[nodiscard]] bool IsInCharacterCardDeck() const {
    return character_card_deck_.Contains(id());
  }

 private:
  struct EquippedItem {
    int32_t item_id = 0;
    int32_t look_item_id = 0;
  };
  using BodyPartItems = std::array<EquippedItem, kBodyPartCount>;

  [[nodiscard]] EquippedItem Equipped(int16_t position) const;
  [[nodiscard]] BodyPartItems EquippedBodyParts(int16_t offset) const;
  [[nodiscard]] AvatarLook LoadLook(const BodyPartItems& cash,
                                    bool zero_beta) const;
  [[nodiscard]] AvatarLook LoadAlphaLook() const;
  [[nodiscard]] AvatarLook LoadZeroBetaLook() const;
  [[nodiscard]] AvatarLook ChangeDress() const;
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
  // The held Black or Memory result, shown with its equip's serial
  void EncodeMemorialCubeItem(net::OutPacket& packet) const;
  [[nodiscard]] bool DecodeHeldItem(net::InPacket& packet, int16_t position);

  CharacterStat character_stat_;
  uint32_t account_id_ = 0;
  uint8_t world_id_ = 0;
  std::array<inventory::Inventory, inventory::kInventoryTypeCount> inventories_;
  std::vector<SkillRecord> skill_records_;
  std::vector<QuestRecord> quest_records_;
  std::vector<QuestComplete> quest_complete_;
  std::vector<QuestRecordEx> quest_records_ex_;
  ZeroInfo zero_info_;
  CharacterDataEx ex_;
  CharacterRecords records_;
  SkillLevelBonus skill_level_bonus_;
  AccountSkills account_skills_;
  CharacterCardDeck character_card_deck_;
  Rank rank_;
  bool on_family_ = false;
  int64_t reserved_delete_at_ = 0;
  int32_t trade_money_day_ = 0;
  int64_t trade_money_today_ = 0;
  int64_t created_at_ = 0;
  int32_t liberated_rune_skill_id_ = 0;
  // CWvsContext::OnSetRolePlayingCharacterInfo 0x16E7480 clears the role at -1
  int32_t role_playing_character_index_ = -1;
  uint64_t save_seq_ = 0;
  std::vector<uint64_t> pending_money_claims_;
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
