#include "user/key_mapped/key_mapped_data.h"

#include <algorithm>
#include <cstdint>
#include <span>
#include <utility>

#include "game/character/character_data.h"
#include "game/skill/item_skill/item_skill.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/macro_sys_man.h"
#include "user/key_mapped/quickslot_key_mapped_man.h"

namespace lonems::user {

namespace {

void UpdateMappedSkills(KeyMappedData& keys, const auto& replace) {
  const auto update_layout = [&](FuncKeyMap& layout) {
    for (auto& key : layout) {
      if (key.type == FuncKeyType::kSkill) {
        key.id = replace(key.id);
      }
    }
  };
  update_layout(keys.func_key_mapped_man.func_key_mapped);
  auto& layouts = keys.func_key_mapped_man.beast_tamer_func_key_mapped;
  if (layouts.allocated()) {
    for (size_t i = 0; i < kBeastTamerFuncKeyLayoutCount; ++i) {
      update_layout(layouts[i]);
    }
  }
  auto& macros = keys.macro_sys_data;
  for (auto& macro : std::span(macros.macro_skill).first(macros.count)) {
    for (int32_t& skill_id : macro.skill) {
      skill_id = replace(skill_id);
    }
  }
}

FuncKeyMap* LayoutFor(FuncKeyMappedMan& man, const uint8_t layout) {
  if (layout == kFuncKeyMappedMainLayout) {
    return &man.func_key_mapped;
  }
  const size_t beast_tamer_layout = layout - 1U;
  if (beast_tamer_layout >= kBeastTamerFuncKeyLayoutCount) {
    return nullptr;
  }
  return &man.beast_tamer_func_key_mapped[beast_tamer_layout];
}

void AppendLayout(std::vector<FuncKeyMappedRecord>& records,
                  const uint8_t layout, const FuncKeyMap& map) {
  for (size_t key = 0; key < map.size(); ++key) {
    if (map[key] == FuncKeyMapped{}) {
      continue;
    }
    records.push_back({.layout = layout,
                       .key_index = static_cast<uint8_t>(key),
                       .type = std::to_underlying(map[key].type),
                       .id = map[key].id});
  }
}

int32_t* PetConsumeItemFor(FuncKeyMappedMan& man, const uint8_t type) {
  switch (static_cast<FuncKeyMappedModifiedType>(type)) {
    case FuncKeyMappedModifiedType::kPetConsumeItem:
      return &man.pet_consume_item_id;
    case FuncKeyMappedModifiedType::kPetConsumeMpItem:
      return &man.pet_consume_mp_item_id;
    case FuncKeyMappedModifiedType::kPetConsumeAllCureItem:
      return &man.pet_consume_all_cure_item_id;
    case FuncKeyMappedModifiedType::kFuncKeyMapped:
      return nullptr;
  }
  return nullptr;
}

void AppendPetConsumeItem(std::vector<PetConsumeItemRecord>& records,
                          const FuncKeyMappedModifiedType type,
                          const int32_t item_id) {
  if (item_id != 0) {
    records.push_back(
        {.consume_type = static_cast<uint8_t>(std::to_underlying(type)),
         .item_id = item_id});
  }
}

}  // namespace

KeyMappedData KeyMappedData::Default(const KeySettingType type) {
  return {.func_key_mapped_man = FuncKeyMappedMan::Default(type),
          .quickslot_key_mapped_man = QuickslotKeyMappedMan::Default(type),
          .macro_sys_data = {}};
}

KeyMappedData KeyMappedData::LoadOrDefault(const KeyMappedRecords& records) {
  bool any_rows = false;
#define LONEMS_KEY_MAPPED_ANY(Type, member, ...) \
  any_rows = any_rows || !records.member.empty();
  LONEMS_KEY_MAPPED_TABLES(LONEMS_KEY_MAPPED_ANY)
#undef LONEMS_KEY_MAPPED_ANY
  return any_rows ? FromRecords(records) : Default(KeySettingType::kBasic);
}

KeyMappedData KeyMappedData::FromRecords(const KeyMappedRecords& records) {
  KeyMappedData data;
  for (const FuncKeyMappedRecord& record : records.func_key_mapped) {
    FuncKeyMap* layout = LayoutFor(data.func_key_mapped_man, record.layout);
    if (layout != nullptr && record.key_index < layout->size()) {
      (*layout)[record.key_index] = {
          .type = static_cast<FuncKeyType>(record.type), .id = record.id};
    }
  }
  QuickslotKeyMap& quickslot =
      data.quickslot_key_mapped_man.quickslot_key_mapped;
  for (const QuickslotKeyMappedRecord& record : records.quickslot_key_mapped) {
    if (record.slot < quickslot.size()) {
      quickslot[record.slot] = record.key_code;
    }
  }
  MacroSysData& macros = data.macro_sys_data;
  for (const SingleMacroRecord& record : records.macro_sys_data) {
    if (macros.count >= macros.macro_skill.size()) {
      break;
    }
    macros.macro_skill[macros.count++] = {
        .name = record.name,
        .mute = record.mute != 0,
        .skill = {record.skill1, record.skill2, record.skill3}};
  }
  for (const PetConsumeItemRecord& record : records.pet_consume_items) {
    if (int32_t* item_id =
            PetConsumeItemFor(data.func_key_mapped_man, record.consume_type);
        item_id != nullptr) {
      *item_id = record.item_id;
    }
  }
  return data;
}

KeyMappedRecords KeyMappedData::ToRecords(const bool beast_tamer) const {
  KeyMappedRecords records;
  AppendLayout(records.func_key_mapped, kFuncKeyMappedMainLayout,
               func_key_mapped_man.func_key_mapped);
  const BeastTamerFuncKeyLayouts& layouts =
      func_key_mapped_man.beast_tamer_func_key_mapped;
  if (beast_tamer) {
    for (size_t layout = 0; layout < kBeastTamerFuncKeyLayoutCount; ++layout) {
      AppendLayout(records.func_key_mapped, static_cast<uint8_t>(layout + 1),
                   layouts[layout]);
    }
  }
  const QuickslotKeyMap& quickslot =
      quickslot_key_mapped_man.quickslot_key_mapped;
  records.quickslot_key_mapped.reserve(quickslot.size());
  for (size_t slot = 0; slot < quickslot.size(); ++slot) {
    records.quickslot_key_mapped.push_back(
        {.slot = static_cast<uint8_t>(slot), .key_code = quickslot[slot]});
  }
  for (size_t seq = 0; seq < macro_sys_data.macros().size(); ++seq) {
    const SingleMacro& macro = macro_sys_data.macros()[seq];
    records.macro_sys_data.push_back(
        {.seq = static_cast<uint8_t>(seq),
         .name = macro.name,
         .mute = macro.mute ? uint8_t{1} : uint8_t{0},
         .skill1 = macro.skill[0],
         .skill2 = macro.skill[1],
         .skill3 = macro.skill[2]});
  }
  AppendPetConsumeItem(records.pet_consume_items,
                       FuncKeyMappedModifiedType::kPetConsumeItem,
                       func_key_mapped_man.pet_consume_item_id);
  AppendPetConsumeItem(records.pet_consume_items,
                       FuncKeyMappedModifiedType::kPetConsumeMpItem,
                       func_key_mapped_man.pet_consume_mp_item_id);
  AppendPetConsumeItem(records.pet_consume_items,
                       FuncKeyMappedModifiedType::kPetConsumeAllCureItem,
                       func_key_mapped_man.pet_consume_all_cure_item_id);
  return records;
}

void KeyMappedData::ReplaceSkill(const int32_t old_id, const int32_t new_id) {
  if (old_id <= 0 || new_id <= 0 || old_id == new_id) {
    return;
  }
  UpdateMappedSkills(
      *this, [=](const int32_t id) { return id == old_id ? new_id : id; });
}

void KeyMappedData::ReplaceUnavailableDecentSkills(
    const game::character::CharacterData& character,
    const game::skill::DecentSkill decent, const int32_t new_id,
    const int32_t equipped_id) {
  if (new_id <= 0) {
    return;
  }
  const int32_t offset = std::to_underlying(decent);
  UpdateMappedSkills(*this, [&](const int32_t id) {
    if (id <= offset || id == equipped_id ||
        !std::ranges::contains(
            game::skill::DecentHasteSkills(),
            static_cast<game::skill::SkillId>(id - offset)) ||
        character.GetSkillRecord(id) != nullptr) {
      return id;
    }
    return new_id;
  });
}

}  // namespace lonems::user
