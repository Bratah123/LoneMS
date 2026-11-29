#include "game/character/character_data.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "db/character_rows.h"
#include "game/character/avatar_data.h"
#include "game/character/avatar_look.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "net/packet.h"
#include "util/find.h"
#include "util/numeric.h"

namespace lonems::game::character {

namespace {

// Server encoding of quest_records.state: mQuestRecord or mQuestComplete
enum class QuestState : uint8_t {
  kStarted = 1,
  kCompleted = 2,
};

// Refunds one session may claim. Any more wait for the next load
constexpr size_t kMaxPendingMoneyClaims = 64;

// CharacterData::IsElfEarSwitchOn 0x6CF540: QuestEx "sw", inverted for Mercedes
constexpr uint16_t kElfEarQuestId = 7784;
constexpr std::string_view kElfEarKey = "sw";
// AvatarLook::LoadFromEquips 0x6BEEE0: mixed hair needs both colours 0-7
constexpr uint32_t kMaxMixHairColor = 7;
// AvatarLook::LoadZeroBeta 0x6BF4B0 sets nGender 1 on the Zero beta look
constexpr uint8_t kZeroBetaGender = 1;
// AvatarLook::LoadZeroBeta 0x6BF4B0 keeps the alpha's cash pet equips
constexpr int32_t kPetEquipCategory = 18;
constexpr int32_t kFirstNonPetEquipGroup = 184;
constexpr int32_t kLastNonPetEquipGroup = 189;
constexpr std::array<size_t, 3> kPetEquipBodyParts = {14, 30, 38};
// AvatarLook::LoadFromEquips 0x6BEEE0: these weapon groups swap for a beta
constexpr int32_t kZeroBetaWeaponGroup = 157;
constexpr int32_t kZeroAlphaWeaponGroup = 156;
constexpr int32_t kEquipGroupDivisor = 10000;
constexpr int32_t kEquipPrefixDivisor = 100000;
// ExtendSP blob: (u8 job level, i32 sp) per SPSet, little endian
constexpr size_t kSpSetBytes = 5;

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
  blob.size = static_cast<util::FixedLength>(extend_sp.count * kSpSetBytes);
  return blob;
}

template <size_t N>
db::FixedString<N> ToFixed(const std::string_view text) {
  db::FixedString<N> fixed;
  const size_t length = std::min(text.size(), N);
  std::ranges::copy(text.substr(0, length), fixed.buffer.begin());
  fixed.size = static_cast<util::FixedLength>(length);
  return fixed;
}

item::ItemSlotBase BaseFromRow(const db::Item& row) {
  return {.item_id = row.item_id,
          .cash_item_sn = row.cash_item_sn,
          .date_expire = row.date_expire,
          .bag_index = row.bag_index};
}

item::ItemSlotEquip EquipFromRow(const db::Item& row) {
  item::ItemSlotEquip equip;
  equip.base = BaseFromRow(row);
  equip.sn = row.sn;
  equip.title = std::string(row.title.view());
  equip.equipped_at = row.equipped_at;
  equip.prev_bonus_exp_rate = row.prev_bonus_exp_rate;
  equip.donor_slots = row.donor_slots;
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
  equip.cash_item_option = {
      .cash_item_sn = row.cash_option_sn,
      .expire_date = row.cash_option_expire,
      .grade = row.cash_option_grade,
      .options = {row.cash_option1, row.cash_option2, row.cash_option3}};
  equip.android = {.skin = row.android_skin,
                   .hair = row.android_hair,
                   .face = row.android_face,
                   .name = std::string(row.android_name.view())};
  return equip;
}

item::ItemSlotBundle BundleFromRow(const db::Item& row) {
  return {.base = BaseFromRow(row),
          .number = row.number,
          .title = std::string(row.title.view()),
          .attribute = row.attribute,
          .sn = row.sn};
}

item::ItemSlotPet PetFromRow(const db::Item& row) {
  item::ItemSlotPet pet{.base = BaseFromRow(row),
                        .pet_name = std::string(row.pet_name.view()),
                        .level = row.pet_level,
                        .tameness = row.tameness,
                        .repleteness = row.repleteness,
                        .date_dead = row.date_dead,
                        .pet_attribute = row.pet_attribute,
                        .pet_skill = row.pet_skill,
                        .remain_life = row.remain_life,
                        .attribute = row.attribute,
                        .active_state = row.active_state,
                        .auto_buff_skill = row.auto_buff_skill,
                        .pet_hue = row.pet_hue,
                        .giant_rate = row.giant_rate};
  const std::span<const uint8_t> list = row.pet_exception_list.view();
  pet.exception_count = static_cast<uint8_t>(
      std::min(list.size() / sizeof(int32_t), pet.exception_items.size()));
  std::memcpy(pet.exception_items.data(), list.data(),
              pet.exception_count * sizeof(int32_t));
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
  row.title = ToFixed<db::kItemTitleLength>(equip.title);
  row.equipped_at = equip.equipped_at;
  row.prev_bonus_exp_rate = equip.prev_bonus_exp_rate;
  row.donor_slots = equip.donor_slots;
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
  row.cash_option_sn = equip.cash_item_option.cash_item_sn;
  row.cash_option_expire = equip.cash_item_option.expire_date;
  row.cash_option_grade = equip.cash_item_option.grade;
  row.cash_option1 = equip.cash_item_option.options[0];
  row.cash_option2 = equip.cash_item_option.options[1];
  row.cash_option3 = equip.cash_item_option.options[2];
  row.android_skin = equip.android.skin;
  row.android_hair = equip.android.hair;
  row.android_face = equip.android.face;
  row.android_name = ToFixed<db::kItemTitleLength>(equip.android.name);
}

void BundleToRow(const item::ItemSlotBundle& bundle, db::Item& row) {
  BaseToRow(bundle.base, row);
  row.number = bundle.number;
  row.title = ToFixed<db::kItemTitleLength>(bundle.title);
  row.attribute = bundle.attribute;
}

void PetToRow(const item::ItemSlotPet& pet, db::Item& row) {
  BaseToRow(pet.base, row);
  row.pet_name = ToFixed<db::kItemTitleLength>(pet.pet_name);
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
  const std::span<const uint8_t> list(
      reinterpret_cast<const uint8_t*>(pet.exception_items.data()),
      pet.exception_count * sizeof(int32_t));
  row.pet_exception_list.assign(list);
}

db::Item ItemToRow(const uint32_t character_id,
                   const inventory::InventoryType type,
                   const inventory::InventoryItem& entry) {
  db::Item row;
  row.sn = entry.sn;
  row.character_id = character_id;
  row.inventory_type = std::to_underlying(type);
  row.position = entry.position;
  row.item_slot_type = std::to_underlying(item::Type(entry.item));
  std::visit(
      [&row](const auto& slot) {
        using Slot = std::decay_t<decltype(slot)>;
        if constexpr (std::is_same_v<Slot, item::ItemSlotEquip>) {
          EquipToRow(slot, row);
        } else if constexpr (std::is_same_v<Slot, item::ItemSlotBundle>) {
          BundleToRow(slot, row);
        } else {
          PetToRow(slot, row);
        }
      },
      entry.item);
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
  stat.alba = {.activity_id = row.alba_activity_id,
               .start_time = row.alba_start_time,
               .duration = row.alba_duration,
               .special_reward = row.alba_special_reward != 0};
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
  row.alba_activity_id = stat.alba.activity_id;
  row.alba_start_time = stat.alba.start_time;
  row.alba_duration = stat.alba.duration;
  row.alba_special_reward = stat.alba.special_reward ? 1 : 0;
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
  data.skill_records_.reserve(skill_records.size());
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
    if (row.state == std::to_underlying(QuestState::kCompleted)) {
      data.quest_complete_.push_back(
          {.quest_id = row.quest_id, .completed_at = row.date_complete});
    } else {
      UpsertSorted(data.quest_records_,
                   QuestRecord{.quest_id = row.quest_id,
                               .value = std::string(row.value.view())});
    }
  }
  std::ranges::sort(data.quest_complete_, {}, &QuestComplete::quest_id);
  for (const db::QuestRecordEx& row : quest_records_ex) {
    UpsertSorted(data.quest_records_ex_,
                 QuestRecordEx{.quest_id = row.quest_id,
                               .value = std::string(row.value.view())});
  }
  data.zero_info_ = {.is_beta = character.zero_is_beta != 0,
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
                     .mix_hair_base_prob = character.zero_mix_hair_base_prob};
  data.rank_ = {.tot_rank = character.tot_rank,
                .tot_rank_gap = character.tot_rank_gap,
                .world_rank = character.world_rank,
                .world_rank_gap = character.world_rank_gap};
  data.on_family_ = character.on_family != 0;
  data.reserved_delete_at_ = character.reserved_delete_at;
  data.trade_money_day_ = character.trade_money_day;
  data.trade_money_today_ = character.trade_money_today;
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
  row.zero_is_beta = zero_info_.is_beta ? 1 : 0;
  row.zero_link_cash_part = zero_info_.zero_link_cash_part;
  row.zero_sub_hp = zero_info_.sub_hp;
  row.zero_sub_mp = zero_info_.sub_mp;
  row.zero_sub_skin = zero_info_.sub_skin;
  row.zero_sub_hair = zero_info_.sub_hair;
  row.zero_sub_face = zero_info_.sub_face;
  row.zero_sub_max_hp = zero_info_.sub_max_hp;
  row.zero_sub_max_mp = zero_info_.sub_max_mp;
  row.zero_mix_base_hair_color = zero_info_.mix_base_hair_color;
  row.zero_mix_add_hair_color = zero_info_.mix_add_hair_color;
  row.zero_mix_hair_base_prob = zero_info_.mix_hair_base_prob;
  row.on_family = on_family_ ? 1 : 0;
  row.tot_rank = rank_.tot_rank;
  row.tot_rank_gap = rank_.tot_rank_gap;
  row.world_rank = rank_.world_rank;
  row.world_rank_gap = rank_.world_rank_gap;
  row.reserved_delete_at = reserved_delete_at_;
  row.trade_money_day = trade_money_day_;
  row.trade_money_today = trade_money_today_;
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
         .state = std::to_underlying(QuestState::kStarted),
         .value = ToFixed<db::kQuestValueLength>(quest.value),
         .date_complete = 0});
  }
  for (const QuestComplete& quest : quest_complete_) {
    rows.quest_records.push_back(
        {.character_id = id(),
         .quest_id = quest.quest_id,
         .state = std::to_underlying(QuestState::kCompleted),
         .value = {},
         .date_complete = quest.completed_at});
  }
  for (const QuestRecordEx& quest : quest_records_ex_) {
    rows.quest_records_ex.push_back(
        {.character_id = id(),
         .quest_id = quest.quest_id,
         .value = ToFixed<db::kQuestValueLength>(quest.value)});
  }
  rows.ex = ex_;
  rows.records = records_;
  RenumberRecords(rows.records);
  rows.claimed_pending_money = pending_money_claims_;
  return rows;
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

