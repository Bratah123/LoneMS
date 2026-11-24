#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "db/character_repository.h"
#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/timed_record.h"
#include "game/constants/field/map_transfer_constants.h"
#include "game/evolving/evolving_system.h"
#include "game/inventory/bag.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "net/packet.h"
#include "util/numeric.h"
#include "util/time.h"

namespace lonems::game::character {

namespace {

using constants::kEmptyMapTransfer;
using constants::kMapTransferListCount;
using constants::kMapTransferSizes;
using skill::SkillId;

// CharacterData::Decode: a nonzero first byte drops the backward-update SNs
constexpr uint8_t kNoBackwardUpdateCashItems = 0;
// CharacterData::Decode L4: 0 means the equip inventory list follows
constexpr uint8_t kIncludeEquipInventory = 0;
// L100 / L200 / L4000 / H2 first byte: 1 is the full form (not a diff)
constexpr uint8_t kFullRecords = 1;
// L10000 first byte: 0 is the (u16 card id, u8 count) list, 1 a bitmap
constexpr uint8_t kMonsterBookCardList = 0;
// BagData::Decode 0x6C2D50: the slot list ends with -1
constexpr uint32_t kBagSlotEnd = 0xFFFFFFFF;
// GW_ItemSlotBase dateExpire: 2079-01-01, also used for skill expiry
constexpr int64_t kPermanentFileTime = 150842304000000000;
// Job / 100 == 33 decodes GW_WildHunterInfo (L200000)
constexpr int32_t kWildHunterJobGroup = 33;
// get_steal_memory_slot_count 0x6ACAF0: steal memory slots for job levels 1-4
constexpr std::array<uint8_t, 4> kStealMemorySlots = {4, 4, 3, 2};
constexpr auto kStealMemoryJobLevels =
    static_cast<uint8_t>(kStealMemorySlots.size());
// CharacterData::Decode L10000000: Impeccable Memory I-IV, in wire order
constexpr auto kStealSkillIds = std::to_array<SkillId>({
    SkillId::kPhantomImpeccableMemoryI,
    SkillId::kPhantom2ImpeccableMemoryIi,
    SkillId::kPhantom3ImpeccableMemoryIii,
    SkillId::kPhantom4ImpeccableMemoryIv,
});
// Monster Battle rankings (u8 counts) are world data the server does not
// build yet
constexpr uint8_t kMonsterBattleRankingCount = 0;
constexpr std::array kCoreSlotTypes{evolving::SlotType::kCircuit,
                                    evolving::SlotType::kInventory};
constexpr int16_t kEquippedLast = 65;

template <typename Count>
void EncodeCount(net::OutPacket& packet, const size_t count) {
  if constexpr (sizeof(Count) == 1) {
    packet.Encode1(static_cast<uint8_t>(count));
  } else if constexpr (sizeof(Count) == 2) {
    packet.Encode2(static_cast<uint16_t>(count));
  } else {
    packet.Encode4(static_cast<uint32_t>(count));
  }
}

template <typename Count>
size_t DecodeCount(net::InPacket& packet) {
  if constexpr (sizeof(Count) == 1) {
    return packet.Decode1();
  } else if constexpr (sizeof(Count) == 2) {
    return packet.Decode2();
  } else {
    const auto count = static_cast<int32_t>(packet.Decode4());
    return count > 0 ? static_cast<size_t>(count) : 0;
  }
}

template <typename Count, typename Record>
void EncodeRecords(net::OutPacket& packet, const std::vector<Record>& records) {
  EncodeCount<Count>(packet, records.size());
  for (const Record& record : records) {
    record.Encode(packet);
  }
}

template <typename Count, typename Record>
void DecodeRecords(net::InPacket& packet, std::vector<Record>& records) {
  const size_t count = DecodeCount<Count>(packet);
  records.clear();
  for (size_t i = 0; i < count && !packet.failed(); ++i) {
    Record record;
    record.Decode(packet);
    records.push_back(std::move(record));
  }
}

void EncodeTime(net::OutPacket& packet, const int64_t unix_millis,
                int64_t unset_file_time = 0) {
  packet.Encode8(
      static_cast<uint64_t>(util::ToFileTime(unix_millis, unset_file_time)));
}

int64_t DecodeTime(net::InPacket& packet, int64_t unset_file_time = 0) {
  return util::FromFileTime(static_cast<int64_t>(packet.Decode8()),
                            unset_file_time);
}

void EncodeOptionalName(net::OutPacket& packet, const RecordName& name) {
  packet.Encode1(name.empty() ? 0 : 1);
  if (!name.empty()) {
    packet.EncodeStr(name.view());
  }
}

void DecodeOptionalName(net::InPacket& packet, RecordName& name) {
  name = {};
  if (packet.Decode1() != 0) {
    name.assign(packet.DecodeStr());
  }
}

// Server position <-> wire position: wire = sign * position - offset, and
// the same formula maps a wire position back
struct PositionMap {
  int16_t sign = 1;
  int16_t offset = 0;

