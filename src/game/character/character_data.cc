#include "game/character/character_data.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <variant>

#include "db/character_repository.h"
#include "game/character/avatar_data.h"
#include "game/character/avatar_look.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "net/packet.h"

namespace lonems::game::character {

namespace {

// Server encoding of quest_records.state: mQuestRecord or mQuestComplete
enum class QuestState : uint8_t {
  kStarted = 1,
  kCompleted = 2,
};

// Refunds one session may claim. Any more wait for the next load
constexpr size_t kMaxPendingMoneyClaims = 64;

// sub_6CF540: QuestEx 7784 "sw" toggles the elf ear (inverted for Mercedes)
constexpr uint16_t kElfEarQuestId = 7784;
constexpr std::string_view kElfEarKey = "sw";
// sub_6CF820: QuestEx 59300 holds the beast tamer ear and tail
constexpr uint16_t kBeastTamerLookQuestId = 59300;
constexpr std::string_view kBeastTamerEarKey = "bEar";
constexpr std::string_view kBeastTamerTailKey = "bTail";
constexpr std::string_view kBeastTamerEarIdKey = "EarID";
constexpr std::string_view kBeastTamerTailIdKey = "TailID";
// sub_6BEEE0: mixed hair applies only when both colours are 0-7
constexpr uint32_t kMaxMixHairColor = 7;
// sub_6BEEE0: a mixed hair keeps the hair id / 10 and swaps the colour digit
constexpr int32_t kHairColorDivisor = 10;
// sub_6BF4B0 sets nGender 1 on the Zero beta look
constexpr uint8_t kZeroBetaGender = 1;
// sub_6BF4B0 keeps alpha cash pet equips (id / 100000 == 18, not 184-189)
constexpr int32_t kPetEquipCategory = 18;
constexpr int32_t kFirstNonPetEquipGroup = 184;
constexpr int32_t kLastNonPetEquipGroup = 189;
constexpr std::array<size_t, 3> kPetEquipBodyParts = {14, 30, 38};
// sub_6BEEE0: a beta whose weapon or shield is in these groups swaps them
constexpr int32_t kZeroBetaWeaponGroup = 157;
constexpr int32_t kZeroAlphaWeaponGroup = 156;
constexpr int32_t kItemGroupDivisor = 10000;
constexpr int32_t kItemCategoryDivisor = 100000;
// ExtendSP blob: (u8 job level, i32 sp) per SPSet, little endian
constexpr size_t kSpSetBytes = 5;

int32_t ParseInt(const std::string_view text) {
  int32_t value = 0;
  std::from_chars(text.data(), text.data() + text.size(), value);
  return value;
}

template <typename T>
void Store(const std::span<uint8_t> out, const size_t offset, T value) {
  std::memcpy(out.data() + offset, &value, sizeof(T));
}

template <typename T>
T Load(const std::span<const uint8_t> in, const size_t offset) {
  T value{};
  std::memcpy(&value, in.data() + offset, sizeof(T));
  return value;
}

void ApplyMixHair(AvatarLook& look, const uint32_t base, const uint32_t add,
                  const uint32_t prob) {
  if (prob == 0 || base > kMaxMixHairColor || add > kMaxMixHairColor) {
    return;
  }
  look.hair_equip[0] =
      static_cast<int32_t>(base) +
      (kHairColorDivisor * (look.hair_equip[0] / kHairColorDivisor));
  look.mixed_hair_color = static_cast<int32_t>(add);
  look.mix_hair_percent = static_cast<int32_t>(prob);
}

ExtendSp UnpackExtendSp(const std::span<const uint8_t> blob) {
  ExtendSp extend_sp;
  for (size_t offset = 0;
       offset + kSpSetBytes <= blob.size() && extend_sp.count < kMaxSpSets;
       offset += kSpSetBytes) {
    extend_sp.sp_sets[extend_sp.count++] = {
        .job_level = Load<uint8_t>(blob, offset),
        .sp = Load<int32_t>(blob, offset + 1)};
  }
  return extend_sp;
}

db::FixedBytes<db::kExtendSpLength> PackExtendSp(const ExtendSp& extend_sp) {
  db::FixedBytes<db::kExtendSpLength> blob;
  for (size_t i = 0; i < extend_sp.count; ++i) {
    Store(blob.buffer, i * kSpSetBytes, extend_sp.sp_sets[i].job_level);
    Store(blob.buffer, (i * kSpSetBytes) + 1, extend_sp.sp_sets[i].sp);
  }
  blob.size = static_cast<db::BindLength>(extend_sp.count * kSpSetBytes);
  return blob;
}

template <size_t N>
db::FixedString<N> ToFixed(const std::string_view text) {
  db::FixedString<N> fixed;
  const size_t length = std::min(text.size(), N);
  std::ranges::copy(text.substr(0, length), fixed.buffer.begin());
  fixed.size = static_cast<db::BindLength>(length);
  return fixed;
}

item::ItemSlotBase BaseFromRow(const db::Item& row) {
  return {.cash_item_sn = row.cash_item_sn,
          .date_expire = row.date_expire,
          .item_id = row.item_id,
          .bag_index = row.bag_index};
}

item::ItemSlotEquip EquipFromRow(const db::Item& row) {
  item::ItemSlotEquip equip;
  equip.base = BaseFromRow(row);
  equip.sn = row.sn;
  equip.title = row.title;
  equip.equipped_at = row.equipped_at;
  equip.prev_bonus_exp_rate = row.prev_bonus_exp_rate;
  item::ItemSlotEquipBase& stats = equip.item;
  stats.ruc = row.ruc;
  stats.cuc = row.cuc;
  stats.str = row.str;
  stats.dex = row.dex;
  stats.int_ = row.int_;
  stats.luk = row.luk;
  stats.max_hp = row.max_hp;
  stats.max_mp = row.max_mp;
  stats.pad = row.pad;
  stats.mad = row.mad;
  stats.pdd = row.pdd;
  stats.mdd = row.mdd;
  stats.acc = row.acc;
  stats.eva = row.eva;
  stats.craft = row.craft;
  stats.speed = row.speed;
  stats.jump = row.jump;
  stats.attribute = row.attribute;
  stats.level_up_type = row.level_up_type;
  stats.level = row.level;
  stats.exp = row.exp;
  stats.durability = row.durability;
  stats.iuc = row.iuc;
  stats.pvp_damage = row.pvp_damage;
  stats.reduce_req = row.reduce_req;
  stats.special_attribute = row.special_attribute;
  stats.durability_max = row.durability_max;
  stats.inc_req = row.inc_req;
  stats.growth_enchant = row.growth_enchant;
  stats.ps_enchant = row.ps_enchant;
  stats.bdr = row.bdr;
  stats.imdr = row.imdr;
  stats.dam_r = row.dam_r;
  stats.stat_r = row.stat_r;
  stats.cuttable = row.cuttable;
  stats.ex_grade_option = row.ex_grade_option;
  stats.item_state = row.item_state;
  item::ItemSlotEquipOpt& option = equip.option;
  option.grade = row.grade;
  option.chuc = row.chuc;
  option.options = {row.option1, row.option2, row.option3, row.option4,
                    row.option5, row.option6, row.option7};
  option.socket_state = row.socket_state;
  option.sockets = {row.socket1, row.socket2, row.socket3};
  option.soul_option_id = row.soul_option_id;
  option.soul_socket_id = row.soul_socket_id;
  option.soul_option = row.soul_option;
  equip.set_cash_item_option({
      .cash_item_sn = row.cash_option_sn,
      .expire_date = row.cash_option_expire,
      .grade = row.cash_option_grade,
      .options = {row.cash_option1, row.cash_option2, row.cash_option3}});
  return equip;
}

item::ItemSlotBundle BundleFromRow(const db::Item& row) {
  item::ItemSlotBundle bundle;
  bundle.base = BaseFromRow(row);
  bundle.sn = row.sn;
  bundle.title.assign(row.title.view());
  bundle.number = row.number;
  bundle.attribute = row.attribute;
  return bundle;
}

item::ItemSlotPet PetFromRow(const db::Item& row) {
  item::ItemSlotPet pet;
  pet.base = BaseFromRow(row);
  pet.pet_name = row.pet_name;
  pet.level = row.pet_level;
  pet.tameness = row.tameness;
  pet.repleteness = row.repleteness;
  pet.date_dead = row.date_dead;
  pet.pet_attribute = row.pet_attribute;
  pet.pet_skill = row.pet_skill;
  pet.remain_life = row.remain_life;
  pet.attribute = row.attribute;
  pet.active_state = row.active_state;
  pet.auto_buff_skill = row.auto_buff_skill;
  pet.pet_hue = row.pet_hue;
  pet.giant_rate = row.giant_rate;
  return pet;
}

item::ItemSlot ItemFromRow(const db::Item& row) {
  switch (static_cast<item::ItemSlotType>(row.item_slot_type)) {
    case item::ItemSlotType::kBundle:
      return BundleFromRow(row);
    case item::ItemSlotType::kPet:
      return PetFromRow(row);
    case item::ItemSlotType::kEquip:
      break;
  }
  return EquipFromRow(row);
}

void BaseToRow(const item::ItemSlotBase& base, db::Item& row) {
  row.item_id = base.item_id;
  row.cash_item_sn = base.cash_item_sn;
  row.date_expire = base.date_expire;
  row.bag_index = base.bag_index;
}

void EquipToRow(const item::ItemSlotEquip& equip, db::Item& row) {
  BaseToRow(equip.base, row);
  row.title = equip.title;
  row.equipped_at = equip.equipped_at;
  row.prev_bonus_exp_rate = equip.prev_bonus_exp_rate;
  const item::ItemSlotEquipBase& stats = equip.item;
  row.ruc = stats.ruc;
  row.cuc = stats.cuc;
  row.str = stats.str;
  row.dex = stats.dex;
  row.int_ = stats.int_;
  row.luk = stats.luk;
  row.max_hp = stats.max_hp;
  row.max_mp = stats.max_mp;
  row.pad = stats.pad;
  row.mad = stats.mad;
  row.pdd = stats.pdd;
  row.mdd = stats.mdd;
  row.acc = stats.acc;
  row.eva = stats.eva;
  row.craft = stats.craft;
  row.speed = stats.speed;
  row.jump = stats.jump;
  row.attribute = stats.attribute;
  row.level_up_type = stats.level_up_type;
  row.level = stats.level;
  row.exp = stats.exp;
  row.durability = stats.durability;
  row.iuc = stats.iuc;
  row.pvp_damage = stats.pvp_damage;
  row.reduce_req = stats.reduce_req;
  row.special_attribute = stats.special_attribute;
  row.durability_max = stats.durability_max;
  row.inc_req = stats.inc_req;
  row.growth_enchant = stats.growth_enchant;
  row.ps_enchant = stats.ps_enchant;
  row.bdr = stats.bdr;
  row.imdr = stats.imdr;
  row.dam_r = stats.dam_r;
  row.stat_r = stats.stat_r;
  row.cuttable = stats.cuttable;
  row.ex_grade_option = stats.ex_grade_option;
  row.item_state = stats.item_state;
  const item::ItemSlotEquipOpt& option = equip.option;
  row.grade = option.grade;
  row.chuc = option.chuc;
  row.option1 = option.options[0];
  row.option2 = option.options[1];
  row.option3 = option.options[2];
  row.option4 = option.options[3];
  row.option5 = option.options[4];
  row.option6 = option.options[5];
  row.option7 = option.options[6];
  row.socket_state = option.socket_state;
  row.socket1 = option.sockets[0];
  row.socket2 = option.sockets[1];
  row.socket3 = option.sockets[2];
  row.soul_option_id = option.soul_option_id;
  row.soul_socket_id = option.soul_socket_id;
  row.soul_option = option.soul_option;
  const item::CashItemOption& cash_option = equip.cash_item_option();
  row.cash_option_sn = cash_option.cash_item_sn;
  row.cash_option_expire = cash_option.expire_date;
  row.cash_option_grade = cash_option.grade;
  row.cash_option1 = cash_option.options[0];
  row.cash_option2 = cash_option.options[1];
  row.cash_option3 = cash_option.options[2];
}

void BundleToRow(const item::ItemSlotBundle& bundle, db::Item& row) {
  BaseToRow(bundle.base, row);
  row.number = bundle.number;
  row.title = ToFixed<db::kItemTitleLength>(bundle.title.view());
  row.attribute = bundle.attribute;
}

void PetToRow(const item::ItemSlotPet& pet, db::Item& row) {
  BaseToRow(pet.base, row);
  row.pet_name = pet.pet_name;
  row.pet_level = pet.level;
  row.tameness = pet.tameness;
  row.repleteness = pet.repleteness;
  row.date_dead = pet.date_dead;
  row.pet_attribute = pet.pet_attribute;
  row.pet_skill = pet.pet_skill;
  row.remain_life = pet.remain_life;
  row.attribute = pet.attribute;
  row.active_state = pet.active_state;
  row.auto_buff_skill = pet.auto_buff_skill;
  row.pet_hue = pet.pet_hue;
  row.giant_rate = pet.giant_rate;
}

db::Item ItemToRow(const uint32_t character_id,
                   const inventory::InventoryType type,
                   const inventory::InventoryItem& entry) {
  db::Item row;
  row.sn = entry.sn;
  row.character_id = character_id;
  row.inventory_type = static_cast<uint8_t>(type);
  row.position = entry.position;
  row.item_slot_type = static_cast<uint8_t>(item::Type(entry.item));
  if (const auto* equip = item::GetEquip(entry.item)) {
    EquipToRow(*equip, row);
  } else if (const auto* bundle = item::GetBundle(entry.item)) {
    BundleToRow(*bundle, row);
  } else {
    PetToRow(*item::GetPet(entry.item), row);
  }
  return row;
}

CharacterStat StatFromRow(const db::Character& row) {
  CharacterStat stat;
  stat.character_id = row.id;
  stat.character_name = std::string(row.name.view());
  stat.gender = row.gender;
  stat.skin = row.skin;
  stat.face = row.face;
  stat.hair = row.hair;
  stat.mix_base_hair_color = row.mix_base_hair_color;
  stat.mix_add_hair_color = row.mix_add_hair_color;
  stat.mix_hair_base_prob = row.mix_hair_base_prob;
  stat.level = row.level;
  stat.job = row.job;
  stat.str = row.str;
  stat.dex = row.dex;
  stat.int_ = row.int_;
  stat.luk = row.luk;
  stat.hp = row.hp;
  stat.max_hp = row.max_hp;
  stat.mp = row.mp;
  stat.max_mp = row.max_mp;
  stat.ap = row.ap;
  stat.sp = row.sp;
  stat.extend_sp = UnpackExtendSp(row.extend_sp.view());
  stat.exp = row.exp;
  stat.pop = row.pop;
  stat.money = row.money;
  stat.wp = row.wp;
  stat.temp_exp = row.temp_exp;
  stat.pos_map = row.field_id;
  stat.portal = row.portal;
  stat.unknown_258 = row.unknown_258;
  stat.sub_job = row.sub_job;
  stat.def_face_acc = row.def_face_acc;
  stat.fatigue = row.fatigue;
  stat.last_fatigue_update_time = row.last_fatigue_update_time;
  stat.charisma_exp = row.charisma_exp;
  stat.insight_exp = row.insight_exp;
  stat.will_exp = row.will_exp;
  stat.craft_exp = row.craft_exp;
  stat.sense_exp = row.sense_exp;
  stat.charm_exp = row.charm_exp;
  stat.day_limit = {
      .charisma = row.day_limit_charisma,
      .insight = row.day_limit_insight,
      .will = row.day_limit_will,
      .craft = row.day_limit_craft,
      .sense = row.day_limit_sense,
      .charm = row.day_limit_charm,
      .charm_by_cash_pr = row.day_limit_charm_by_cash_pr,
      .last_update_charm_by_cash_pr = row.day_limit_charm_by_cash_pr_at};
  stat.pvp_exp = row.pvp_exp;
  stat.pvp_grade = row.pvp_grade;
  stat.pvp_point = row.pvp_point;
  stat.pvp_mode_level = row.pvp_mode_level;
  stat.pvp_mode_type = row.pvp_mode_type;
  stat.event_point = row.event_point;
  stat.alba_activity_id = row.alba_activity_id;
  stat.alba_start_time = row.alba_start_time;
  stat.alba_duration = row.alba_duration;
  stat.alba_special_reward = row.alba_special_reward != 0;
  return stat;
}

void StatToRow(const CharacterStat& stat, db::Character& row) {
  row.id = stat.character_id;
  row.name = ToFixed<db::kCharacterNameLength>(stat.character_name);
  row.gender = stat.gender;
  row.skin = stat.skin;
  row.face = stat.face;
  row.hair = stat.hair;
  row.mix_base_hair_color = stat.mix_base_hair_color;
  row.mix_add_hair_color = stat.mix_add_hair_color;
  row.mix_hair_base_prob = stat.mix_hair_base_prob;
  row.level = stat.level;
  row.job = stat.job;
  row.str = stat.str;
  row.dex = stat.dex;
  row.int_ = stat.int_;
  row.luk = stat.luk;
  row.hp = stat.hp;
  row.max_hp = stat.max_hp;
  row.mp = stat.mp;
  row.max_mp = stat.max_mp;
  row.ap = stat.ap;
  row.sp = stat.sp;
  row.extend_sp = PackExtendSp(stat.extend_sp);
  row.exp = stat.exp;
  row.pop = stat.pop;
  row.money = stat.money;
  row.wp = stat.wp;
  row.temp_exp = stat.temp_exp;
  row.field_id = stat.pos_map;
  row.portal = stat.portal;
  row.unknown_258 = stat.unknown_258;
  row.sub_job = stat.sub_job;
  row.def_face_acc = stat.def_face_acc;
  row.fatigue = stat.fatigue;
  row.last_fatigue_update_time = stat.last_fatigue_update_time;
  row.charisma_exp = stat.charisma_exp;
  row.insight_exp = stat.insight_exp;
  row.will_exp = stat.will_exp;
  row.craft_exp = stat.craft_exp;
  row.sense_exp = stat.sense_exp;
  row.charm_exp = stat.charm_exp;
  row.day_limit_charisma = stat.day_limit.charisma;
  row.day_limit_insight = stat.day_limit.insight;
  row.day_limit_will = stat.day_limit.will;
  row.day_limit_craft = stat.day_limit.craft;
  row.day_limit_sense = stat.day_limit.sense;
  row.day_limit_charm = stat.day_limit.charm;
  row.day_limit_charm_by_cash_pr = stat.day_limit.charm_by_cash_pr;
  row.day_limit_charm_by_cash_pr_at =
      stat.day_limit.last_update_charm_by_cash_pr;
  row.pvp_exp = stat.pvp_exp;
  row.pvp_grade = stat.pvp_grade;
  row.pvp_point = stat.pvp_point;
  row.pvp_mode_level = stat.pvp_mode_level;
  row.pvp_mode_type = stat.pvp_mode_type;
  row.event_point = stat.event_point;
  row.alba_activity_id = stat.alba_activity_id;
  row.alba_start_time = stat.alba_start_time;
  row.alba_duration = stat.alba_duration;
  row.alba_special_reward = stat.alba_special_reward ? 1 : 0;
}

}  // namespace

db::Item MakeItemRow(const uint32_t character_id,
                     const inventory::InventoryType type,
                     const inventory::InventoryItem& entry) {
  return ItemToRow(character_id, type, entry);
}

inventory::InventoryItem MakeInventoryItem(const db::Item& row) {
  return {.position = row.position, .sn = row.sn, .item = ItemFromRow(row)};
}

void Rank::Encode(net::OutPacket& packet) const {
  packet.Encode4(static_cast<uint32_t>(tot_rank));
  packet.Encode4(static_cast<uint32_t>(tot_rank_gap));
  packet.Encode4(static_cast<uint32_t>(world_rank));
  packet.Encode4(static_cast<uint32_t>(world_rank_gap));
}

CharacterData CharacterData::FromRows(
    const db::Character& character, const std::span<const db::Item> items,
    const std::span<const db::SkillRecord> skill_records,
    const std::span<const db::QuestRecord> quest_records,
    const std::span<const db::QuestRecordEx> quest_records_ex,
    const int64_t account_last_logout) {
  CharacterData data;
  data.character_stat_ = StatFromRow(character);
  data.character_stat_.account_last_logout = account_last_logout;
  data.account_id_ = character.account_id;
  data.world_id_ = character.world_id;
  data.mutable_inventory(inventory::InventoryType::kEquip)
      .set_slot_count(character.equip_slot_count);
  data.mutable_inventory(inventory::InventoryType::kConsume)
      .set_slot_count(character.consume_slot_count);
  data.mutable_inventory(inventory::InventoryType::kInstall)
      .set_slot_count(character.install_slot_count);
  data.mutable_inventory(inventory::InventoryType::kEtc)
      .set_slot_count(character.etc_slot_count);
  data.mutable_inventory(inventory::InventoryType::kCash)
      .set_slot_count(character.cash_slot_count);
  std::array<size_t, inventory::kInventoryTypeCount> item_counts{};
  for (const db::Item& row : items) {
    if (row.inventory_type < inventory::kInventoryTypeCount) {
      ++item_counts[row.inventory_type];
    }
  }
  for (size_t type = 0; type < inventory::kInventoryTypeCount; ++type) {
    data.inventories_[type].Reserve(item_counts[type]);
  }
  size_t quest_started_count = 0;
  size_t quest_complete_count = 0;
  for (const db::QuestRecord& row : quest_records) {
    if (row.state == static_cast<uint8_t>(QuestState::kCompleted)) {
      ++quest_complete_count;
    } else {
      ++quest_started_count;
    }
  }
  data.skill_records_.reserve(skill_records.size());
  data.quest_records_.reserve(quest_started_count);
  data.quest_complete_.reserve(quest_complete_count);
  data.quest_records_ex_.reserve(quest_records_ex.size());
  for (const db::Item& row : items) {
    if (row.inventory_type >= inventory::kInventoryTypeCount) {
      continue;
    }
    data.inventories_[row.inventory_type].Put(
        {.position = row.position, .sn = row.sn, .item = ItemFromRow(row)});
  }
  for (const db::SkillRecord& row : skill_records) {
    data.skill_records_.push_back({.skill_id = row.skill_id,
                                   .level = row.level,
                                   .master_level = row.master_level,
                                   .date_expire = row.date_expire});
  }
  std::ranges::sort(data.skill_records_, {}, &SkillRecord::skill_id);
  for (const db::QuestRecord& row : quest_records) {
    if (row.state == static_cast<uint8_t>(QuestState::kCompleted)) {
      UpsertSorted(
          data.quest_complete_,
          QuestComplete{.quest_id = row.quest_id,
                        .completed_at = row.date_complete});
    } else {
      UpsertSorted(data.quest_records_,
                   QuestRecord{.quest_id = row.quest_id,
                               .value = row.value.view()});
    }
  }
  for (const db::QuestRecordEx& row : quest_records_ex) {
    UpsertSorted(data.quest_records_ex_,
                 QuestRecordEx{.quest_id = row.quest_id,
                               .value = row.value.view()});
  }
  data.SetZeroInfo({.is_beta = character.zero_is_beta != 0,
                    .zero_link_cash_part = character.zero_link_cash_part,
                    .sub_hp = character.zero_sub_hp,
                    .sub_mp = character.zero_sub_mp,
                    .sub_skin = character.zero_sub_skin,
                    .sub_hair = character.zero_sub_hair,
                    .sub_face = character.zero_sub_face,
                    .sub_max_hp = character.zero_sub_max_hp,
                    .sub_max_mp = character.zero_sub_max_mp,
                    .mix_base_hair_color = character.zero_mix_base_hair_color,
                    .mix_add_hair_color = character.zero_mix_add_hair_color,
                    .mix_hair_base_prob = character.zero_mix_hair_base_prob});
  data.rank_ = {.tot_rank = character.tot_rank,
                .tot_rank_gap = character.tot_rank_gap,
                .world_rank = character.world_rank,
                .world_rank_gap = character.world_rank_gap};
  data.on_family_ = character.on_family != 0;
  data.reserved_delete_at_ = character.reserved_delete_at;
  data.created_at_ = character.created_at;
  data.save_seq_ = character.save_seq;
  return data;
}

db::CharacterRows CharacterData::ToRows(const uint64_t save_seq) const {
  db::CharacterRows rows;
  db::Character& row = rows.character;
  StatToRow(character_stat_, row);
  row.account_id = account_id_;
  row.world_id = world_id_;
  row.equip_slot_count =
      inventory(inventory::InventoryType::kEquip).slot_count();
  row.consume_slot_count =
      inventory(inventory::InventoryType::kConsume).slot_count();
  row.install_slot_count =
      inventory(inventory::InventoryType::kInstall).slot_count();
  row.etc_slot_count = inventory(inventory::InventoryType::kEtc).slot_count();
  row.cash_slot_count = inventory(inventory::InventoryType::kCash).slot_count();
  const ZeroInfo& zero = zero_info();
  row.zero_is_beta = zero.is_beta ? 1 : 0;
  row.zero_link_cash_part = zero.zero_link_cash_part;
  row.zero_sub_hp = zero.sub_hp;
  row.zero_sub_mp = zero.sub_mp;
  row.zero_sub_skin = zero.sub_skin;
  row.zero_sub_hair = zero.sub_hair;
  row.zero_sub_face = zero.sub_face;
  row.zero_sub_max_hp = zero.sub_max_hp;
  row.zero_sub_max_mp = zero.sub_max_mp;
  row.zero_mix_base_hair_color = zero.mix_base_hair_color;
  row.zero_mix_add_hair_color = zero.mix_add_hair_color;
  row.zero_mix_hair_base_prob = zero.mix_hair_base_prob;
  row.on_family = on_family_ ? 1 : 0;
  row.tot_rank = rank_.tot_rank;
  row.tot_rank_gap = rank_.tot_rank_gap;
  row.world_rank = rank_.world_rank;
  row.world_rank_gap = rank_.world_rank_gap;
  row.reserved_delete_at = reserved_delete_at_;
  row.created_at = created_at_;
  row.save_seq = save_seq;
  size_t item_count = 0;
  for (const inventory::Inventory& inventory : inventories_) {
    item_count += inventory.size();
  }
  rows.items.reserve(item_count);
  rows.skill_records.reserve(skill_records_.size());
  rows.quest_records.reserve(quest_records_.size() + quest_complete_.size());
  rows.quest_records_ex.reserve(quest_records_ex_.size());
  for (size_t type = 0; type < inventory::kInventoryTypeCount; ++type) {
    inventories_[type].ForEachItem([&](const inventory::InventoryItem& entry) {
      rows.items.push_back(
          ItemToRow(id(), static_cast<inventory::InventoryType>(type), entry));
    });
  }
  for (const SkillRecord& skill : skill_records_) {
    rows.skill_records.push_back({.character_id = id(),
                                  .skill_id = skill.skill_id,
                                  .level = skill.level,
                                  .master_level = skill.master_level,
                                  .date_expire = skill.date_expire});
  }
  for (const QuestRecord& quest : quest_records_) {
    rows.quest_records.push_back(
        {.character_id = id(),
         .quest_id = quest.quest_id,
         .state = static_cast<uint8_t>(QuestState::kStarted),
         .value = ToFixed<db::kQuestValueLength>(quest.value),
         .date_complete = 0});
  }
  for (const QuestComplete& quest : quest_complete_) {
    rows.quest_records.push_back(
        {.character_id = id(),
         .quest_id = quest.quest_id,
         .state = static_cast<uint8_t>(QuestState::kCompleted),
         .value = {},
         .date_complete = quest.completed_at});
  }
  for (const QuestRecordEx& quest : quest_records_ex_) {
    rows.quest_records_ex.push_back(
        {.character_id = id(),
         .quest_id = quest.quest_id,
         .value = ToFixed<db::kQuestValueLength>(quest.value)});
  }
  if (ex_) {
    rows.ex = *ex_;
  }
  if (records_) {
    rows.records = *records_;
    RenumberRecords(rows.records);
  }
  rows.claimed_pending_money.assign(pending_money_claims_.begin(),
                                    pending_money_claims_.end());
  rows.db_populated_mask = db_populated_mask_ | ComputeDbPopulatedMask();
  return rows;
}

const ZeroInfo& CharacterData::zero_info() const {
  if (zero_info_) {
    return *zero_info_;
  }
  static constexpr ZeroInfo kDefaultZeroInfo{};
  static constexpr ZeroInfo kZeroedZeroInfo{.sub_hair = 0, .sub_face = 0};
  return zero_info_zeroed_ ? kZeroedZeroInfo : kDefaultZeroInfo;
}

ZeroInfo& CharacterData::mutable_zero_info() {
  if (!zero_info_) {
    zero_info_ = zero_info_zeroed_ ? ZeroInfo{.sub_hair = 0, .sub_face = 0}
                                   : ZeroInfo{};
    zero_info_zeroed_ = false;
  }
  return zero_info_.GetOrCreate();
}

void CharacterData::SetZeroInfo(const ZeroInfo& info) {
  static constexpr ZeroInfo kDefaultZeroInfo{};
  static constexpr ZeroInfo kZeroedZeroInfo{.sub_hair = 0, .sub_face = 0};
  if (info == kDefaultZeroInfo) {
    zero_info_.reset();
    zero_info_zeroed_ = false;
    return;
  }
  if (info == kZeroedZeroInfo) {
    zero_info_.reset();
    zero_info_zeroed_ = true;
    return;
  }
  zero_info_zeroed_ = false;
  zero_info_ = info;
}

const CharacterDataEx& CharacterData::ex() const {
  static const CharacterDataEx kEmpty{};
  return ex_ ? *ex_ : kEmpty;
}

const CharacterRecords& CharacterData::records() const {
  static const CharacterRecords kEmpty{};
  return records_ ? *records_ : kEmpty;
}

const CharacterCardDeck& CharacterData::character_card_deck() const {
  static constexpr CharacterCardDeck kEmpty{};
  return character_card_deck_ ? *character_card_deck_ : kEmpty;
}

void CharacterData::set_character_card_deck(const CharacterCardDeck& deck) {
  const bool any = std::ranges::any_of(deck.cards, [](const auto& card) {
    return card.character_id != 0 || card.level != 0 || card.job != 0;
  });
  if (!any) {
    character_card_deck_.reset();
    return;
  }
  character_card_deck_ = deck;
}

const SkillLevelBonus& CharacterData::skill_level_bonus() const {
  static const SkillLevelBonus kEmpty{};
  return skill_level_bonus_ ? *skill_level_bonus_ : kEmpty;
}

const AccountSkills& CharacterData::account_skills() const {
  static const AccountSkills kEmpty{};
  return account_skills_ ? *account_skills_ : kEmpty;
}

void CharacterData::set_account_skills(AccountSkills skills) {
  if (skills.Empty()) {
    account_skills_.reset();
    return;
  }
  account_skills_ = std::move(skills);
}

uint64_t CharacterData::ComputeDbPopulatedMask() const noexcept {
  using db::populated_bit::Bit;
  using db::populated_bit::Index;
  uint64_t mask = 0;
  for (const inventory::Inventory& inventory : inventories_) {
    if (inventory.size() != 0) {
      mask |= Bit(Index::kItems);
      break;
    }
  }
  if (!skill_records_.empty()) {
    mask |= Bit(Index::kSkillRecords);
  }
  if (!quest_records_.empty() || !quest_complete_.empty()) {
    mask |= Bit(Index::kQuestRecords);
  }
  if (!quest_records_ex_.empty()) {
    mask |= Bit(Index::kQuestRecordsEx);
  }
  if (records_) {
    const CharacterRecords& rec = *records_;
#define LONEMS_RECORD_POPULATED_BIT(Type, member, ...) \
  if (!rec.member.empty()) {                           \
    mask |= Bit(Index::k##Type);                       \
  }
    LONEMS_CHARACTER_RECORD_TABLES(LONEMS_RECORD_POPULATED_BIT)
#undef LONEMS_RECORD_POPULATED_BIT
  }
  return mask;
}

bool CharacterData::AddPendingMoneyClaim(const uint64_t request_id) {
  if (pending_money_claims_.size() >= kMaxPendingMoneyClaims ||
      std::ranges::contains(pending_money_claims_, request_id)) {
    return false;
  }
  pending_money_claims_.push_back(request_id);
  return true;
}

const item::ItemSlot* CharacterData::GetItem(
    const inventory::InventoryType type, const int16_t position) const {
  const inventory::InventoryItem* entry = inventory(type).Find(position);
  return entry != nullptr ? &entry->item : nullptr;
}

// CharacterData::GetQuestEx 0x6CEAF0: "key=value" pairs split by semicolons
std::string_view CharacterData::GetQuestEx(const uint16_t quest_id,
                                           const std::string_view key) const {
  const QuestRecordEx* found = FindSorted(quest_records_ex_, quest_id);
  if (found == nullptr) {
    return {};
  }
  std::string_view rest = found->value;
  while (!rest.empty()) {
    const size_t end = rest.find(';');
    const std::string_view pair = rest.substr(0, end);
    const size_t equals = pair.find('=');
    if (equals != std::string_view::npos && pair.substr(0, equals) == key) {
      return pair.substr(equals + 1);
    }
    rest = end == std::string_view::npos ? std::string_view{}
                                         : rest.substr(end + 1);
  }
  return {};
}

std::string_view CharacterData::GetQuest(const uint16_t quest_id) const {
  const QuestRecord* found = FindSorted(quest_records_, quest_id);
  return found != nullptr ? std::string_view(found->value) : std::string_view{};
}

// quest_records is keyed by quest, so a quest cannot also stay completed
void CharacterData::SetQuest(const uint16_t quest_id,
                             const std::string_view value) {
  RemoveQuestComplete(quest_id);
  UpsertSorted(quest_records_, QuestRecord{.quest_id = quest_id, .value = value});
}

bool CharacterData::RemoveQuest(const uint16_t quest_id) {
  const std::span<const QuestRecord> view = quest_records_.span();
  const auto found =
      std::ranges::lower_bound(view, quest_id, {}, &QuestRecord::quest_id);
  if (found == view.end() || found->quest_id != quest_id) {
    return false;
  }
  const ptrdiff_t offset = found - view.begin();
  quest_records_.erase(std::as_const(quest_records_).begin() + offset);
  return true;
}

const QuestComplete* CharacterData::GetQuestComplete(
    const uint16_t quest_id) const {
  return FindSorted(quest_complete_, quest_id);
}

bool CharacterData::HasQuestCompleted(const uint16_t quest_id) const {
  return GetQuestComplete(quest_id) != nullptr;
}

// sub_6CFC60 keeps one completion time per quest
void CharacterData::SetQuestComplete(const uint16_t quest_id,
                                     const int64_t completed_at) {
  RemoveQuest(quest_id);
  UpsertSorted(quest_complete_,
               QuestComplete{.quest_id = quest_id, .completed_at = completed_at});
}

bool CharacterData::RemoveQuestComplete(const uint16_t quest_id) {
  const std::span<const QuestComplete> view = quest_complete_.span();
  const auto found =
      std::ranges::lower_bound(view, quest_id, {}, &QuestComplete::quest_id);
  if (found == view.end() || found->quest_id != quest_id) {
    return false;
  }
  const ptrdiff_t offset = found - view.begin();
  quest_complete_.erase(std::as_const(quest_complete_).begin() + offset);
  return true;
}

std::string_view CharacterData::SetQuestEx(const uint16_t quest_id,
                                           const std::string_view key,
                                           const std::string_view value) {
  const QuestRecordEx* found = FindSorted(quest_records_ex_, quest_id);
  const std::string_view old =
      found != nullptr ? std::string_view(found->value) : std::string_view{};
  std::string next;
  next.reserve(old.size() + key.size() + value.size() + 2);
  bool replaced = false;
  std::string_view rest = old;
  while (!rest.empty()) {
    const size_t end = rest.find(';');
    const std::string_view pair = rest.substr(0, end);
    rest = end == std::string_view::npos ? std::string_view{}
                                         : rest.substr(end + 1);
    if (pair.empty()) {
      continue;
    }
    if (!next.empty()) {
      next.push_back(';');
    }
    const size_t equals = pair.find('=');
    if (!replaced && equals != std::string_view::npos &&
        pair.substr(0, equals) == key) {
      next.append(key).append("=").append(value);
      replaced = true;
      continue;
    }
    next.append(pair);
  }
  if (!replaced) {
    if (!next.empty()) {
      next.push_back(';');
    }
    next.append(key).append("=").append(value);
  }
  UpsertSorted(quest_records_ex_,
               QuestRecordEx{.quest_id = quest_id,
                             .value = std::string_view(next)});
  return FindSorted(quest_records_ex_, quest_id)->value;
}

std::string_view CharacterData::GetQuestExValue(const uint16_t quest_id) const {
  const QuestRecordEx* found = FindSorted(quest_records_ex_, quest_id);
  return found != nullptr ? std::string_view(found->value) : std::string_view{};
}

const SkillRecord* CharacterData::GetSkillRecord(const int32_t skill_id) const {
  const auto* const found = std::ranges::lower_bound(skill_records_, skill_id,
                                                     {}, &SkillRecord::skill_id);
  if (found != skill_records_.end() && found->skill_id == skill_id) {
    return found;
  }
  const std::span<const SkillRecord> given_records = account_skill_records();
  const auto given = std::ranges::lower_bound(given_records, skill_id, {},
                                              &SkillRecord::skill_id);
  return given != given_records.end() && given->skill_id == skill_id ? &*given
                                                                     : nullptr;
}

void CharacterData::SetSkillRecord(const SkillRecord& record) {
  const std::span<const SkillRecord> view = skill_records_.span();
  if (view.empty() || view.back().skill_id < record.skill_id) {
    skill_records_.push_back(record);
    return;
  }
  const auto found = std::ranges::lower_bound(view, record.skill_id, {},
                                              &SkillRecord::skill_id);
  const auto index = static_cast<size_t>(found - view.begin());
  if (index < view.size() && view[index].skill_id == record.skill_id) {
    skill_records_[index] = record;
    return;
  }
  skill_records_.insert(std::as_const(skill_records_).begin() + index, record);
}

bool CharacterData::RemoveSkillRecord(const int32_t skill_id) {
  const std::span<const SkillRecord> view = skill_records_.span();
  const auto found =
      std::ranges::lower_bound(view, skill_id, {}, &SkillRecord::skill_id);
  if (found == view.end() || found->skill_id != skill_id) {
    return false;
  }
  const ptrdiff_t offset = found - view.begin();
  skill_records_.erase(std::as_const(skill_records_).begin() + offset);
  return true;
}

CharacterData::EquippedItem CharacterData::Equipped(
    const int16_t position) const {
  const item::ItemSlot* slot =
      GetItem(inventory::InventoryType::kEquip, position);
  if (slot == nullptr) {
    return {};
  }
  const auto* equip = item::GetEquip(*slot);
  const int32_t item_id = item::Base(*slot).item_id;
  return {.item_id = item_id,
          .look_item_id = equip != nullptr ? equip->LookItemId() : item_id};
}

CharacterData::BodyPartItems CharacterData::EquippedBodyParts(
    const int16_t offset) const {
  BodyPartItems items{};
  for (size_t part = 1; part < items.size(); ++part) {
    items[part] = Equipped(static_cast<int16_t>(-(offset + part)));
  }
  return items;
}

// sub_6BEEE0: AvatarLook::LoadFromCharacterData for one equip set
AvatarLook CharacterData::LoadLook(const BodyPartItems& cash,
                                   const bool zero_beta) const {
  const CharacterStat& stat = character_stat_;
  const BodyPartItems normal = EquippedBodyParts(0);
  AvatarLook look;
  look.gender = stat.gender;
  look.skin = stat.skin;
  look.face = stat.face;
  look.job = stat.job;
  look.hair_equip[0] = stat.hair;
  look.is_zero_beta_look = zero_beta;
  if (!zero_beta) {
    ApplyMixHair(look, stat.mix_base_hair_color, stat.mix_add_hair_color,
                 stat.mix_hair_base_prob);
  }
  for (size_t part = 1; part < kBodyPartCount; ++part) {
    const int32_t cash_item =
        part != kWeaponBodyPart ? cash[part].look_item_id : 0;
    look.hair_equip[part] =
        cash_item != 0 ? cash_item : normal[part].look_item_id;
    look.unseen_equip[part] =
        normal[part].item_id != 0 && cash_item != 0 ? normal[part].item_id : 0;
  }
  for (size_t i = 0; i < kTotemCount; ++i) {
    look.totem_equip[i] =
        Equipped(static_cast<int16_t>(-(inventory::kTotemFirst + i))).item_id;
  }
  look.weapon_sticker_id = cash[kWeaponBodyPart].item_id;
  look.weapon_id = normal[kWeaponBodyPart].item_id;
  look.sub_weapon_id = normal[kSubWeaponBodyPart].item_id;
  const bool elf_ear = ParseInt(GetQuestEx(kElfEarQuestId, kElfEarKey)) != 0;
  look.draw_elf_ear = job::IsMercedesJob(look.job) ? !elf_ear : elf_ear;
  if (job::IsDemonJob(look.job)) {
    look.demon_slayer_def_face_acc = stat.def_face_acc;
  } else if (job::IsXenonJob(look.job)) {
    look.xenon_def_face_acc = stat.def_face_acc;
  } else if (job::IsZeroJob(look.job)) {
    const bool beta_weapon =
        look.hair_equip[kWeaponBodyPart] / kItemGroupDivisor ==
            kZeroBetaWeaponGroup ||
        look.hair_equip[kSubWeaponBodyPart] / kItemGroupDivisor ==
            kZeroAlphaWeaponGroup;
    if (zero_beta && beta_weapon) {
      look.hair_equip[kWeaponBodyPart] = look.hair_equip[kSubWeaponBodyPart];
      look.unseen_equip[kWeaponBodyPart] =
          look.unseen_equip[kSubWeaponBodyPart];
      if (cash[kSubWeaponBodyPart].item_id != 0) {
        look.weapon_sticker_id = cash[kSubWeaponBodyPart].item_id;
      }
      if (normal[kSubWeaponBodyPart].item_id != 0) {
        look.weapon_id = normal[kSubWeaponBodyPart].item_id;
      }
    }
    look.hair_equip[kSubWeaponBodyPart] = 0;
    look.unseen_equip[kSubWeaponBodyPart] = 0;
    look.sub_weapon_id = 0;
  } else if (job::IsBeastTamerJob(look.job)) {
    look.beast_tamer_def_face_acc = stat.def_face_acc;
  }
  return look;
}

// sub_6CF820: ear and tail come from QuestEx 59300 (normal look only)
void CharacterData::ApplyBeastTamerLook(AvatarLook& look) const {
  if (!job::IsBeastTamerJob(look.job)) {
    return;
  }
  look.beast_tamer_has_ear =
      ParseInt(GetQuestEx(kBeastTamerLookQuestId, kBeastTamerEarKey)) != 0;
  look.beast_tamer_has_tail =
      ParseInt(GetQuestEx(kBeastTamerLookQuestId, kBeastTamerTailKey)) != 0;
  look.beast_tamer_ear_id =
      ParseInt(GetQuestEx(kBeastTamerLookQuestId, kBeastTamerEarIdKey));
  look.beast_tamer_tail_id =
      ParseInt(GetQuestEx(kBeastTamerLookQuestId, kBeastTamerTailIdKey));
}

// FindActivePetItemSlotPosition 0x5B5300: pet n has nActiveState n + 1
void CharacterData::ApplyActivePets(AvatarLook& look) const {
  inventory(inventory::InventoryType::kCash)
      .ForEachItem([&](const inventory::InventoryItem& entry) {
        const auto* pet = item::GetPet(entry.item);
        if (pet != nullptr && pet->active_state >= 1 &&
            pet->active_state <= kAvatarPetCount) {
          look.pet_ids[pet->active_state - 1] = pet->base.item_id;
        }
      });
}

AvatarLook CharacterData::LoadAlphaLook() const {
  AvatarLook look =
      LoadLook(EquippedBodyParts(inventory::kCashEquipOffset), false);
  ApplyBeastTamerLook(look);
  ApplyActivePets(look);
  return look;
}

// sub_6BF4B0: the beta wears its own cash parts (1500-1513) or, with the
// zero_link_cash_part bit set, the alpha's cash item on that body part
AvatarLook CharacterData::LoadZeroBetaLook() const {
  const BodyPartItems alpha_cash =
      EquippedBodyParts(inventory::kCashEquipOffset);
  BodyPartItems beta_cash{};
  for (const size_t part : kPetEquipBodyParts) {
    const int32_t item_id = alpha_cash[part].item_id;
    const int32_t group = item_id / kItemGroupDivisor;
    if (item_id / kItemCategoryDivisor == kPetEquipCategory &&
        (group < kFirstNonPetEquipGroup || group > kLastNonPetEquipGroup)) {
      beta_cash[part] = alpha_cash[part];
    }
  }
  const ZeroInfo& zero = zero_info();
  for (size_t i = 0; i < inventory::kZeroPartBodyParts.size(); ++i) {
    const auto part = static_cast<size_t>(inventory::kZeroPartBodyParts[i]);
    const EquippedItem zero_part =
        Equipped(static_cast<int16_t>(-(inventory::kZeroPartFirst + i)));
    const bool linked = (zero.zero_link_cash_part & (1U << i)) != 0;
    beta_cash[part] =
        zero_part.item_id == 0 && linked ? alpha_cash[part] : zero_part;
  }
  AvatarLook look = LoadLook(beta_cash, true);
  look.skin = zero.sub_skin;
  look.face = zero.sub_face;
  look.gender = kZeroBetaGender;
  look.hair_equip[0] = zero.sub_hair;
  ApplyMixHair(look, static_cast<uint32_t>(zero.mix_base_hair_color),
               static_cast<uint32_t>(zero.mix_add_hair_color),
               static_cast<uint32_t>(zero.mix_hair_base_prob));
  ApplyActivePets(look);
  return look;
}

// AvatarLook::LoadFromCharacterData 0x6D0A60: beta when ZeroInfo::bIsBeta
AvatarLook CharacterData::MakeAvatarLook() const {
  return job::IsZeroJob(character_stat_.job) && zero_info().is_beta
             ? LoadZeroBetaLook()
             : LoadAlphaLook();
}

AvatarData CharacterData::MakeAvatarData() const {
  AvatarData data{.character_stat = character_stat_,
                  .character_card = MakeCharacterCard(),
                  .avatar_look = MakeAvatarLook(),
                  .zero_sub_avatar_look = {}};
  if (job::IsZeroJob(character_stat_.job)) {
    data.zero_sub_avatar_look =
        zero_info().is_beta ? LoadAlphaLook() : LoadZeroBetaLook();
  }
  return data;
}

CharacterCard CharacterData::MakeCharacterCard() const {
  CharacterCard card{.cards = character_card_deck().cards};
  for (CharacterCard::Card& slot : card.cards) {
    if (slot.character_id != 0 && slot.character_id == id()) {
      slot.level = character_stat_.level;
      slot.job = character_stat_.job;
    }
  }
  return card;
}

CharacterCardDeck CharacterCardDeckFromRows(
    const std::span<const db::CharacterCardSlot> slots) {
  CharacterCardDeck deck;
  for (const db::CharacterCardSlot& slot : slots) {
    if (slot.slot < deck.cards.size()) {
      deck.cards.at(slot.slot) = {.character_id = slot.character_id,
                                  .level = slot.level,
                                  .job = slot.job};
    }
  }
  return deck;
}

}  // namespace lonems::game::character