const item::ItemSlot* CharacterData::GetEquippedItem(const item::BodyPart part,
                                                     const bool cash) const {
  return GetItem(inventory::InventoryType::kEquip,
                 inventory::EquippedPosition(part, cash));
}

int32_t CharacterData::GetNormalEquipItemId(const item::BodyPart part) const {
  const item::ItemSlot* slot = GetEquippedItem(part, false);
  return slot != nullptr ? item::Base(*slot).item_id : 0;
}

// CharacterData::GetQuestEx 0x6CEAF0: "key=value" pairs split by semicolons
std::string_view CharacterData::GetQuestEx(const uint16_t quest_id,
                                           const std::string_view key) const {
  const QuestRecordEx* found =
      util::FindSorted(quest_records_ex_, quest_id, &QuestRecordEx::quest_id);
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
  const QuestRecord* found =
      util::FindSorted(quest_records_, quest_id, &QuestRecord::quest_id);
  return found != nullptr ? std::string_view(found->value) : std::string_view{};
}

// quest_records is keyed by quest, so a quest cannot also stay completed
void CharacterData::SetQuest(const uint16_t quest_id,
                             const std::string_view value) {
  RemoveQuestComplete(quest_id);
  UpsertSorted(quest_records_,
               QuestRecord{.quest_id = quest_id, .value = std::string(value)});
}