  [[nodiscard]] int16_t Map(const int16_t position) const {
    return static_cast<int16_t>((sign * position) - offset);
  }
};

constexpr PositionMap kSamePosition{};
constexpr PositionMap kEquippedPosition{.sign = -1, .offset = 0};
constexpr PositionMap kCashEquippedPosition{
    .sign = -1, .offset = inventory::kCashEquipOffset};

void EncodeItemList16(net::OutPacket& packet,
                      const inventory::Inventory& inventory,
                      const int16_t wire_first, const int16_t wire_last,
                      PositionMap map) {
  inventory.ForEachItem([&](const inventory::InventoryItem& entry) {
    const int16_t wire = map.Map(entry.position);
    if (wire >= wire_first && wire <= wire_last) {
      packet.Encode2(static_cast<uint16_t>(wire));
      item::Encode(packet, entry.item);
    }
  });
  packet.Encode2(0);
}

void DecodeItemList16(net::InPacket& packet, inventory::Inventory& inventory,
                      const int16_t wire_first, const int16_t wire_last,
                      PositionMap map) {
  for (uint16_t value = packet.Decode2(); value != 0 && !packet.failed();
       value = packet.Decode2()) {
    std::optional<item::ItemSlot> item = item::Decode(packet);
    const auto wire = static_cast<int16_t>(value);
    if (item && wire >= wire_first && wire <= wire_last) {
      inventory.Put(
          {.position = map.Map(wire), .sn = 0, .item = std::move(*item)});
    }
  }
}

}  // namespace

void ZeroInfo::Encode(net::OutPacket& packet) const {
  Encode(packet, zero_info::kAllFields);
}

void ZeroInfo::Encode(net::OutPacket& packet, const uint16_t fields) const {
  packet.Encode2(fields);
  if ((fields & zero_info::kIsBeta) != 0) {
    packet.Encode1(is_beta ? 1 : 0);
  }
  if ((fields & zero_info::kSubHp) != 0) {
    packet.Encode4(static_cast<uint32_t>(sub_hp));
  }
  if ((fields & zero_info::kSubMp) != 0) {
    packet.Encode4(static_cast<uint32_t>(sub_mp));
  }
  if ((fields & zero_info::kSubSkin) != 0) {
    packet.Encode1(sub_skin);
  }
  if ((fields & zero_info::kSubHair) != 0) {
    packet.Encode4(static_cast<uint32_t>(sub_hair));
  }
  if ((fields & zero_info::kSubFace) != 0) {
    packet.Encode4(static_cast<uint32_t>(sub_face));
  }
  if ((fields & zero_info::kSubMaxHp) != 0) {
    packet.Encode4(static_cast<uint32_t>(sub_max_hp));
  }
  if ((fields & zero_info::kSubMaxMp) != 0) {
    packet.Encode4(static_cast<uint32_t>(sub_max_mp));
  }
  if ((fields & zero_info::kLinkCashPart) != 0) {
    packet.Encode4(zero_link_cash_part);
  }
  if ((fields & zero_info::kMixHair) != 0) {
    packet.Encode4(static_cast<uint32_t>(mix_base_hair_color));
    packet.Encode4(static_cast<uint32_t>(mix_add_hair_color));
    packet.Encode4(static_cast<uint32_t>(mix_hair_base_prob));
  }
}

// ZeroInfo_Decode 0x6B9750: one u16 of field flags, fields in bit order
void ZeroInfo::Decode(net::InPacket& packet) {
  const uint16_t fields = packet.Decode2();
  if ((fields & zero_info::kIsBeta) != 0) {
    is_beta = packet.Decode1() != 0;
  }
  if ((fields & zero_info::kSubHp) != 0) {
    sub_hp = static_cast<int32_t>(packet.Decode4());
  }
  if ((fields & zero_info::kSubMp) != 0) {
    sub_mp = static_cast<int32_t>(packet.Decode4());
  }
  if ((fields & zero_info::kSubSkin) != 0) {
    sub_skin = packet.Decode1();
  }
  if ((fields & zero_info::kSubHair) != 0) {
    sub_hair = static_cast<int32_t>(packet.Decode4());
  }
  if ((fields & zero_info::kSubFace) != 0) {
    sub_face = static_cast<int32_t>(packet.Decode4());
  }
  if ((fields & zero_info::kSubMaxHp) != 0) {
    sub_max_hp = static_cast<int32_t>(packet.Decode4());
  }
  if ((fields & zero_info::kSubMaxMp) != 0) {
    sub_max_mp = static_cast<int32_t>(packet.Decode4());
  }
  if ((fields & zero_info::kLinkCashPart) != 0) {
    zero_link_cash_part = packet.Decode4();
  }
  if ((fields & zero_info::kMixHair) != 0) {
    mix_base_hair_color = static_cast<int32_t>(packet.Decode4());
    mix_add_hair_color = static_cast<int32_t>(packet.Decode4());
    mix_hair_base_prob = static_cast<int32_t>(packet.Decode4());
  }
}

CharacterData CharacterData::FromRows(const db::CharacterRows& rows,
                                      const int64_t account_last_logout) {
  CharacterData data =
      FromRows(rows.character, rows.items, rows.skill_records,
               rows.quest_records, rows.quest_records_ex, account_last_logout);
  data.ex_ = rows.ex;
  data.records_ = rows.records;
  inventory::CloseUnrecordedBags(data);
  if (!data.records_.cores.empty()) {
    data.records_.cores.reserve(evolving::kMaxCoreCircuitSlots +
                                evolving::kMaxCoreInventorySlots);
  }
  data.character_card_deck_ =
      CharacterCardDeckFromRows(rows.character_card_deck);
  data.account_skills_ =
      skill::MakeAccountSkills(data.character_stat_, data.skill_records_,
                               rows.account_characters, rows.linked_skills);
  return data;
}

int64_t CharacterData::ReturnEffectEquipSn() const {
  return GetTimedRecord(records_, kReturnEffectEquipKey,
                        TimedRecordPeriod::kLifetime,
                        std::chrono::system_clock::now());
}

void CharacterData::EncodeReturnEffectInfo(net::OutPacket& packet) const {
  const auto* held = GetItem(inventory::InventoryType::kHeld,
                             inventory::kReturnEffectItemPosition);
  const auto* original =
      held != nullptr ? std::get_if<item::ItemSlotEquip>(held) : nullptr;
  packet.Encode1(original != nullptr ? 1 : 0);
  if (original != nullptr) {
    auto shown = *original;
    if (const int64_t target = ReturnEffectEquipSn(); target > 0) {
      shown.sn = target;
    }
    item::Encode(packet, item::ItemSlot(std::move(shown)));
    packet.Encode4(static_cast<uint32_t>(ex_.return_effect_used_item_id));
  }
}

// OnWhiteAddtionalCubeResult 0x16AA340 matches the copy to the equip by serial
void CharacterData::EncodeMemorialCubeItem(net::OutPacket& packet) const {
  const item::ItemSlot* held = GetItem(inventory::InventoryType::kHeld,
                                       inventory::kMemorialCubeItemPosition);
  packet.Encode1(held != nullptr ? 1 : 0);
  if (held == nullptr) {
    return;
  }
  const auto* copy = std::get_if<item::ItemSlotEquip>(held);
  const int32_t position = ex_.memorial_cube_equip_position;
  const item::ItemSlot* equip = std::in_range<int16_t>(position)
                                    ? GetItem(inventory::InventoryType::kEquip,
                                              static_cast<int16_t>(position))
                                    : nullptr;
  const auto* real =
      equip != nullptr ? std::get_if<item::ItemSlotEquip>(equip) : nullptr;
  if (copy == nullptr || real == nullptr) {
    item::Encode(packet, *held);
    return;
  }
  item::ItemSlotEquip shown = *copy;
  shown.sn = real->sn;
  item::Encode(packet, item::ItemSlot(std::move(shown)));
}

bool CharacterData::DecodeHeldItem(net::InPacket& packet,
                                   const int16_t position) {
  if (packet.Decode1() == 0) {
    return false;
  }
  if (std::optional<item::ItemSlot> item = item::Decode(packet)) {
    mutable_inventory(inventory::InventoryType::kHeld)
        .Put({.position = position, .sn = 0, .item = std::move(*item)});
  }
  return true;
}

// CharacterData::Decode L4: normal and cash equipped (body parts 1-65), the
// equip inventory, NonBPEquip ranges, then VirtualEquipInventory
void CharacterData::EncodeEquipBlock(net::OutPacket& packet) const {
  const inventory::Inventory& equip =
      inventory(inventory::InventoryType::kEquip);
  packet.Encode1(kIncludeEquipInventory);
  EncodeItemList16(packet, equip, 1, kEquippedLast, kEquippedPosition);
  EncodeItemList16(packet, equip, 1, kEquippedLast, kCashEquippedPosition);
  EncodeItemList16(packet, equip, 1, equip.slot_count(), kSamePosition);
  for (size_t range = 0; range < inventory::kNonBpEquipFirst.size(); ++range) {
    EncodeItemList16(packet, equip, inventory::kNonBpEquipFirst[range],
                     static_cast<int16_t>(inventory::kNonBpEquipEnd[range] - 1),
                     kEquippedPosition);
  }
  EncodeItemList16(packet, equip, inventory::kVirtualEquipFirst,
                   static_cast<int16_t>(inventory::kVirtualEquipEnd - 1),
                   kSamePosition);
}

void CharacterData::DecodeEquipBlock(net::InPacket& packet) {
  inventory::Inventory& equip =
      mutable_inventory(inventory::InventoryType::kEquip);
  const bool skip_inventory = packet.Decode1() != kIncludeEquipInventory;
  DecodeItemList16(packet, equip, 1, kEquippedLast, kEquippedPosition);
  DecodeItemList16(packet, equip, 1, kEquippedLast, kCashEquippedPosition);
  if (!skip_inventory) {
    DecodeItemList16(packet, equip, 1, equip.slot_count(), kSamePosition);
  }
  for (size_t range = 0; range < inventory::kNonBpEquipFirst.size(); ++range) {
    DecodeItemList16(packet, equip, inventory::kNonBpEquipFirst[range],
                     static_cast<int16_t>(inventory::kNonBpEquipEnd[range] - 1),
                     kEquippedPosition);
  }
  DecodeItemList16(packet, equip, inventory::kVirtualEquipFirst,
                   static_cast<int16_t>(inventory::kVirtualEquipEnd - 1),
                   kSamePosition);
}

void CharacterData::EncodeBags(net::OutPacket& packet,
                               const inventory::InventoryType type) const {
  const inventory::Inventory& items = inventory(type);
  auto bags = records_.item_bags | std::views::filter([&](const ItemBag& bag) {
                return bag.inventory_type == std::to_underlying(type);
              });
  packet.Encode4(static_cast<uint32_t>(std::ranges::distance(bags)));
  for (const ItemBag& bag : bags) {
    packet.Encode4(bag.bag_index);
    packet.Encode4(static_cast<uint32_t>(bag.bag_item_id));
    for (int16_t slot = 0; slot < inventory::kBagSlotCount; ++slot) {
      const inventory::InventoryItem* entry =
          items.Find(inventory::BagItemPosition(bag.bag_index, slot));
      if (entry != nullptr) {
        packet.Encode4(static_cast<uint32_t>(slot));
        item::Encode(packet, entry->item);
      }
    }
    packet.Encode4(kBagSlotEnd);
  }
}

void CharacterData::DecodeBags(net::InPacket& packet,
                               const inventory::InventoryType type) {
  const uint8_t bag_count = type == inventory::InventoryType::kInstall
                                ? inventory::kInstallBagCount
                                : inventory::kEtcBagCount;
  const size_t count = DecodeCount<uint32_t>(packet);
  for (size_t i = 0; i < count && !packet.failed(); ++i) {
    const uint32_t bag_index = packet.Decode4();
    const auto bag_item_id = static_cast<int32_t>(packet.Decode4());
    const bool valid = bag_index < bag_count;
    if (valid) {
      records_.item_bags.push_back(
          {.inventory_type = std::to_underlying(type),
           .bag_index = static_cast<uint8_t>(bag_index),
           .bag_item_id = bag_item_id});
    }
    for (uint32_t slot = packet.Decode4();
         slot != kBagSlotEnd && !packet.failed(); slot = packet.Decode4()) {
      std::optional<item::ItemSlot> item = item::Decode(packet);
      if (valid && item &&
          slot < static_cast<uint32_t>(inventory::kBagSlotCount)) {
        mutable_inventory(type).Put(
            {.position = inventory::BagItemPosition(
                 static_cast<uint8_t>(bag_index), static_cast<int16_t>(slot)),
             .sn = 0,
             .item = std::move(*item)});
      }
    }
  }
}

void CharacterData::EncodeSkillRecords(net::OutPacket& packet) const {
  packet.Encode1(kFullRecords);
  packet.Encode2(static_cast<uint16_t>(skill_records_.size() +
                                       account_skills_.records.size()));
  const auto encode = [this, &packet](const SkillRecord& skill) {
    packet.Encode4(static_cast<uint32_t>(skill.skill_id));
    packet.Encode4(
        static_cast<uint32_t>(game::skill::GetSkillRecordValue(*this, skill)));
    EncodeTime(packet, skill.date_expire, kPermanentFileTime);
    if (job::IsSkillNeedMasterLevel(skill.skill_id)) {
      packet.Encode4(static_cast<uint32_t>(skill.master_level));
    }
  };
  auto own = skill_records_.begin();
  auto given = account_skills_.records.begin();
  while (own != skill_records_.end() ||
         given != account_skills_.records.end()) {
    if (given == account_skills_.records.end() ||
        (own != skill_records_.end() && own->skill_id <= given->skill_id)) {
      encode(*own++);
    } else {
      encode(*given++);
    }
  }
  EncodeRecords<uint16_t>(packet, account_skills_.linked_skill_level_ups);
}

void CharacterData::DecodeSkillRecords(net::InPacket& packet) {
  packet.Decode1();
  const size_t count = DecodeCount<uint16_t>(packet);
  skill_records_.clear();
  for (size_t i = 0; i < count && !packet.failed(); ++i) {
    SkillRecord skill;
    skill.skill_id = static_cast<int32_t>(packet.Decode4());
    skill.level = static_cast<int32_t>(packet.Decode4());
    skill.date_expire = DecodeTime(packet, kPermanentFileTime);
    if (job::IsSkillNeedMasterLevel(skill.skill_id)) {
      skill.master_level = static_cast<int32_t>(packet.Decode4());
    }
    skill_records_.push_back(skill);
  }
  std::ranges::sort(skill_records_, {}, &SkillRecord::skill_id);
  DecodeRecords<uint16_t>(packet, account_skills_.linked_skill_level_ups);
}

void CharacterData::EncodeQuestRecords(net::OutPacket& packet) const {
  packet.Encode1(kFullRecords);
  packet.Encode2(static_cast<uint16_t>(quest_records_.size()));
  for (const QuestRecord& quest : quest_records_) {
    packet.Encode2(quest.quest_id);
    packet.EncodeStr(quest.value);
  }
  EncodeRecords<uint16_t>(packet, records_.quest_record_strings);
}

void CharacterData::DecodeQuestRecords(net::InPacket& packet) {
  packet.Decode1();
  const size_t count = DecodeCount<uint16_t>(packet);
  quest_records_.clear();
  for (size_t i = 0; i < count && !packet.failed(); ++i) {
    QuestRecord quest;
    quest.quest_id = packet.Decode2();
    quest.value = std::string(packet.DecodeStr());
    UpsertSorted(quest_records_, std::move(quest));
  }
  DecodeRecords<uint16_t>(packet, records_.quest_record_strings);
}

// CharacterData::Decode 0x6D0CF0, block for block
void CharacterData::Encode(net::OutPacket& packet, const uint64_t flags) const {
  const auto has = [flags](uint64_t flag) { return (flags & flag) != 0; };
  const CharacterRecords& r = records_;
  packet.Encode8(flags);
  packet.Encode1(util::ClampToUint8(skill_level_bonus_.combat_orders));
  packet.Encode4(static_cast<uint32_t>(ex_.pet_active_skill_cool_time1));
  packet.Encode4(static_cast<uint32_t>(ex_.pet_active_skill_cool_time2));
  packet.Encode4(static_cast<uint32_t>(ex_.pet_active_skill_cool_time3));
  packet.Encode1(util::ClampToUint8(skill_level_bonus_.skill_level_bonus));
  EncodeRecords<uint8_t>(packet, r.tours);
  EncodeRecords<uint32_t>(packet, r.cool_time_overs);
  packet.Encode1(kNoBackwardUpdateCashItems);
  if (has(dbchar::kCharacter)) {
    character_stat_.Encode(packet, MakeCharacterCard());
    packet.Encode1(ex_.friend_max);
    EncodeOptionalName(packet, account_skills_.linked_character);
    EncodeOptionalName(packet, account_skills_.top_cygnus_character);
    EncodeOptionalName(packet, ex_.parent_character);
  }
  if (has(dbchar::kMoney)) {
    packet.Encode8(static_cast<uint64_t>(character_stat_.money));
  }
  if (has(dbchar::kItemSlotConsume) || has(dbchar::kExpConsumeItem)) {
    EncodeRecords<uint32_t>(packet, r.exp_consume_items);
  }
  if (has(dbchar::kItemSlotConsume) || has(dbchar::kPotionPot)) {
    EncodeRecords<uint32_t>(packet, r.potion_pots);
  }
  if (has(dbchar::kMonsterBattle)) {
    EncodeRecords<uint32_t>(packet, r.monster_battle_mobs);
    ex_.monster_battle_skill_slot.Encode(packet);
    packet.Encode4(static_cast<uint32_t>(r.monster_battle_skills.size()));
    for (const MonsterBattleSkill& skill : r.monster_battle_skills) {
      packet.Encode4(static_cast<uint32_t>(skill.skill_id));
    }
    packet.Encode1(ex_.monster_battle_ladder_user);
    if (ex_.monster_battle_ladder_user != 0) {
      ex_.monster_battle_ladder_info.Encode(packet);
    }
    packet.Encode1(kMonsterBattleRankingCount);
    packet.Encode1(kMonsterBattleRankingCount);
  }
  if (has(dbchar::kInventorySize)) {
    for (const inventory::InventoryType type :
         {inventory::InventoryType::kEquip, inventory::InventoryType::kConsume,
          inventory::InventoryType::kInstall, inventory::InventoryType::kEtc,
          inventory::InventoryType::kCash}) {
      packet.Encode1(inventory(type).slot_count());
    }
  }
  if (has(dbchar::kEquipExt)) {
    const auto expire =
        static_cast<uint64_t>(util::ToFileTime(ex_.equip_ext_expire));
    packet.Encode4(static_cast<uint32_t>(expire));
    packet.Encode4(static_cast<uint32_t>(expire >> 32U));
  }
  if (has(dbchar::kItemSlotEquip)) {
    EncodeEquipBlock(packet);
  }
  if (has(dbchar::kItemSlotInstall)) {
    for (size_t i = 0; i < inventory::kCommerceItemSlotFirst.size(); ++i) {
      EncodeItemList16(packet, inventory(inventory::InventoryType::kInstall),
                       inventory::kCommerceItemSlotFirst[i],
                       inventory::kCommerceItemSlotLast[i], kSamePosition);
    }
  }
  constexpr std::array<std::pair<inventory::InventoryType, uint64_t>, 4> kTabs =
      {{
          {inventory::InventoryType::kConsume, dbchar::kItemSlotConsume},
          {inventory::InventoryType::kInstall, dbchar::kItemSlotInstall},
          {inventory::InventoryType::kEtc, dbchar::kItemSlotEtc},
          {inventory::InventoryType::kCash, dbchar::kItemSlotCash},
      }};
  for (const auto& [type, flag] : kTabs) {
    if (!has(flag)) {
      continue;
    }
    const inventory::Inventory& tab = inventory(type);
    tab.ForEachItem([&](const inventory::InventoryItem& entry) {
      if (entry.position >= 1 &&
          std::cmp_less_equal(entry.position, tab.slot_count())) {
        packet.Encode1(static_cast<uint8_t>(entry.position));
        item::Encode(packet, entry.item);
      }
    });
    packet.Encode1(0);
  }
  if (has(dbchar::kItemSlotInstall)) {
    EncodeBags(packet, inventory::InventoryType::kInstall);
  }
  if (has(dbchar::kItemSlotEtc)) {
    EncodeBags(packet, inventory::InventoryType::kEtc);
  }
  if (has(dbchar::kConsumeItemLimit)) {
    EncodeRecords<uint32_t>(packet, r.consume_item_limits);
  }
  if (has(dbchar::kCashItemCoolTime)) {
    EncodeRecords<uint32_t>(packet, r.cash_item_cool_times);
  }
  if (has(dbchar::kItemPot)) {
    for (const ItemPotSlot& slot : r.item_pot_slots) {
      packet.Encode1(slot.slot);
      slot.Encode(packet);
    }
    packet.Encode1(0);
  }
  if (has(dbchar::kSkillRecord)) {
    EncodeSkillRecords(packet);
  }
  if (has(dbchar::kSkillCooltime)) {
    EncodeRecords<uint16_t>(packet, r.skill_cooltimes);
  }
  if (has(dbchar::kQuestRecord)) {
    EncodeQuestRecords(packet);
  }
  if (has(dbchar::kQuestComplete)) {
    packet.Encode1(kFullRecords);
    packet.Encode2(static_cast<uint16_t>(quest_complete_.size()));
    for (const QuestComplete& quest : quest_complete_) {
      packet.Encode2(quest.quest_id);
      packet.Encode4(EncodeQuestDate(quest.completed_at));
    }
  }
  if (has(dbchar::kMiniGameRecord)) {
    EncodeRecords<uint16_t>(packet, r.mini_game_records);
  }
  if (has(dbchar::kCoupleRecord)) {
    EncodeRecords<uint16_t>(packet, r.couple_records);
    EncodeRecords<uint16_t>(packet, r.friend_records);
    EncodeRecords<uint16_t>(packet, r.marriage_records);
  }
  if (has(dbchar::kMapTransfer)) {
    for (uint8_t list = 0; list < kMapTransferListCount; ++list) {
      for (uint8_t slot = 0; slot < kMapTransferSizes[list]; ++slot) {
        const auto found =
            std::ranges::find_if(r.map_transfers, [&](const MapTransfer& map) {
              return map.list == list && map.slot == slot;
            });
        packet.Encode4(found != r.map_transfers.end() ? found->field_id
                                                      : kEmptyMapTransfer);
      }
    }
  }
  if (has(dbchar::kMonsterBookCover)) {
    packet.Encode4(static_cast<uint32_t>(ex_.monster_book_cover_id));
  }
  if (has(dbchar::kMonsterBookCard)) {
    packet.Encode1(kMonsterBookCardList);
    EncodeRecords<uint16_t>(packet, r.monster_book_cards);
  }
  if (has(dbchar::kValue3003)) {
    packet.Encode4(static_cast<uint32_t>(ex_.monster_book_selected_set_id));
  }
  if (has(dbchar::kMonsterBookSetActivation)) {
    EncodeRecords<uint16_t>(packet, r.monster_book_activated_sets);
  }
  if (has(dbchar::kFamiliar)) {
    EncodeRecords<uint32_t>(packet, r.familiars);
  }
  if (has(dbchar::kNewYearCard)) {
    EncodeRecords<uint16_t>(packet, r.new_year_card_records);
  }
  if (has(dbchar::kQuestRecordEx)) {
    packet.Encode2(static_cast<uint16_t>(quest_records_ex_.size()));
    for (const QuestRecordEx& quest : quest_records_ex_) {
      packet.Encode2(quest.quest_id);
      packet.EncodeStr(quest.value);
    }
  }
  if (has(dbchar::kJournalAvatar)) {
    EncodeRecords<uint16_t>(packet, r.journal_avatars);
  }
  if (has(dbchar::kSignAccountRecord)) {
    EncodeRecords<uint32_t>(packet, r.sign_account_records);
  }
  if (has(dbchar::kWildHunterInfo) &&
      character_stat_.job / 100 == kWildHunterJobGroup) {
    ex_.wild_hunter_info.Encode(packet);
  }
  if (has(dbchar::kZeroInfo) && job::IsZeroJob(character_stat_.job)) {
    zero_info_.Encode(packet);
  }
  if (has(dbchar::kSupplementalQuestComplete)) {
    EncodeRecords<uint16_t>(packet, r.supplemental_quest_completes);
  }
  if (has(dbchar::kShopBuyLimit)) {
    std::vector<uint32_t> npcs;
    for (const BuyLimitData& limit : r.npc_shop_buy_limits) {
      if (!std::ranges::contains(npcs, limit.npc_id)) {
        npcs.push_back(limit.npc_id);
      }
    }
    packet.Encode2(static_cast<uint16_t>(npcs.size()));
    for (const uint32_t npc : npcs) {
      auto items = r.npc_shop_buy_limits |
                   std::views::filter([npc](const BuyLimitData& limit) {
                     return limit.npc_id == npc;
                   });
      packet.Encode2(static_cast<uint16_t>(std::ranges::distance(items)));
      packet.Encode4(npc);
      for (const BuyLimitData& limit : items) {
        limit.Encode(packet);
      }
    }
  }
  if (has(dbchar::kStealMemory)) {
    for (uint8_t job_level = 1; job_level <= kStealMemoryJobLevels;
         ++job_level) {
      for (uint8_t slot = 0; slot < kStealMemorySlots[job_level - 1]; ++slot) {
        const auto found = std::ranges::find_if(
            r.steal_memories, [&](const StealMemory& memory) {
              return memory.job_level == job_level && memory.slot == slot;
            });
        packet.Encode4(static_cast<uint32_t>(
            found != r.steal_memories.end() ? found->skill_id : 0));
      }
    }
  }
  if (has(dbchar::kStealSkill)) {
    for (const SkillId skill_id : kStealSkillIds) {
      const auto found = std::ranges::find(
          r.steal_skills, skill::SkillIdValue(skill_id), &StealSkill::skill_id);
      packet.Encode4(static_cast<uint32_t>(
          found != r.steal_skills.end() ? found->stolen_skill_id : 0));
    }
  }
  if (has(dbchar::kCharacterPotentialSkill)) {
    EncodeRecords<uint16_t>(packet, r.character_potential_skills);
  }
  if (has(dbchar::kSoulCollection)) {
    EncodeRecords<uint16_t>(packet, r.soul_collections);
  }
  EncodeRecords<uint32_t>(packet, r.monster_life_invites);
  packet.Encode1(ex_.monster_life_invite_reward_grade);
  if (has(dbchar::kHonor)) {
    packet.Encode4(static_cast<uint32_t>(ex_.honor_level));
    packet.Encode4(static_cast<uint32_t>(ex_.honor_exp));
  }
  if (has(dbchar::kEntryRecord)) {
    packet.Encode1(kFullRecords);
    std::vector<uint16_t> keys;
    for (const EntryRecord& entry : r.entry_records) {
      if (!std::ranges::contains(keys, entry.key)) {
        keys.push_back(entry.key);
      }
    }
    packet.Encode2(static_cast<uint16_t>(keys.size()));
    for (const uint16_t key : keys) {
      auto entries =
          r.entry_records | std::views::filter([key](const EntryRecord& entry) {
            return entry.key == key;
          });
      packet.Encode2(key);
      packet.Encode2(static_cast<uint16_t>(std::ranges::distance(entries)));
      for (const EntryRecord& entry : entries) {
        packet.Encode4(static_cast<uint32_t>(entry.entry));
        packet.Encode4(static_cast<uint32_t>(entry.value));
      }
    }
  }
  if (has(dbchar::kReturnEffectInfo)) {
    EncodeReturnEffectInfo(packet);
  }
  if (has(dbchar::kDressUpInfo)) {
    ex_.dress_up_info.Encode(packet);
  }
  if (has(dbchar::kRecord3672)) {
    ex_.basic_eff_damage_skin.Encode(packet);
  }
  if (has(dbchar::kCoreInfo)) {
    for (const auto slot_type : kCoreSlotTypes) {
      auto cores = r.cores | std::views::filter([slot_type](const Core& core) {
                     return core.slot_type == std::to_underlying(slot_type);
                   });
      packet.Encode2(static_cast<uint16_t>(std::ranges::distance(cores)));
      for (const Core& core : cores) {
        packet.Encode2(core.slot);
        packet.Encode4(static_cast<uint32_t>(core.core_id));
        packet.Encode4(static_cast<uint32_t>(core.left_count));
      }
    }
  }
  if (has(dbchar::kFarmPotential)) {
    EncodeRecords<uint32_t>(packet, r.farm_monsters);
  }
  if (has(dbchar::kFarmUserInfo)) {
    ex_.farm_user_info.Encode(packet);
    ex_.farm_sub_info.Encode(packet);
  }
  if (has(dbchar::kMemorialCubeInfo)) {
    EncodeMemorialCubeItem(packet);
    if (GetItem(inventory::InventoryType::kHeld,
                inventory::kMemorialCubeItemPosition) != nullptr) {
      packet.Encode4(static_cast<uint32_t>(ex_.memorial_cube_item_id));
      packet.Encode4(static_cast<uint32_t>(ex_.memorial_cube_equip_position));
    }
  }
  if (has(dbchar::kLikePoint)) {
    ex_.like_point.Encode(packet);
  }
  packet.Encode1(ex_.farm_online);
  EncodeRecords<uint32_t>(packet, r.text_equip_infos);
  if (has(dbchar::kVoyage)) {
    ex_.voyage_vessel.Encode(packet);
    EncodeRecords<uint16_t>(packet, r.voyage_licenses);
    EncodeRecords<uint16_t>(packet, r.voyage_records);
  }
  if (has(dbchar::kValue3832)) {
    packet.Encode1(ex_.unknown_3832);
  }
  if (has(dbchar::kLevelUpPresent)) {
    EncodeRecords<uint32_t>(packet, r.level_up_present_coins);
    EncodeRecords<uint32_t>(packet, r.level_up_present_gifts);
  }
  if (has(dbchar::kCoreAura)) {
    ex_.core_aura.Encode(packet);
  }
  if (has(dbchar::kShortRecord3551)) {
    EncodeRecords<uint16_t>(packet, r.unknown_short_map_3551);
  }
  if (has(dbchar::kRedLeafInfo)) {
    ex_.red_leaf_friendship.Encode(packet);
  }
}

// The inverse of Encode (full forms only), used to verify the encoder
void CharacterData::Decode(net::InPacket& packet) {
  const uint64_t flags = packet.Decode8();
  const auto has = [flags](uint64_t flag) { return (flags & flag) != 0; };
  CharacterRecords& r = records_;
  skill_level_bonus_.combat_orders = packet.Decode1();
  ex_.pet_active_skill_cool_time1 = static_cast<int32_t>(packet.Decode4());
  ex_.pet_active_skill_cool_time2 = static_cast<int32_t>(packet.Decode4());
  ex_.pet_active_skill_cool_time3 = static_cast<int32_t>(packet.Decode4());
  skill_level_bonus_.skill_level_bonus = packet.Decode1();
  DecodeRecords<uint8_t>(packet, r.tours);
  Renumber(r.tours);
  DecodeRecords<uint32_t>(packet, r.cool_time_overs);
  if (packet.Decode1() != 0) {
    packet.Decode1();
    for (size_t i = DecodeCount<uint32_t>(packet); i > 0; --i) {
      packet.Decode8();
    }
    for (size_t i = DecodeCount<uint32_t>(packet); i > 0; --i) {
      packet.Decode8();
    }
  }
  if (has(dbchar::kCharacter)) {
    CharacterCard card;
    character_stat_.Decode(packet, card);
    character_card_deck_.cards = card.cards;
    ex_.friend_max = packet.Decode1();
    DecodeOptionalName(packet, account_skills_.linked_character);
    DecodeOptionalName(packet, account_skills_.top_cygnus_character);
    DecodeOptionalName(packet, ex_.parent_character);
  }
  if (has(dbchar::kMoney)) {
    character_stat_.money = static_cast<int64_t>(packet.Decode8());
  }
  if (has(dbchar::kItemSlotConsume) || has(dbchar::kExpConsumeItem)) {
    DecodeRecords<uint32_t>(packet, r.exp_consume_items);
  }
  if (has(dbchar::kItemSlotConsume) || has(dbchar::kPotionPot)) {
    DecodeRecords<uint32_t>(packet, r.potion_pots);
  }
  if (has(dbchar::kMonsterBattle)) {
    DecodeRecords<uint32_t>(packet, r.monster_battle_mobs);
    Renumber(r.monster_battle_mobs);
    ex_.monster_battle_skill_slot.Decode(packet);
    r.monster_battle_skills.clear();
    for (size_t i = DecodeCount<uint32_t>(packet); i > 0 && !packet.failed();
         --i) {
      r.monster_battle_skills.push_back(
          {.seq = static_cast<uint16_t>(r.monster_battle_skills.size()),
           .skill_id = static_cast<int32_t>(packet.Decode4())});
    }
    ex_.monster_battle_ladder_user = packet.Decode1();
    if (ex_.monster_battle_ladder_user != 0) {
      ex_.monster_battle_ladder_info.Decode(packet);
    }
    packet.Decode1();
    packet.Decode1();
  }
  if (has(dbchar::kInventorySize)) {
    for (const inventory::InventoryType type :
         {inventory::InventoryType::kEquip, inventory::InventoryType::kConsume,
          inventory::InventoryType::kInstall, inventory::InventoryType::kEtc,
          inventory::InventoryType::kCash}) {
      mutable_inventory(type).set_slot_count(packet.Decode1());
    }
  }
  if (has(dbchar::kEquipExt)) {
    const uint64_t low = packet.Decode4();
    const uint64_t high = packet.Decode4();
    ex_.equip_ext_expire =
        util::FromFileTime(static_cast<int64_t>((high << 32U) | low));
  }
  if (has(dbchar::kItemSlotEquip)) {
    DecodeEquipBlock(packet);
  }
  if (has(dbchar::kItemSlotInstall)) {
    for (size_t i = 0; i < inventory::kCommerceItemSlotFirst.size(); ++i) {
      DecodeItemList16(packet,
                       mutable_inventory(inventory::InventoryType::kInstall),
                       inventory::kCommerceItemSlotFirst[i],
                       inventory::kCommerceItemSlotLast[i], kSamePosition);
    }
  }
  constexpr std::array<std::pair<inventory::InventoryType, uint64_t>, 4> kTabs =
      {{
          {inventory::InventoryType::kConsume, dbchar::kItemSlotConsume},
          {inventory::InventoryType::kInstall, dbchar::kItemSlotInstall},
          {inventory::InventoryType::kEtc, dbchar::kItemSlotEtc},
          {inventory::InventoryType::kCash, dbchar::kItemSlotCash},
      }};
  for (const auto& [type, flag] : kTabs) {
    if (!has(flag)) {
      continue;
    }
    inventory::Inventory& tab = mutable_inventory(type);
    for (uint8_t position = packet.Decode1(); position != 0 && !packet.failed();
         position = packet.Decode1()) {
      std::optional<item::ItemSlot> item = item::Decode(packet);
      if (item && position <= tab.slot_count()) {
        tab.Put({.position = position, .sn = 0, .item = std::move(*item)});
      }
    }
  }
  r.item_bags.clear();
  if (has(dbchar::kItemSlotInstall)) {
    DecodeBags(packet, inventory::InventoryType::kInstall);
  }
  if (has(dbchar::kItemSlotEtc)) {
    DecodeBags(packet, inventory::InventoryType::kEtc);
  }
  if (has(dbchar::kConsumeItemLimit)) {
    DecodeRecords<uint32_t>(packet, r.consume_item_limits);
  }
  if (has(dbchar::kCashItemCoolTime)) {
    DecodeRecords<uint32_t>(packet, r.cash_item_cool_times);
  }
  if (has(dbchar::kItemPot)) {
    r.item_pot_slots.clear();
    for (uint8_t slot = packet.Decode1(); slot != 0 && !packet.failed();
         slot = packet.Decode1()) {
      ItemPotSlot pot;
      pot.slot = slot;
      pot.Decode(packet);
      r.item_pot_slots.push_back(pot);
    }
  }
  if (has(dbchar::kSkillRecord)) {
    DecodeSkillRecords(packet);
  }
  if (has(dbchar::kSkillCooltime)) {
    DecodeRecords<uint16_t>(packet, r.skill_cooltimes);
  }
  if (has(dbchar::kQuestRecord)) {
    DecodeQuestRecords(packet);
  }
  if (has(dbchar::kQuestComplete)) {
    packet.Decode1();
    quest_complete_.clear();
    for (size_t i = DecodeCount<uint16_t>(packet); i > 0 && !packet.failed();
         --i) {
      QuestComplete quest;
      quest.quest_id = packet.Decode2();
      quest.completed_at = DecodeQuestDate(packet.Decode4());
      quest_complete_.push_back(quest);
    }
    std::ranges::sort(quest_complete_, {}, &QuestComplete::quest_id);
  }
  if (has(dbchar::kMiniGameRecord)) {
    DecodeRecords<uint16_t>(packet, r.mini_game_records);
  }
  if (has(dbchar::kCoupleRecord)) {
    DecodeRecords<uint16_t>(packet, r.couple_records);
    DecodeRecords<uint16_t>(packet, r.friend_records);
    DecodeRecords<uint16_t>(packet, r.marriage_records);
  }
  if (has(dbchar::kMapTransfer)) {
    r.map_transfers.clear();
    for (uint8_t list = 0; list < kMapTransferListCount; ++list) {
      for (uint8_t slot = 0; slot < kMapTransferSizes[list]; ++slot) {
        const uint32_t field_id = packet.Decode4();
        if (field_id != kEmptyMapTransfer) {
          r.map_transfers.push_back(
              {.list = list, .slot = slot, .field_id = field_id});
        }
      }
    }
  }
  if (has(dbchar::kMonsterBookCover)) {
    ex_.monster_book_cover_id = static_cast<int32_t>(packet.Decode4());
  }
  if (has(dbchar::kMonsterBookCard)) {
    packet.Decode1();
    DecodeRecords<uint16_t>(packet, r.monster_book_cards);
  }
  if (has(dbchar::kValue3003)) {
    ex_.monster_book_selected_set_id = static_cast<int32_t>(packet.Decode4());
  }
  if (has(dbchar::kMonsterBookSetActivation)) {
    DecodeRecords<uint16_t>(packet, r.monster_book_activated_sets);
  }
  if (has(dbchar::kFamiliar)) {
    DecodeRecords<uint32_t>(packet, r.familiars);
  }
  if (has(dbchar::kNewYearCard)) {
    DecodeRecords<uint16_t>(packet, r.new_year_card_records);
    Renumber(r.new_year_card_records);
  }
  if (has(dbchar::kQuestRecordEx)) {
    quest_records_ex_.clear();
    for (size_t i = DecodeCount<uint16_t>(packet); i > 0 && !packet.failed();
         --i) {
      QuestRecordEx quest;
      quest.quest_id = packet.Decode2();
      quest.value = std::string(packet.DecodeStr());
      UpsertSorted(quest_records_ex_, std::move(quest));
    }
  }
  if (has(dbchar::kJournalAvatar)) {
    DecodeRecords<uint16_t>(packet, r.journal_avatars);
  }
  if (has(dbchar::kSignAccountRecord)) {
    DecodeRecords<uint32_t>(packet, r.sign_account_records);
  }
  if (has(dbchar::kWildHunterInfo) &&
      character_stat_.job / 100 == kWildHunterJobGroup) {
    ex_.wild_hunter_info.Decode(packet);
  }
  if (has(dbchar::kZeroInfo) && job::IsZeroJob(character_stat_.job)) {
    zero_info_.Decode(packet);
  }
  if (has(dbchar::kSupplementalQuestComplete)) {
    DecodeRecords<uint16_t>(packet, r.supplemental_quest_completes);
  }
  if (has(dbchar::kShopBuyLimit)) {
    r.npc_shop_buy_limits.clear();
    for (size_t npc = DecodeCount<uint16_t>(packet);
         npc > 0 && !packet.failed(); --npc) {
      const size_t items = DecodeCount<uint16_t>(packet);
      const uint32_t npc_id = packet.Decode4();
      if (items == 0 || npc_id == 0) {
        continue;
      }
      for (size_t i = 0; i < items && !packet.failed(); ++i) {
        BuyLimitData limit;
        limit.Decode(packet);
        r.npc_shop_buy_limits.push_back(limit);
      }
    }
  }
  if (has(dbchar::kStealMemory)) {
    r.steal_memories.clear();
    for (uint8_t job_level = 1; job_level <= kStealMemoryJobLevels;
         ++job_level) {
      for (uint8_t slot = 0; slot < kStealMemorySlots[job_level - 1]; ++slot) {
        const auto skill_id = static_cast<int32_t>(packet.Decode4());
        if (skill_id != 0) {
          r.steal_memories.push_back(
              {.job_level = job_level, .slot = slot, .skill_id = skill_id});
        }
      }
    }
  }
  if (has(dbchar::kStealSkill)) {
    r.steal_skills.clear();
    for (const SkillId skill_id : kStealSkillIds) {
      const auto stolen = static_cast<int32_t>(packet.Decode4());
      if (stolen != 0) {
        r.steal_skills.push_back({.skill_id = skill::SkillIdValue(skill_id),
                                  .stolen_skill_id = stolen});
      }
    }
  }
  if (has(dbchar::kCharacterPotentialSkill)) {
    DecodeRecords<uint16_t>(packet, r.character_potential_skills);
  }
  if (has(dbchar::kSoulCollection)) {
    DecodeRecords<uint16_t>(packet, r.soul_collections);
  }
  DecodeRecords<uint32_t>(packet, r.monster_life_invites);
  ex_.monster_life_invite_reward_grade = packet.Decode1();
  if (has(dbchar::kHonor)) {
    ex_.honor_level = static_cast<int32_t>(packet.Decode4());
    ex_.honor_exp = static_cast<int32_t>(packet.Decode4());
  }
  if (has(dbchar::kEntryRecord)) {
    packet.Decode1();
    r.entry_records.clear();
    for (size_t key = DecodeCount<uint16_t>(packet);
         key > 0 && !packet.failed(); --key) {
      const uint16_t record_key = packet.Decode2();
      for (size_t i = DecodeCount<uint16_t>(packet); i > 0 && !packet.failed();
           --i) {
        const auto entry = static_cast<int32_t>(packet.Decode4());
        const auto value = static_cast<int32_t>(packet.Decode4());
        r.entry_records.push_back(
            {.key = record_key, .entry = entry, .value = value});
      }
    }
  }
  if (has(dbchar::kReturnEffectInfo) &&
      DecodeHeldItem(packet, inventory::kReturnEffectItemPosition)) {
    ex_.return_effect_used_item_id = static_cast<int32_t>(packet.Decode4());
  }
  if (has(dbchar::kDressUpInfo)) {
    ex_.dress_up_info.Decode(packet);
  }
  if (has(dbchar::kRecord3672)) {
    ex_.basic_eff_damage_skin.Decode(packet);
  }
  if (has(dbchar::kCoreInfo)) {
    r.cores.clear();
    for (const auto slot_type : kCoreSlotTypes) {
      for (size_t i = DecodeCount<uint16_t>(packet); i > 0 && !packet.failed();
           --i) {
        Core core;
        core.slot_type = std::to_underlying(slot_type);
        core.slot = packet.Decode2();
        core.core_id = static_cast<int32_t>(packet.Decode4());
        core.left_count = static_cast<int32_t>(packet.Decode4());
        r.cores.push_back(core);
      }
    }
  }
  if (has(dbchar::kFarmPotential)) {
    DecodeRecords<uint32_t>(packet, r.farm_monsters);
    Renumber(r.farm_monsters);
  }
  if (has(dbchar::kFarmUserInfo)) {
    ex_.farm_user_info.Decode(packet);
    ex_.farm_sub_info.Decode(packet);
  }
  if (has(dbchar::kMemorialCubeInfo) &&
      DecodeHeldItem(packet, inventory::kMemorialCubeItemPosition)) {
    ex_.memorial_cube_item_id = static_cast<int32_t>(packet.Decode4());
    ex_.memorial_cube_equip_position = static_cast<int32_t>(packet.Decode4());
  }
  if (has(dbchar::kLikePoint)) {
    ex_.like_point.Decode(packet);
  }
  ex_.farm_online = packet.Decode1();
  DecodeRecords<uint32_t>(packet, r.text_equip_infos);
  if (has(dbchar::kVoyage)) {
    ex_.voyage_vessel.Decode(packet);
    DecodeRecords<uint16_t>(packet, r.voyage_licenses);
    Renumber(r.voyage_licenses);
    DecodeRecords<uint16_t>(packet, r.voyage_records);
    Renumber(r.voyage_records);
  }
  if (has(dbchar::kValue3832)) {
    ex_.unknown_3832 = packet.Decode1();
  }
  if (has(dbchar::kLevelUpPresent)) {
    DecodeRecords<uint32_t>(packet, r.level_up_present_coins);
    DecodeRecords<uint32_t>(packet, r.level_up_present_gifts);
  }
  if (has(dbchar::kCoreAura)) {
    ex_.core_aura.Decode(packet);
  }
  if (has(dbchar::kShortRecord3551)) {
    DecodeRecords<uint16_t>(packet, r.unknown_short_map_3551);
  }
  if (has(dbchar::kRedLeafInfo)) {
    ex_.red_leaf_friendship.Decode(packet);
  }
}

}  // namespace lonems::game::character