bool CharacterData::RemoveQuest(const uint16_t quest_id) {
  return std::erase_if(quest_records_, [quest_id](const QuestRecord& quest) {
           return quest.quest_id == quest_id;
         }) != 0;
}

// CharacterData::SetQuestComplete 0x6CFC60 keeps one completion time per quest
void CharacterData::SetQuestComplete(const uint16_t quest_id,
                                     const int64_t completed_at) {
  RemoveQuest(quest_id);
  UpsertSorted(quest_complete_, QuestComplete{.quest_id = quest_id,
                                              .completed_at = completed_at});
}

bool CharacterData::RemoveQuestComplete(const uint16_t quest_id) {
  return std::erase_if(quest_complete_, [quest_id](const QuestComplete& quest) {
           return quest.quest_id == quest_id;
         }) != 0;
}

std::string_view CharacterData::SetQuestEx(const uint16_t quest_id,
                                           const std::string_view key,
                                           const std::string_view value) {
  const QuestRecordEx* found =
      util::FindSorted(quest_records_ex_, quest_id, &QuestRecordEx::quest_id);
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
               QuestRecordEx{.quest_id = quest_id, .value = std::move(next)});
  return util::FindSorted(quest_records_ex_, quest_id, &QuestRecordEx::quest_id)
      ->value;
}

std::string_view CharacterData::GetQuestExValue(const uint16_t quest_id) const {
  const QuestRecordEx* found =
      util::FindSorted(quest_records_ex_, quest_id, &QuestRecordEx::quest_id);
  return found != nullptr ? std::string_view(found->value) : std::string_view{};
}

bool CharacterData::RemoveQuestEx(const uint16_t quest_id) {
  return std::erase_if(quest_records_ex_,
                       [quest_id](const QuestRecordEx& record) {
                         return record.quest_id == quest_id;
                       }) != 0;
}

bool CharacterData::RemoveQuestExKey(const uint16_t quest_id,
                                     const std::string_view key) {
  const auto found = std::ranges::find(quest_records_ex_, quest_id,
                                       &QuestRecordEx::quest_id);
  if (found == quest_records_ex_.end()) {
    return false;
  }
  std::string next;
  next.reserve(found->value.size());
  bool removed = false;
  std::string_view rest = found->value;
  while (!rest.empty()) {
    const size_t end = rest.find(';');
    const std::string_view pair = rest.substr(0, end);
    rest = end == std::string_view::npos ? std::string_view{}
                                         : rest.substr(end + 1);
    if (pair.empty()) {
      continue;
    }
    const size_t equals = pair.find('=');
    if (equals != std::string_view::npos && pair.substr(0, equals) == key) {
      removed = true;
      continue;
    }
    if (!next.empty()) {
      next.push_back(';');
    }
    next.append(pair);
  }
  if (!removed) {
    return false;
  }
  if (next.empty()) {
    quest_records_ex_.erase(found);
  } else {
    found->value = std::move(next);
  }
  return true;
}

const SkillRecord* CharacterData::GetSkillRecord(const int32_t skill_id) const {
  if (const SkillRecord* found =
          util::FindSorted(skill_records_, skill_id, &SkillRecord::skill_id)) {
    return found;
  }
  return util::FindSorted(account_skills_.records, skill_id,
                          &SkillRecord::skill_id);
}

void CharacterData::SetSkillRecord(const SkillRecord& record) {
  const auto found = std::ranges::lower_bound(skill_records_, record.skill_id,
                                              {}, &SkillRecord::skill_id);
  if (found != skill_records_.end() && found->skill_id == record.skill_id) {
    *found = record;
    return;
  }
  skill_records_.insert(found, record);
}

bool CharacterData::RemoveSkillRecord(const int32_t skill_id) {
  const auto found = std::ranges::lower_bound(skill_records_, skill_id, {},
                                              &SkillRecord::skill_id);
  if (found == skill_records_.end() || found->skill_id != skill_id) {
    return false;
  }
  skill_records_.erase(found);
  return true;
}

CharacterData::EquippedItem CharacterData::Equipped(
    const int16_t position) const {
  const item::ItemSlot* slot =
      GetItem(inventory::InventoryType::kEquip, position);
  if (slot == nullptr) {
    return {};
  }
  const auto* equip = std::get_if<item::ItemSlotEquip>(slot);
  const int32_t item_id = item::Base(*slot).item_id;
  return {.item_id = item_id,
          .look_item_id = equip != nullptr ? equip->LookItemId() : item_id};
}

CharacterData::BodyPartItems CharacterData::EquippedBodyParts(
    const int16_t offset) const {
  BodyPartItems items{};
  const int32_t min_pos =
      -(static_cast<int32_t>(offset) + static_cast<int32_t>(items.size()) - 1);
  const int32_t max_pos = -(static_cast<int32_t>(offset) + 1);
  inventory(inventory::InventoryType::kEquip)
      .ForEachItem([&](const inventory::InventoryItem& slot) {
        if (slot.position < min_pos || slot.position > max_pos) {
          return;
        }
        const auto part =
            static_cast<size_t>(-static_cast<int32_t>(slot.position) - offset);
        const auto* equip = std::get_if<item::ItemSlotEquip>(&slot.item);
        const int32_t item_id = item::Base(slot.item).item_id;
        items[part] = {
            .item_id = item_id,
            .look_item_id = equip != nullptr ? equip->LookItemId() : item_id};
      });
  return items;
}

// AvatarLook::LoadFromEquips 0x6BEEE0: LoadFromCharacterData for one equip set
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
  const bool elf_ear =
      util::ParseInt32Prefix(GetQuestEx(kElfEarQuestId, kElfEarKey)) != 0;
  look.draw_elf_ear = job::IsMercedesJob(look.job) ? !elf_ear : elf_ear;
  if (job::IsDemonJob(look.job)) {
    look.demon_slayer_def_face_acc = stat.def_face_acc;
  } else if (job::IsXenonJob(look.job)) {
    look.xenon_def_face_acc = stat.def_face_acc;
  } else if (job::IsZeroJob(look.job)) {
    const bool beta_weapon =
        look.hair_equip[kWeaponBodyPart] / kEquipGroupDivisor ==
            kZeroBetaWeaponGroup ||
        look.hair_equip[kSubWeaponBodyPart] / kEquipGroupDivisor ==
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

// AvatarLook::LoadBeastTamerEarTail 0x6CF820: QuestEx 59300, normal look only
void CharacterData::ApplyBeastTamerLook(AvatarLook& look) const {
  if (!job::IsBeastTamerJob(look.job)) {
    return;
  }
  look.beast_tamer_has_ear =
      util::ParseInt32Prefix(
          GetQuestEx(kBeastTamerLookQuestId, kBeastTamerEarKey)) != 0;
  look.beast_tamer_has_tail =
      util::ParseInt32Prefix(
          GetQuestEx(kBeastTamerLookQuestId, kBeastTamerTailKey)) != 0;
  look.beast_tamer_ear_id = util::ParseInt32Prefix(
      GetQuestEx(kBeastTamerLookQuestId, kBeastTamerEarIdKey));
  look.beast_tamer_tail_id = util::ParseInt32Prefix(
      GetQuestEx(kBeastTamerLookQuestId, kBeastTamerTailIdKey));
}

// FindActivePetItemSlotPosition 0x5B5300: pet n has nActiveState n + 1
void CharacterData::ApplyActivePets(AvatarLook& look) const {
  inventory(inventory::InventoryType::kCash)
      .ForEachItem([&](const inventory::InventoryItem& entry) {
        const auto* pet = std::get_if<item::ItemSlotPet>(&entry.item);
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

// AvatarLook::LoadZeroBeta 0x6BF4B0: beta cash parts 1500-1513 unless linked
AvatarLook CharacterData::LoadZeroBetaLook() const {
  const BodyPartItems alpha_cash =
      EquippedBodyParts(inventory::kCashEquipOffset);
  BodyPartItems beta_cash{};
  for (const size_t part : kPetEquipBodyParts) {
    const int32_t item_id = alpha_cash[part].item_id;
    const int32_t group = item_id / kEquipGroupDivisor;
    if (item_id / kEquipPrefixDivisor == kPetEquipCategory &&
        (group < kFirstNonPetEquipGroup || group > kLastNonPetEquipGroup)) {
      beta_cash[part] = alpha_cash[part];
    }
  }
  for (size_t i = 0; i < inventory::kZeroPartBodyParts.size(); ++i) {
    const auto part = static_cast<size_t>(inventory::kZeroPartBodyParts[i]);
    const EquippedItem zero_part =
        Equipped(static_cast<int16_t>(-(inventory::kZeroPartFirst + i)));
    const bool linked = (zero_info_.zero_link_cash_part & (1U << i)) != 0;
    beta_cash[part] =
        zero_part.item_id == 0 && linked ? alpha_cash[part] : zero_part;
  }
  AvatarLook look = LoadLook(beta_cash, true);
  look.skin = zero_info_.sub_skin;
  look.face = zero_info_.sub_face;
  look.gender = kZeroBetaGender;
  look.hair_equip[0] = zero_info_.sub_hair;
  ApplyMixHair(look, static_cast<uint32_t>(zero_info_.mix_base_hair_color),
               static_cast<uint32_t>(zero_info_.mix_add_hair_color),
               static_cast<uint32_t>(zero_info_.mix_hair_base_prob));
  ApplyActivePets(look);
  return look;
}

// AvatarLook::ChangeDress 0x6BF910 over the normal look it replaces
AvatarLook CharacterData::ChangeDress() const {
  // 0x6BF910 defaults for a DressUpInfo field the character never set
  constexpr int32_t kDefaultDressUpFace = 21173;
  constexpr int32_t kDefaultDressUpHair = 37141;
  constexpr int32_t kDefaultDressUpClothe = 1051291;
  // 0x6BF910 cases 9-15, 18, 19, 29, 37, 48, 52: cash, else normal
  constexpr auto kKeptBodyParts = std::to_array<size_t>(
      {10, 11, 12, 13, 14, 15, 16, 19, 20, 30, 38, 49, 53});
  const DressUpInfo& dress = ex_.dress_up_info;
  const BodyPartItems normal = EquippedBodyParts(0);
  AvatarLook look = LoadAlphaLook();
  look.skin = dress.skin;
  look.face = dress.face != 0 ? dress.face : kDefaultDressUpFace;
  look.hair_equip[0] = dress.hair != 0 ? dress.hair : kDefaultDressUpHair;
  look.mixed_hair_color = 0;
  look.mix_hair_percent = 0;
  ApplyMixHair(look, static_cast<uint32_t>(dress.mix_base_hair_color),
               static_cast<uint32_t>(dress.mix_add_hair_color),
               static_cast<uint32_t>(dress.mix_hair_base_prob));
  const auto dress_up_part = [this](const item::BodyPart part) {
    return Equipped(inventory::EquippedPosition(part, false)).look_item_id;
  };
  for (size_t part = 1; part < kBodyPartCount; ++part) {
    if (std::ranges::contains(kKeptBodyParts, part)) {
      continue;
    }
    look.unseen_equip[part] = normal[part].item_id;
    switch (static_cast<item::BodyPart>(part)) {
      case item::BodyPart::kCap:
        look.hair_equip[part] = dress_up_part(item::BodyPart::kDressUpCap);
        break;
      case item::BodyPart::kFaceAcc:
        look.hair_equip[part] = dress_up_part(item::BodyPart::kDressUpFaceAcc);
        break;
      case item::BodyPart::kClothes:
        look.hair_equip[part] =
            dress.clothe != 0 ? dress.clothe : kDefaultDressUpClothe;
        break;
      case item::BodyPart::kGloves:
        look.hair_equip[part] = dress_up_part(item::BodyPart::kDressUpGloves);
        break;
      case item::BodyPart::kCape:
        look.hair_equip[part] = dress_up_part(item::BodyPart::kDressUpCape);
        break;
      default:
        look.hair_equip[part] = 0;
        break;
    }
  }
  look.draw_elf_ear = false;
  look.demon_slayer_def_face_acc = 0;
  look.xenon_def_face_acc = 0;
  look.beast_tamer_def_face_acc = 0;
  return look;
}

// AvatarLook::LoadFromCharacterData 0x6D0A60: beta when ZeroInfo::bIsBeta
AvatarLook CharacterData::MakeAvatarLook() const {
  return job::IsZeroJob(character_stat_.job) && zero_info_.is_beta
             ? LoadZeroBetaLook()
             : LoadAlphaLook();
}

AvatarLook CharacterData::MakeAvatarLook(const bool dressed) const {
  return dressed && job::IsAngelicBursterJob(character_stat_.job)
             ? ChangeDress()
             : MakeAvatarLook();
}

AvatarData CharacterData::MakeAvatarData() const {
  AvatarData data{.character_stat = character_stat_,
                  .character_card = MakeCharacterCard(),
                  .avatar_look = MakeAvatarLook(),
                  .zero_sub_avatar_look = {}};
  if (job::IsZeroJob(character_stat_.job)) {
    data.zero_sub_avatar_look =
        zero_info_.is_beta ? LoadAlphaLook() : LoadZeroBetaLook();
  }
  return data;
}

AvatarData CharacterData::MakeAvatarData(const bool dressed) const {
  AvatarData data = MakeAvatarData();
  if (dressed && job::IsAngelicBursterJob(character_stat_.job)) {
    data.avatar_look = ChangeDress();
  }
  return data;
}

CharacterCard CharacterData::MakeCharacterCard() const {
  CharacterCard card{.cards = character_card_deck_.cards};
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
