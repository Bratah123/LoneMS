#include "game/stat/real_equip.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/equipment_enchant.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/skill_info.h"

namespace lonems::game::stat {

namespace {

using character::CharacterData;
using character::CharacterStat;
using item::BodyPart;
using CTS = CharacterTemporaryStat;

// GW_ItemSlotEquip::IsSocketStateSet 0x6DAC00: bit 0x10 << i, socket i filled
constexpr int32_t kFilledSocketFlag = 0x10;
constexpr int64_t kMillisPerDay = 86'400'000;
// 1970-01-01 was a Thursday, SYSTEMTIME wDayOfWeek 4
constexpr int64_t kEpochDayOfWeek = 4;
constexpr int64_t kDaysPerWeek = 7;
// ValidateAdditionalItemEffect 0x169E300: variableStat counts levels to 100
constexpr int32_t kVariableStatMaxLevel = 100;
// get_real_equip 0xD25840: this medal counts its stats at durability 0
constexpr int32_t kAlwaysCountedItem = 1'142'298;
// CharacterData::GetCashEquipIncLevel 0x6BFF40: cash items whose incLEV counts
constexpr int32_t kEquipLevelItemCategory = 559;
// GetEqpLevMinus 0x6B4F40: an overall takes the larger part 5 or 6 cut
constexpr int32_t kOverallCategory = 105;
// The QuestEx records InitEqpLevMinusInfo reads
constexpr uint16_t kEqpLevMinusQuestFirst = 12'300;
constexpr uint16_t kEqpLevMinusQuestLast = 12'320;
// Each value is YYMMDDHHmm then the two digit reduction
constexpr size_t kEqpLevMinusValueLength = 12;
constexpr size_t kEqpLevMinusDigits = 2;
// SetEquippedSetItem 0x168B570: QR 41907 names a Zero 156 / 157 joker's set
constexpr uint16_t kZeroJokerSetQuest = 41'907;
constexpr std::array<int32_t, 2> kZeroJokerCategories = {156, 157};
// CItemInfo::IsJokerToSetItem 0x986900 needs an equip id
constexpr int32_t kEquipItemPrefix = 1;
constexpr int32_t kItemPrefixDivisor = 1'000'000;
// The categories a parts list head is compared by
constexpr int32_t kCategoryDivisor = 10'000;
// CheckEquippedSetItem 0x1691E90: array 4 needs CheckBitsCase, 1 a Mechanic
constexpr uint8_t kBitsNonBpArray = 4;
constexpr uint8_t kMechanicNonBpArray = 1;
// get_real_equip: the NonBP arrays that add no flats, and the Zero beta one
constexpr uint8_t kAndroidNonBpArray = 2;
constexpr uint8_t kNoFlatNonBpArray3 = 3;
constexpr uint8_t kZeroNonBpArray = 5;
constexpr uint8_t kNoFlatNonBpArray6 = 6;
// The pets 0 .. 2 CUser::GetActivePetItemSlot 0x1415DC0 walks
constexpr int32_t kActivePetCount = 3;
// is_cash_weapon: a cash part 11 item needs a normal weapon
constexpr int32_t kCashWeaponPrefix = 17;
constexpr int32_t kCashWeaponDivisor = 100'000;
// The explorer Empress's Might skills get_real_equip adds x of
constexpr auto kEmpressMightSkills =
    std::to_array<skill::SkillId>({skill::SkillId::kNoviceEmpressMight74,
                                   skill::SkillId::kNoviceEmpressMight80});

struct Quad {
  int32_t str = 0;
  int32_t dex = 0;
  int32_t int_ = 0;
  int32_t luk = 0;

  Quad& operator+=(const Quad& other) {
    str += other.str;
    dex += other.dex;
    int_ += other.int_;
    luk += other.luk;
    return *this;
  }
  Quad& operator-=(const Quad& other) {
    str -= other.str;
    dex -= other.dex;
    int_ -= other.int_;
    luk -= other.luk;
    return *this;
  }
};

Quad operator+(Quad a, const Quad& b) { return a += b; }

int32_t Percent(const int32_t value, const int32_t rate) {
  return value * rate / util::kPercent32;
}

Quad PercentOf(const Quad& value, const Quad& rate) {
  return {.str = Percent(value.str, rate.str),
          .dex = Percent(value.dex, rate.dex),
          .int_ = Percent(value.int_, rate.int_),
          .luk = Percent(value.luk, rate.luk)};
}

Quad AllOf(const int32_t value) {
  return {.str = value, .dex = value, .int_ = value, .luk = value};
}

Quad EquipFlat(const item::ItemSlotEquip& equip,
               const wz::ItemTemplate* const item) {
  const item::ItemSlotEquipBase stats = item::GetEquipStats(equip, item);
  return {
      .str = stats.str, .dex = stats.dex, .int_ = stats.int_, .luk = stats.luk};
}

bool IsPetWearPart(const int16_t part) {
  return part == std::to_underlying(BodyPart::kPetWear) ||
         part == std::to_underlying(BodyPart::kPetWear2) ||
         part == std::to_underlying(BodyPart::kPetWear3);
}

// Line nodes at GetItemPotentialOptionLevel 0x9877E0, the soul on part 11
EquippedItemOptions FindEquippedItemOptions(const item::ItemSlotEquip& equip,
                                            const wz::ItemTemplate* item,
                                            const int16_t part,
                                            const bool cash) {
  EquippedItemOptions out;
  if (item == nullptr) {
    return out;
  }
  const PotentialOptionLines lines = GetPotentialOptionLines(equip);
  out.first_line = static_cast<uint8_t>(lines.first);
  out.last_line = static_cast<uint8_t>(lines.last);
  if (lines.first < lines.last) {
    const item::PotentialOptionLevels levels =
        item::GetItemPotentialOptionLevel(equip, item);
    for (size_t line = lines.first; line < lines.last; ++line) {
      out.lines[line] =
          wz::FindItemOptionLevel(equip.GetPotentialOption(line), levels[line]);
    }
  }
  if (!cash && part == std::to_underlying(BodyPart::kWeapon)) {
    out.soul = wz::FindItemOptionLevel(equip.option.soul_option,
                                       item::GetSoulOptionLevel(*item));
  }
  for (size_t socket = 0; socket < out.sockets.size(); ++socket) {
    if ((equip.option.socket_state & (kFilledSocketFlag << socket)) != 0) {
      out.sockets[socket] = wz::ItemOptionInfo::Get().GetSocketOption(
          equip.option.sockets[socket]);
    }
  }
  return out;
}

EquippedItem MakeEquippedWithOptions(const item::ItemSlotEquip& equip,
                                     const wz::ItemTemplate* item,
                                     const int16_t part, const int16_t position,
                                     const bool cash,
                                     const EquippedItemOptions& options) {
  return EquippedItem{
      .equip = &equip,
      .item = item,
      .part = part,
      .position = position,
      .cash = cash,
      .zero_beta_hidden = false,
      .options = options,
  };
}

EquippedItem MakeEquipped(const item::ItemSlotEquip& equip,
                          const wz::ItemTemplate* item, const int16_t part,
                          const int16_t position, const bool cash) {
  return MakeEquippedWithOptions(
      equip, item, part, position, cash,
      FindEquippedItemOptions(equip, item, part, cash));
}

EquippedItem MakeEquipped(const item::ItemSlotEquip& equip, const int16_t part,
                          const int16_t position, const bool cash) {
  return MakeEquipped(equip, wz::ItemInfo::Get().GetItem(equip.base.item_id),
                      part, position, cash);
}

// setItemID and jokerToSetItem of a template
struct SetKeys {
  int32_t set_item_id = 0;
  int32_t joker_to_set_item = 0;
};

SetKeys GetSetKeys(const wz::ItemTemplate* item) {
  if (item == nullptr) {
    return {};
  }
  if (const wz::EquipItem* equip = wz::ItemInfo::Get().GetEquipItem(*item)) {
    return {.set_item_id = equip->set_item_id,
            .joker_to_set_item = equip->joker_to_set_item};
  }
  return {.set_item_id = item->set_item_id(),
          .joker_to_set_item = item->joker_to_set_item()};
}

bool IsZeroBeta(const CharacterData& character) {
  return job::IsZeroJob(character.character_stat().job) &&
         character.zero_info().is_beta;
}

// SYSTEMTIME wDayOfWeek of Util::STGetNow 0xD935F0, UTC on this server
int32_t DayOfWeek(const int64_t now) {
  int64_t days = now / kMillisPerDay;
  if (now % kMillisPerDay < 0) {
    --days;
  }
  const int64_t day = (days + kEpochDayOfWeek) % kDaysPerWeek;
  return static_cast<int32_t>(day < 0 ? day + kDaysPerWeek : day);
}

// Additional::TCond<T>::CheckCondition (STAT_INC 0x1672560 and the others)
bool CheckCondition(const wz::EquipAdditionCondition* condition,
                    const CharacterStat& stat, const int32_t day_of_week) {
  if (condition == nullptr) {
    return true;
  }
  if (condition->level != 0 && int32_t{stat.level} < condition->level) {
    return false;
  }
  if (!condition->jobs.empty() &&
      !std::ranges::contains(condition->jobs, int32_t{stat.job})) {
    return false;
  }
  if (condition->week_days != 0 &&
      (condition->week_days & (1U << day_of_week)) == 0) {
    return false;
  }
  if (stat.str < condition->str || stat.dex < condition->dex ||
      stat.int_ < condition->int_ || stat.luk < condition->luk ||
      stat.craft_exp < condition->craft) {
    return false;
  }
  // CalcEquipItemQuality 0x98D800 is not ported and no item sets itemQuality
  return condition->item_quality <= wz::kNoItemQualityCondition;
}

void AddStatInc(AdditionalStatInc& out, const wz::StatIncAddition& block) {
  out.str += block.inc_str;
  out.dex += block.inc_dex;
  out.int_ += block.inc_int;
  out.luk += block.inc_luk;
  out.pad += block.inc_pad;
  out.mad += block.inc_mad;
  out.pdd += block.inc_pdd;
  out.mdd += block.inc_mdd;
  out.acc += block.inc_acc;
  out.eva += block.inc_eva;
  out.speed += block.inc_speed;
  out.jump += block.inc_jump;
  out.mhp += block.inc_mhp;
  out.mmp += block.inc_mmp;
  out.mhp_r += block.inc_mhp_r;
  out.mmp_r += block.inc_mmp_r;
}

// 0x169E45C .. 0x169E677: ceilf of one float multiply, through _ftol2
int32_t VariableStatValue(const float per_level, const int32_t levels) {
  const float value = per_level * static_cast<float>(levels);
  return static_cast<int32_t>(std::ceil(value));
}

void AddVariableStat(AdditionalStatInc& out, const wz::VariableStat& stat,
                     const int32_t levels) {
  out.pad += VariableStatValue(stat.inc_pad, levels);
  out.mad += VariableStatValue(stat.inc_mad, levels);
  out.pdd += VariableStatValue(stat.inc_pdd, levels);
  out.mdd += VariableStatValue(stat.inc_mdd, levels);
  out.acc += VariableStatValue(stat.inc_acc, levels);
  out.eva += VariableStatValue(stat.inc_eva, levels);
  out.str += VariableStatValue(stat.inc_str, levels);
  out.dex += VariableStatValue(stat.inc_dex, levels);
  out.int_ += VariableStatValue(stat.inc_int, levels);
  out.luk += VariableStatValue(stat.inc_luk, levels);
  out.mhp += VariableStatValue(stat.inc_mhp, levels);
  out.mmp += VariableStatValue(stat.inc_mmp, levels);
}

// The key=value pairs of a QuestEx record
template <typename Visit>
void ForEachQuestExPair(const std::string_view record, Visit visit) {
  size_t start = 0;
  while (start < record.size()) {
    size_t end = record.find(';', start);
    if (end == std::string_view::npos) {
      end = record.size();
    }
    const std::string_view pair = record.substr(start, end - start);
    if (const size_t equals = pair.find('=');
        equals != std::string_view::npos) {
      visit(pair.substr(0, equals), pair.substr(equals + 1));
    }
    start = end + 1;
  }
}

int32_t AtoI(const std::string_view text) {
  size_t first = 0;
  while (first < text.size() && (text[first] == ' ' || text[first] == '\t')) {
    ++first;
  }
  int32_t value = 0;
  const std::string_view digits = text.substr(first);
  std::from_chars(digits.data(), digits.data() + digits.size(), value);
  return value;
}

// CharacterData::InitEqpLevMinusInfo: part -> reduction, the last one wins
int32_t FindEqpLevMinus(const CharacterData& character, const int32_t part,
                        bool& found) {
  int32_t minus = 0;
  found = false;
  const std::span<const character::QuestRecordEx> records =
      character.quest_records_ex();
  for (auto record =
           std::ranges::lower_bound(records, kEqpLevMinusQuestFirst, {},
                                    &character::QuestRecordEx::quest_id);
       record != records.end() && record->quest_id <= kEqpLevMinusQuestLast;
       ++record) {
    ForEachQuestExPair(record->value, [&](std::string_view key,
                                          const std::string_view value) {
      if (!key.empty() && key.front() == 'p') {
        key.remove_prefix(1);
      }
      if (AtoI(key) != part || part == 0 ||
          value.size() != kEqpLevMinusValueLength) {
        return;
      }
      minus = AtoI(value.substr(kEqpLevMinusValueLength - kEqpLevMinusDigits));
      found = true;
    });
  }
  return minus;
}

// The flats and rates one item moves in get_real_equip
struct ItemStats {
  Quad flat;
  Quad rate;
};

// ApplyItemOption 0xD09890 and ApplyItemOptionR 0xD09950
void AddOption(ItemStats& out, const wz::ItemOptionLevelData* data) {
  if (data == nullptr) {
    return;
  }
  out.flat += {.str = data->inc_str(),
               .dex = data->inc_dex(),
               .int_ = data->inc_int(),
               .luk = data->inc_luk()};
  out.rate += {.str = data->inc_str_r(),
               .dex = data->inc_dex_r(),
               .int_ = data->inc_int_r(),
               .luk = data->inc_luk_r()};
}

// get_real_equip passes the soul to ApplyItemOptionR with the flats too
void AddSoul(ItemStats& out, const wz::ItemOptionLevelData* data) {
  if (data == nullptr) {
    return;
  }
  out.flat += {.str = data->inc_str() + data->inc_str_r(),
               .dex = data->inc_dex() + data->inc_dex_r(),
               .int_ = data->inc_int() + data->inc_int_r(),
               .luk = data->inc_luk() + data->inc_luk_r()};
}

// IsAbleToEquip 0x98B420 of one worn item, split so a pass only compares stats
struct EquipVerdict {
  Quad need{};
  Quad own{};
  // Every check but reqSTR .. reqLUK passes against the parts worn now
  bool able = true;
  bool compares_stats = false;
  // A normal part whose noPotentialFieldtype is the field type
  bool no_potential_field = false;
};

struct RealEquipState {
  const CharacterData& character;
  const CharacterStat& stat;
  inventory::LeftOutEquips left_out{};
  bool zero_job = false;
  bool zero_beta = false;
  int32_t level = 0;
  int32_t level_base = 0;
  // Field type 36 and the two dispel stats turn every option off
  bool item_options = false;
  int32_t field_type = 0;
  // The part 65 slot expiry (CharacterData +1759) has passed
  bool pendant_expired = false;
  // Indexed by part 1 .. 65
  std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> normal{};
  std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> cash{};
  // Their templates, looked up once per rebuild
  std::array<const wz::ItemTemplate*, kMaxStatBodyPart + 1> normal_item{};
  std::array<const wz::ItemTemplate*, kMaxStatBodyPart + 1> cash_item{};
  std::array<EquippedItemOptions, kMaxStatBodyPart + 1> normal_options{};
  std::array<bool, kMaxStatBodyPart + 1> normal_options_loaded{};
  // The raw NonBP array 5 slots 1500 .. 1513
  std::array<const item::ItemSlotEquip*, inventory::kZeroPartCount>
      zero_parts{};
  std::array<NonBpEquippedItem, kMaxNonBpEquippedItems> non_bp{};
  size_t non_bp_count = 0;
  // The fixpoint's checks of normal[], cash[] and non_bp[]
  std::array<EquipVerdict, kMaxStatBodyPart + 1> normal_verdict{};
  std::array<EquipVerdict, kMaxStatBodyPart + 1> cash_verdict{};
  std::array<EquipVerdict, kMaxNonBpEquippedItems> non_bp_verdict{};
  Quad base{};
  Quad flat{};
  Quad rate{};
  Quad amount{};
};

bool OptionsApply(const RealEquipState& state, const wz::ItemTemplate* item) {
  return item != nullptr && !IsNoPotentialFieldtype(item, state.field_type) &&
         state.item_options;
}

bool IsCountedEquip(const item::ItemSlotEquip& equip) {
  return equip.item.durability != 0 && !equip.IsVestige();
}

// The normal loop of get_real_equip for one counted part
ItemStats NormalItemStats(RealEquipState& state,
                          const item::ItemSlotEquip& equip,
                          const wz::ItemTemplate* item, const int16_t part) {
  ItemStats out;
  const bool counted = (equip.item.durability != 0 ||
                        equip.base.item_id == kAlwaysCountedItem) &&
                       !equip.IsVestige();
  if (!counted) {
    return out;
  }
  out.flat = EquipFlat(equip, item);
  out.rate = AllOf(equip.item.stat_r);
  if (!OptionsApply(state, item)) {
    return out;
  }
  const EquippedItemOptions options =
      FindEquippedItemOptions(equip, item, part, false);
  state.normal_options[part] = options;
  state.normal_options_loaded[part] = true;
  const bool zero_weapon = part == std::to_underlying(BodyPart::kWeapon) &&
                           item::IsZeroWeaponItem(equip.base.item_id);
  for (size_t line = options.first_line; line < options.last_line; ++line) {
    AddOption(out, options.lines[line]);
    if (zero_weapon) {
      AddOption(out, options.lines[line]);
    }
  }
  AddSoul(out, options.soul);
  for (const wz::ItemOptionLevelData* socket : options.sockets) {
    AddOption(out, socket);
  }
  return out;
}

// What a removal takes back, a Zero weapon's lines once and the soul always
ItemStats RemovedItemStats(const RealEquipState& state,
                           const item::ItemSlotEquip& equip,
                           const wz::ItemTemplate* item, const int16_t part,
                           const bool cash) {
  ItemStats out;
  out.flat = EquipFlat(equip, item);
  if (OptionsApply(state, item)) {
    const EquippedItemOptions options =
        FindEquippedItemOptions(equip, item, part, true);
    for (size_t line = options.first_line; line < options.last_line; ++line) {
      AddOption(out, options.lines[line]);
    }
    // Socket 2's rate is read through potential line 2's option id
    constexpr size_t kQuirkSocket = 2;
    for (size_t socket = 0; socket < options.sockets.size(); ++socket) {
      if (socket != kQuirkSocket) {
        AddOption(out, options.sockets[socket]);
        continue;
      }
      ItemStats flats;
      AddOption(flats, options.sockets[socket]);
      out.flat += flats.flat;
      if ((equip.option.socket_state & (kFilledSocketFlag << socket)) != 0) {
        ItemStats quirk;
        AddOption(quirk, wz::ItemOptionInfo::Get().GetSocketOption(
                             equip.GetPotentialOption(kQuirkSocket)));
        out.rate += quirk.rate;
      }
    }
  }
  if (!cash && item != nullptr &&
      part == std::to_underlying(BodyPart::kWeapon)) {
    AddSoul(out, wz::FindItemOptionLevel(equip.option.soul_option,
                                         item::GetSoulOptionLevel(*item)));
  }
  return out;
}

bool NonBpAddsFlat(const uint8_t array, const bool zero_beta) {
  if (array == kAndroidNonBpArray || array == kNoFlatNonBpArray3 ||
      array == kNoFlatNonBpArray6) {
    return false;
  }
  return array != kZeroNonBpArray || zero_beta;
}

// The QR 41907 set a Zero's 156 / 157 joker joins, 0 when unset or "0"
int32_t GetZeroJokerSet(const CharacterData& character) {
  const std::string_view record = character.GetQuest(kZeroJokerSetQuest);
  if (record.empty() || record == "0") {
    return 0;
  }
  return AtoI(record);
}

bool IsZeroJokerCategory(const int32_t item_id) {
  return std::ranges::contains(kZeroJokerCategories,
                               item_id / kCategoryDivisor);
}

// apply_joker_to_equipped_setitem 0x98B970: the joker's highest reqLevel set
std::pair<int32_t, bool> FindJokerSet(const CharacterData& character,
                                      const int32_t joker_id,
                                      std::span<const EquippedSetItem> sets) {
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const int32_t category = joker_id / kCategoryDivisor;
  int32_t best_level = -1;
  int32_t best_set = 0;
  for (const EquippedSetItem& set : sets) {
    int32_t candidate = 0;
    if (set.info->parts != 0) {
      for (const wz::SetItemPart& part : set.info->items) {
        if (part.item_ids.empty()) {
          continue;
        }
        if (part.item_ids.front() / kCategoryDivisor == category) {
          candidate = part.item_ids.front();
          break;
        }
      }
    } else {
      for (const wz::SetItemPart& part : set.info->items) {
        const auto found =
            std::ranges::find_if(part.item_ids, [category](const int32_t id) {
              return id / kCategoryDivisor == category;
            });
        if (found != part.item_ids.end()) {
          candidate = *found;
          break;
        }
      }
    }
    if (candidate == 0) {
      continue;
    }
    const wz::ItemTemplate* item = items.GetItem(candidate);
    const int32_t level = item != nullptr ? item->req_level() : 0;
    if (best_level < level ||
        (best_level == level && best_set < set.info->set_item_id)) {
      best_level = level;
      best_set = set.info->set_item_id;
    }
  }
  if (IsZeroJokerCategory(joker_id)) {
    if (const int32_t set_id = GetZeroJokerSet(character); set_id != 0) {
      const wz::ItemTemplate* item = items.GetItem(joker_id);
      best_level = item != nullptr ? item->req_level() : 0;
      best_set = set_id;
    }
  }
  return {best_set, best_level >= 0};
}

class SetCounter {
 public:
  explicit SetCounter(EquippedSetItems& out) : out_(out) {}

  // ZMap GetAt, made on first use. A set with no SETITEMINFO is left out
  EquippedSetItem* Get(const int32_t set_id) {
    for (size_t i = 0; i < out_.count; ++i) {
      if (out_.sets[i].info->set_item_id == set_id) {
        return &out_.sets[i];
      }
    }
    const wz::SetItemInfo* info = wz::ItemInfo::Get().GetSetItemInfo(set_id);
    if (info == nullptr || out_.count >= out_.sets.size()) {
      return nullptr;
    }
    out_.sets[out_.count] = EquippedSetItem{.info = info, .count = 0};
    return &out_.sets[out_.count++];
  }

  // The head of the first parts list holding item_id, 0 for none
  static int32_t HeadOf(const wz::SetItemInfo& info, const int32_t item_id) {
    for (const wz::SetItemPart& part : info.items) {
      if (!part.item_ids.empty() &&
          std::ranges::contains(part.item_ids, item_id)) {
        return part.item_ids.front();
      }
    }
    return 0;
  }

  // False when the head of item_id's parts list is counted already
  bool TakeHead(const wz::SetItemInfo& info, const int32_t item_id) {
    if (info.parts == 0) {
      return true;
    }
    const int32_t head = HeadOf(info, item_id);
    if (head == 0) {
      return true;
    }
    if (std::ranges::contains(std::span(heads_).first(head_count_), head)) {
      return false;
    }
    if (head_count_ < heads_.size()) {
      heads_[head_count_++] = head;
    }
    return true;
  }

  // One set item, with SetEquippedSetItem 0x168B570's head rule or without
  void Add(const int32_t set_id, const int32_t item_id, const bool head_rule) {
    EquippedSetItem* set = Get(set_id);
    if (set == nullptr) {
      return;
    }
    if (head_rule && !TakeHead(*set->info, item_id)) {
      return;
    }
    ++set->count;
  }

  void AddJokers(const CharacterData& character,
                 const std::span<const int32_t> jokers) {
    for (const int32_t joker : jokers) {
      const auto [set_id, found] = FindJokerSet(character, joker, out_.view());
      if (!found) {
        continue;
      }
      if (EquippedSetItem* set = Get(set_id)) {
        ++set->count;
      }
    }
  }

 private:
  EquippedSetItems& out_;
  std::array<int32_t, kMaxEquippedItems + kMaxNonBpEquippedItems> heads_{};
  size_t head_count_ = 0;
};

// Jokers one set pass collects for apply_joker_to_equipped_setitem 0x98B970
struct JokerList {
  std::array<int32_t, kMaxEquippedItems + kMaxNonBpEquippedItems> ids{};
  size_t count = 0;

  void Add(const int32_t item_id) {
    if (count < ids.size()) {
      ids[count++] = item_id;
    }
  }
  [[nodiscard]] std::span<const int32_t> view() const {
    return std::span(ids).first(count);
  }
};

// One item of a set pass. Only CheckEquippedSetItem reads QR 41907 jokers
void CountSetItem(const CharacterData& character, SetCounter& counter,
                  JokerList& jokers, const item::ItemSlotEquip& equip,
                  const wz::ItemTemplate* item, const bool check_pass) {
  const int32_t item_id = equip.base.item_id;
  const SetKeys keys = GetSetKeys(item);
  if (keys.set_item_id != 0) {
    counter.Add(keys.set_item_id, item_id, check_pass);
    return;
  }
  if (keys.joker_to_set_item != 0 &&
      (!check_pass || item_id / kItemPrefixDivisor == kEquipItemPrefix)) {
    jokers.Add(item_id);
    return;
  }
  if (check_pass && IsZeroJokerCategory(item_id) &&
      GetZeroJokerSet(character) != 0) {
    jokers.Add(item_id);
  }
}

const wz::ItemTemplate* PetTemplate(const item::ItemSlotPet& pet) {
  return wz::ItemInfo::Get().GetItem(pet.base.item_id);
}

// get_real_equip's NonBP array 5 slot, or the linked alpha cash part
const item::ItemSlotEquip* ZeroBetaPart(
    const CharacterData& character,
    const std::span<const item::ItemSlotEquip* const> zero_parts,
    const std::span<const item::ItemSlotEquip* const> cash,
    const size_t index) {
  if (zero_parts[index] != nullptr) {
    return zero_parts[index];
  }
  if ((character.zero_info().zero_link_cash_part & (1U << index)) == 0) {
    return nullptr;
  }
  return cash[static_cast<size_t>(inventory::kZeroPartBodyParts[index])];
}

// get_real_equip's set map: no head rule, normal and cash jokers, pets once
EquippedSetItems CountRealEquipSets(const RealEquipState& state) {
  EquippedSetItems out;
  SetCounter counter(out);
  JokerList jokers;
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    if (const item::ItemSlotEquip* equip = state.normal[part]) {
      CountSetItem(state.character, counter, jokers, *equip,
                   state.normal_item[part], false);
    }
  }
  if (state.zero_beta) {
    for (size_t i = 0; i < state.zero_parts.size(); ++i) {
      if (const item::ItemSlotEquip* equip =
              ZeroBetaPart(state.character, state.zero_parts, state.cash, i)) {
        CountSetItem(state.character, counter, jokers, *equip,
                     items.GetItem(equip->base.item_id), false);
      }
    }
  } else {
    for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
      if (const item::ItemSlotEquip* equip = state.cash[part]) {
        CountSetItem(state.character, counter, jokers, *equip,
                     state.cash_item[part], false);
      }
    }
  }
  counter.AddJokers(state.character, jokers.view());
  std::array<int32_t, kActivePetCount> pet_ids{};
  size_t pet_count = 0;
  for (int32_t index = 0; index < kActivePetCount; ++index) {
    const item::ItemSlotPet* pet =
        inventory::FindActivePet(state.character, index);
    if (pet == nullptr) {
      continue;
    }
    const wz::ItemTemplate* item = PetTemplate(*pet);
    if (item == nullptr || item->set_item_id() == 0 ||
        std::ranges::contains(std::span(pet_ids).first(pet_count),
                              pet->base.item_id)) {
      continue;
    }
    pet_ids[pet_count++] = pet->base.item_id;
    counter.Add(item->set_item_id(), pet->base.item_id, false);
  }
  return out;
}

Quad CashItemOptionBase(const item::ItemSlotEquip& equip) {
  Quad out;
  for (const int32_t option : equip.cash_item_option.options) {
    const int32_t value = item::CashItemOption::GetCashItemOptionValue(option);
    switch (item::CashItemOption::GetCashItemOptionType(option)) {
      case item::CashItemOptionType::kInt:
        out.int_ += value;
        break;
      case item::CashItemOptionType::kDex:
        out.dex += value;
        break;
      case item::CashItemOptionType::kStr:
        out.str += value;
        break;
      case item::CashItemOptionType::kLuk:
        out.luk += value;
        break;
      default:
        break;
    }
  }
  return out;
}

int32_t GetEquipLevelBonus(const CharacterData& character) {
  int32_t best = 0;
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  character.inventory(inventory::InventoryType::kCash)
      .ForEachItem([&](const inventory::InventoryItem& slot) {
        if (slot.position < 1) {
          return;
        }
        const int32_t item_id = item::Base(slot.item).item_id;
        if (item_id / kCategoryDivisor != kEquipLevelItemCategory) {
          return;
        }
        if (const wz::ItemTemplate* item = items.GetItem(item_id)) {
          best = std::max(best, item->inc_lev());
        }
      });
  return best;
}

// IsAbleToEquip 0x98B420 with every reqSTR .. reqLUK met, and those needs
EquipVerdict CheckAllButStats(const RealEquipState& state,
                              const item::ItemSlotEquip& equip,
                              const wz::ItemTemplate* item,
                              const int32_t check_part,
                              const character::Gender gender,
                              const item::ItemSlotPet* pet,
                              const int32_t position) {
  EquipVerdict out;
  // The client never holds an id Item.wz lacks. The server keeps it on
  if (item == nullptr) {
    return out;
  }
  const CharacterStat& stat = state.stat;
  const wz::EquipItem* found = wz::ItemInfo::Get().GetEquipItem(*item);
  const wz::EquipItem made =
      found != nullptr ? wz::EquipItem{} : wz::MakeEquipItem(*item);
  const wz::EquipItem& entry = found != nullptr ? *found : made;
  const auto part_id = [&state](const BodyPart part) {
    const item::ItemSlotEquip* worn =
        state.normal[static_cast<size_t>(std::to_underlying(part))];
    return worn != nullptr ? worn->base.item_id : 0;
  };
  const int32_t level =
      std::max(state.level + GetEqpLevMinus(state.character,
                                            static_cast<int16_t>(check_part),
                                            equip.base.item_id),
               state.level_base);
  constexpr int32_t kAnyStat = std::numeric_limits<int32_t>::max();
  out.able = inventory::IsAbleToEquip(
      entry, equip,
      inventory::EquipCheck{
          .gender = gender,
          .level = level,
          .job = stat.job,
          .sub_job = stat.sub_job,
          .str = kAnyStat,
          .dex = kAnyStat,
          .int_ = kAnyStat,
          .luk = kAnyStat,
          .pop = stat.pop,
          .pvp_grade = stat.pvp_grade,
          .pet = pet,
          .weapon_item_id = part_id(BodyPart::kWeapon),
          .android_item_id = part_id(BodyPart::kAndroid),
          .machine_heart_item_id = part_id(BodyPart::kMachineHeart),
          .position = position,
      });
  out.compares_stats = inventory::ChecksEquipStats(stat.job);
  out.need = {.str = entry.req_str,
              .dex = entry.req_dex,
              .int_ = entry.req_int,
              .luk = entry.req_luk};
  out.own = EquipFlat(equip, item);
  return out;
}

// IsAbleToEquip on the totals without the item's own STR .. LUK
bool PassesNow(const RealEquipState& state, const EquipVerdict& verdict) {
  if (!verdict.able) {
    return false;
  }
  if (!verdict.compares_stats) {
    return true;
  }
  const Quad total = state.base + state.flat;
  return total.str - verdict.own.str >= verdict.need.str &&
         total.dex - verdict.own.dex >= verdict.need.dex &&
         total.int_ - verdict.own.int_ >= verdict.need.int_ &&
         total.luk - verdict.own.luk >= verdict.need.luk;
}

character::Gender NonBpGender(const RealEquipState& state,
                              const uint8_t array) {
  if (array == kAndroidNonBpArray) {
    return character::Gender::kNone;
  }
  if (array == kZeroNonBpArray) {
    return character::Gender::kFemale;
  }
  return static_cast<character::Gender>(state.stat.gender);
}

// Every check a pass repeats depends on the weapon, android and heart worn
void CheckWornItems(RealEquipState& state) {
  const auto gender = static_cast<character::Gender>(state.stat.gender);
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    const item::ItemSlotEquip* normal = state.normal[part];
    const item::ItemSlotEquip* cash = state.cash[part];
    if (normal == nullptr && cash == nullptr) {
      continue;
    }
    const item::ItemSlotPet* pet =
        inventory::GetActivePetForPetEquip(state.character, part);
    if (normal != nullptr) {
      const wz::ItemTemplate* item = state.normal_item[part];
      EquipVerdict& verdict = state.normal_verdict[part];
      verdict = CheckAllButStats(state, *normal, item, part, gender, pet,
                                 inventory::kNormalEquipCheckPosition);
      verdict.no_potential_field =
          IsNoPotentialFieldtype(item, state.field_type);
    }
    if (cash != nullptr) {
      state.cash_verdict[part] = CheckAllButStats(
          state, *cash, state.cash_item[part], part, gender, pet, part);
    }
  }
  for (size_t i = 0; i < state.non_bp_count; ++i) {
    const NonBpEquippedItem& worn = state.non_bp[i];
    if (worn.real) {
      state.non_bp_verdict[i] = CheckAllButStats(
          state, *worn.worn.equip, worn.worn.item, worn.worn.part,
          NonBpGender(state, worn.array), nullptr, worn.worn.part);
    }
  }
}

bool IsPairedPart(const int16_t part) {
  return part == std::to_underlying(BodyPart::kWeapon) ||
         part == std::to_underlying(BodyPart::kAndroid) ||
         part == std::to_underlying(BodyPart::kMachineHeart);
}

void RecomputeAmount(RealEquipState& state) {
  state.amount = PercentOf(state.flat + state.base, state.rate);
  state.flat += state.amount;
}

// After a refusal: the flats, the amounts and options. stat_r stays
void TakeBack(RealEquipState& state, const item::ItemSlotEquip& equip,
              const wz::ItemTemplate* item, const int16_t part,
              const bool cash) {
  const ItemStats removed = RemovedItemStats(state, equip, item, part, cash);
  state.flat -= removed.flat;
  if (item == nullptr) {
    return;
  }
  state.flat -= state.amount;
  state.rate -= removed.rate;
  RecomputeAmount(state);
}

// One pass over parts 1 .. 65 that takes off the first refused item
bool RemoveOneBodyPartItem(RealEquipState& state) {
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    if (const item::ItemSlotEquip* equip = state.normal[part]) {
      const EquipVerdict& verdict = state.normal_verdict[part];
      if (verdict.no_potential_field || !PassesNow(state, verdict)) {
        TakeBack(state, *equip, state.normal_item[part], part, false);
        state.normal[part] = nullptr;
        if (IsPairedPart(part)) {
          CheckWornItems(state);
        }
        return true;
      }
    }
    if (const item::ItemSlotEquip* equip = state.cash[part]) {
      const wz::ItemTemplate* item = state.cash_item[part];
      bool refused = !PassesNow(state, state.cash_verdict[part]);
      const int32_t item_id = equip->base.item_id;
      if (part == std::to_underlying(BodyPart::kWeapon) &&
          item_id / kCashWeaponDivisor == kCashWeaponPrefix &&
          state.normal[part] == nullptr) {
        refused = true;
      }
      if (part == std::to_underlying(BodyPart::kShield) &&
          equip->base.IsCashItem() && state.normal[part] == nullptr) {
        refused = true;
      }
      if (refused) {
        TakeBack(state, *equip, item, part, true);
        state.cash[part] = nullptr;
        return true;
      }
    }
  }
  return false;
}

// The NonBP pass: at most one removal per array, no new amounts
bool RemoveNonBpItems(RealEquipState& state) {
  bool removed = false;
  std::array<bool, kNonBpEquipArrayCount> array_done{};
  for (size_t i = 0; i < state.non_bp_count; ++i) {
    NonBpEquippedItem& worn = state.non_bp[i];
    if (!worn.real || array_done[worn.array] ||
        PassesNow(state, state.non_bp_verdict[i])) {
      continue;
    }
    worn.real = false;
    array_done[worn.array] = true;
    removed = true;
    if (worn.array != kAndroidNonBpArray && worn.array != kZeroNonBpArray) {
      state.flat -= EquipFlat(*worn.worn.equip, worn.worn.item);
    }
  }
  return removed;
}

Quad BaseStats(const RealEquipInput& input, const CharacterStat& stat) {
  Quad base{
      .str = stat.str, .dex = stat.dex, .int_ = stat.int_, .luk = stat.luk};
  if (input.psd != nullptr) {
    const PassiveSkillData& psd = *input.psd;
    base += {.str = psd.str_x + Percent(psd.lv2str, stat.level),
             .dex = psd.dex_x + Percent(psd.lv2dex, stat.level),
             .int_ = psd.int_x + Percent(psd.lv2int, stat.level),
             .luk = psd.luk_x + Percent(psd.lv2luk, stat.level)};
  }
  if (input.temporary != nullptr) {
    const TemporaryStats& temporary = *input.temporary;
    base += {.str = temporary.GetValue(CTS::kSTR),
             .dex = temporary.GetValue(CTS::kDEX),
             .int_ = temporary.GetValue(CTS::kINT),
             .luk = temporary.GetValue(CTS::kLUK)};
    const int32_t stat_up = temporary.GetValue(CTS::kBasicStatUp);
    base += {.str = Percent(stat.str, stat_up),
             .dex = Percent(stat.dex, stat_up),
             .int_ = Percent(stat.int_, stat_up),
             .luk = Percent(stat.luk, stat_up)};
    if (const int32_t all = temporary.GetValue(CTS::kIndieAllStat); all > 0) {
      base += AllOf(all);
    }
    base += {.str = std::max(temporary.GetValue(CTS::kIndieSTR), 0),
             .dex = std::max(temporary.GetValue(CTS::kIndieDEX), 0),
             .int_ = std::max(temporary.GetValue(CTS::kIndieINT), 0),
             .luk = std::max(temporary.GetValue(CTS::kIndieLUK), 0)};
  }
  if (input.additional != nullptr) {
    const AdditionalStatInc& inc = input.additional->stat_inc;
    base += {.str = inc.str, .dex = inc.dex, .int_ = inc.int_, .luk = inc.luk};
  }
  return base;
}

constexpr std::array<size_t, kNonBpEquipArrayCount> MakeNonBpSlotOffsets() {
  std::array<size_t, kNonBpEquipArrayCount> offsets{};
  size_t next = 0;
  for (size_t array = 0; array < kNonBpEquipArrayCount; ++array) {
    offsets[array] = next;
    next += static_cast<size_t>(inventory::kNonBpEquipEnd[array] -
                                inventory::kNonBpEquipFirst[array]);
  }
  return offsets;
}
constexpr auto kNonBpSlotOffsets = MakeNonBpSlotOffsets();

struct WornEquipScan {
  std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> normal{};
  std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> cash{};
  std::array<const item::ItemSlotEquip*, kMaxNonBpEquippedItems> non_bp{};
};

WornEquipScan ScanWornEquips(const inventory::Inventory& equips,
                             const inventory::LeftOutEquips left_out) {
  WornEquipScan scan;
  equips.ForEachItem([&](const inventory::InventoryItem& entry) {
    if (entry.position >= 0 ||
        std::ranges::contains(left_out, entry.position)) {
      return;
    }
    const auto* equip = std::get_if<item::ItemSlotEquip>(&entry.item);
    if (equip == nullptr) {
      return;
    }
    const int32_t abs_pos = -static_cast<int32_t>(entry.position);
    if (abs_pos <= kMaxStatBodyPart) {
      scan.normal[static_cast<size_t>(abs_pos)] = equip;
      return;
    }
    if (abs_pos > inventory::kCashEquipOffset &&
        abs_pos <= inventory::kCashEquipOffset + kMaxStatBodyPart) {
      scan.cash[static_cast<size_t>(abs_pos - inventory::kCashEquipOffset)] =
          equip;
      return;
    }
    for (size_t array = 0; array < kNonBpEquipArrayCount; ++array) {
      if (abs_pos >= inventory::kNonBpEquipFirst[array] &&
          abs_pos < inventory::kNonBpEquipEnd[array]) {
        const size_t slot =
            kNonBpSlotOffsets[array] +
            static_cast<size_t>(abs_pos - inventory::kNonBpEquipFirst[array]);
        if (slot < scan.non_bp.size()) {
          scan.non_bp[slot] = equip;
        }
        return;
      }
    }
  });
  return scan;
}

// The NonBP loop: every slot is real (array 4 only with CheckBitsCase)
void LoadNonBp(RealEquipState& state, const WornEquipScan& scan,
               const bool bits_case) {
  for (size_t array = 0; array < kNonBpEquipArrayCount; ++array) {
    const auto array_index = static_cast<uint8_t>(array);
    if (array_index == kBitsNonBpArray && !bits_case) {
      continue;
    }
    const bool adds_flat = NonBpAddsFlat(array_index, state.zero_beta);
    for (int16_t position = inventory::kNonBpEquipFirst[array];
         position < inventory::kNonBpEquipEnd[array]; ++position) {
      const size_t slot =
          kNonBpSlotOffsets[array] +
          static_cast<size_t>(position - inventory::kNonBpEquipFirst[array]);
      const item::ItemSlotEquip* equip =
          slot < scan.non_bp.size() ? scan.non_bp[slot] : nullptr;
      if (array_index == kZeroNonBpArray) {
        state.zero_parts[static_cast<size_t>(
            position - inventory::kZeroPartFirst)] = equip;
      }
      const wz::ItemTemplate* counted_item = nullptr;
      if (equip != nullptr && state.non_bp_count < state.non_bp.size()) {
        NonBpEquippedItem& added = state.non_bp[state.non_bp_count++];
        added = NonBpEquippedItem{
            .worn = MakeEquipped(*equip, position,
                                 static_cast<int16_t>(-position), false),
            .array = array_index,
            .real = true};
        counted_item = added.worn.item;
      }
      if (!adds_flat) {
        continue;
      }
      const item::ItemSlotEquip* counted = equip;
      if (counted == nullptr && array_index == kZeroNonBpArray) {
        const auto zero_index =
            static_cast<size_t>(position - inventory::kZeroPartFirst);
        counted = ZeroBetaPart(state.character, state.zero_parts, state.cash,
                               zero_index);
        if (counted != nullptr) {
          counted_item = state.cash_item[static_cast<size_t>(
              inventory::kZeroPartBodyParts[zero_index])];
        }
      } else if (counted != nullptr && counted_item == nullptr) {
        counted_item = wz::ItemInfo::Get().GetItem(counted->base.item_id);
      }
      if (counted != nullptr && IsCountedEquip(*counted)) {
        state.flat += EquipFlat(*counted, counted_item);
      }
    }
  }
}

}  // namespace

AdditionalItemEffect ValidateAdditionalItemEffect(
    const CharacterData& character, const int64_t now) {
  AdditionalItemEffect out;
  const CharacterStat& stat = character.character_stat();
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> worn{};
  equips.ForEachItem([&](const inventory::InventoryItem& entry) {
    if (entry.position >= 0) {
      return;
    }
    const int32_t part = -static_cast<int32_t>(entry.position);
    if (part <= kMaxStatBodyPart) {
      worn[static_cast<size_t>(part)] =
          std::get_if<item::ItemSlotEquip>(&entry.item);
    }
  });
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const int32_t day = DayOfWeek(now);
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    const item::ItemSlotEquip* equip = worn[static_cast<size_t>(part)];
    if (equip == nullptr || !IsCountedEquip(*equip)) {
      continue;
    }
    const int32_t item_id = equip->base.item_id;
    const wz::ItemTemplate* item = items.GetItem(item_id);
    if (item == nullptr) {
      continue;
    }
    if (const wz::VariableStat* variable = items.GetVariableStat(item_id)) {
      const int32_t levels =
          std::min<int32_t>(stat.level, kVariableStatMaxLevel) -
          item->req_level() + static_cast<uint8_t>(item->reduce_req());
      AddVariableStat(out.stat_inc, *variable, levels);
    }
    // 0x169E686: every group listing the item adds its nCUC (+83)
    for (const wz::EquipUpgradeItem& listed :
         items.GetEquipUpgradeItems(item_id)) {
      out.equip_upgrade.Add(listed.group, equip->item.cuc);
    }
    const wz::EquipAddition* addition = items.GetEquipAddition(item_id);
    if (addition == nullptr) {
      continue;
    }
    out.unread_elem_boost =
        out.unread_elem_boost || addition->unread_elem_boost;
    if (addition->skill &&
        CheckCondition(addition->skill->condition, stat, day) &&
        out.skill_count < out.skill_entries.size()) {
      out.skill_entries[out.skill_count++] =
          AdditionalSkill{.skill_id = addition->skill->skill_id,
                          .level = addition->skill->level};
    }
    if (addition->mob_category &&
        CheckCondition(addition->mob_category->condition, stat, day)) {
      const int32_t category = addition->mob_category->category;
      if (category > 0 && std::cmp_less(category, kAdditionalTableSize)) {
        out.mob_category_damage[static_cast<size_t>(category)] +=
            addition->mob_category->damage;
      }
    }
    if (addition->elem_boost &&
        CheckCondition(addition->elem_boost->condition, stat, day)) {
      const int32_t element = addition->elem_boost->element;
      if (element >= 0 && std::cmp_less(element, kAdditionalTableSize)) {
        out.elem_boost[static_cast<size_t>(element)] +=
            addition->elem_boost->value;
      }
    }
    if (addition->critical &&
        CheckCondition(addition->critical->condition, stat, day)) {
      out.critical_prob += addition->critical->prob;
      out.critical_damage += addition->critical->damage;
    }
    if (addition->boss &&
        CheckCondition(addition->boss->condition, stat, day)) {
      out.boss_prob += addition->boss->prob;
      out.boss_damage += addition->boss->damage;
    }
    if (addition->stat_inc &&
        CheckCondition(addition->stat_inc->condition, stat, day)) {
      AddStatInc(out.stat_inc, *addition->stat_inc);
    }
    if (addition->knockback &&
        CheckCondition(addition->knockback->condition, stat, day)) {
      out.knockback_prob += addition->knockback->prob;
    }
  }
  return out;
}

int32_t GetEqpLevMinus(const CharacterData& character, const int16_t part,
                       const int32_t item_id) {
  int32_t key = part;
  if (part == std::to_underlying(BodyPart::kClothes) && item_id != 0 &&
      item_id / kCategoryDivisor == kOverallCategory) {
    bool found_clothes = false;
    bool found_pants = false;
    const int32_t clothes = FindEqpLevMinus(character, part, found_clothes);
    const int32_t pants = FindEqpLevMinus(
        character, int32_t{std::to_underlying(BodyPart::kPants)}, found_pants);
    key =
        clothes <= pants ? int32_t{std::to_underlying(BodyPart::kPants)} : part;
  }
  bool found = false;
  return FindEqpLevMinus(character, key, found);
}

bool CheckBitsCase(const CharacterData& character) {
  std::string_view e;
  std::string_view c;
  ForEachQuestExPair(
      character.GetQuestExValue(inventory::kBitsCaseQuest),
      [&](const std::string_view key, const std::string_view value) {
        if (key == "e") {
          e = value;
        } else if (key == "c") {
          c = value;
        }
      });
  if (e.empty() || AtoI(e) == 0) {
    return false;
  }
  return inventory::GetItemCount(character,
                                 inventory::kBitsCaseItemBase + AtoI(c)) > 0;
}

const EquippedItem* EquippedItems::Find(const int16_t part,
                                        const bool cash) const {
  for (const EquippedItem& item : view()) {
    if (item.part == part && item.cash == cash) {
      return &item;
    }
  }
  return nullptr;
}

const EquippedSetItem* EquippedSetItems::Find(const int32_t set_item_id) const {
  for (const EquippedSetItem& set : view()) {
    if (set.info->set_item_id == set_item_id) {
      return &set;
    }
  }
  return nullptr;
}

EquippedItems GetRealEquip(const RealEquipInput& input) {
  const CharacterData& character = input.character;
  const CharacterStat& stat = character.character_stat();
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  RealEquipState state{
      .character = character, .stat = stat, .left_out = input.left_out};
  state.zero_job = job::IsZeroJob(stat.job);
  state.zero_beta = IsZeroBeta(character);
  state.field_type = input.options.field_type;
  state.item_options = input.options.field_type != kFieldTypePvp &&
                       input.options.dispel_item_option == 0 &&
                       input.options.dispel_item_option_by_field == 0;
  state.pendant_expired = character.ex().equip_ext_expire < input.options.now;
  state.level = stat.level;
  int32_t empress_might = 0;
  for (const skill::SkillId skill_id : kEmpressMightSkills) {
    const LearnedSkill learned =
        GetLearnedSkill(character, skill::SkillIdValue(skill_id));
    if (learned.learned()) {
      empress_might += learned.data().x();
    }
  }
  state.level_base = stat.level + GetEquipLevelBonus(character) + empress_might;
  state.base = BaseStats(input, stat);

  const WornEquipScan scan = ScanWornEquips(equips, state.left_out);
  const wz::ItemInfo& items = wz::ItemInfo::Get();
  const auto shield = std::to_underlying(BodyPart::kShield);
  const auto weapon = std::to_underlying(BodyPart::kWeapon);
  const auto pendant = std::to_underlying(BodyPart::kPendant2);
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    if (state.zero_job && part == shield) {
      continue;
    }
    const int16_t raw_part = state.zero_beta && part == weapon ? shield : part;
    const item::ItemSlotEquip* equip =
        scan.normal[static_cast<size_t>(raw_part)];
    if (equip == nullptr) {
      continue;
    }
    state.normal[part] = equip;
    state.normal_item[part] = items.GetItem(equip->base.item_id);
    const ItemStats stats =
        NormalItemStats(state, *equip, state.normal_item[part], part);
    state.flat += stats.flat;
    state.rate += stats.rate;
  }
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    const item::ItemSlotEquip* equip = scan.cash[static_cast<size_t>(part)];
    if (equip == nullptr) {
      continue;
    }
    state.cash[part] = equip;
    state.cash_item[part] = items.GetItem(equip->base.item_id);
    if ((part == pendant && state.pendant_expired) || state.zero_beta ||
        !IsCountedEquip(*equip)) {
      continue;
    }
    state.flat += EquipFlat(*equip, state.cash_item[part]);
  }
  const bool bits_case = CheckBitsCase(character);
  LoadNonBp(state, scan, bits_case);

  ForEachActiveSetEffect(
      CountRealEquipSets(state),
      [&state](const EquippedSetItem&, const wz::SetItemEffect& effect) {
        state.flat += Quad{.str = effect.inc_str,
                           .dex = effect.inc_dex,
                           .int_ = effect.inc_int,
                           .luk = effect.inc_luk} +
                      AllOf(effect.inc_all_stat);
      });
  if (state.zero_beta) {
    for (size_t i = 0; i < state.zero_parts.size(); ++i) {
      if (const item::ItemSlotEquip* equip =
              ZeroBetaPart(character, state.zero_parts, state.cash, i)) {
        state.base += CashItemOptionBase(*equip);
      }
    }
  } else {
    for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
      const item::ItemSlotEquip* equip = state.cash[part];
      const bool expired_pendant = part == pendant && state.pendant_expired;
      if (equip != nullptr && !expired_pendant) {
        state.base += CashItemOptionBase(*equip);
      }
    }
  }
  if (input.psd != nullptr) {
    const PassiveSkillData& psd = *input.psd;
    state.rate += {.str = psd.str_r,
                   .dex = psd.dex_r,
                   .int_ = psd.int_r,
                   .luk = psd.luk_r};
  }
  const character::CoreAura& aura = character.ex().core_aura;
  state.flat +=
      {.str = aura.str, .dex = aura.dex, .int_ = aura.int_, .luk = aura.luk};
  RecomputeAmount(state);
  if (input.psd != nullptr) {
    const PassiveSkillData& psd = *input.psd;
    state.base += {.str = psd.str_fx + Percent(psd.dex2str, stat.dex),
                   .dex = psd.dex_fx + Percent(psd.str2dex, stat.str) +
                          Percent(psd.luk2dex, stat.luk),
                   .int_ = psd.int_fx,
                   .luk = psd.luk_fx + Percent(psd.int2luk, stat.int_)};
  }

  CheckWornItems(state);
  bool removed = true;
  while (removed) {
    removed = RemoveOneBodyPartItem(state);
    removed = RemoveNonBpItems(state) || removed;
  }

  EquippedItems out;
  out.character = &character;
  out.bits_case = bits_case;
  out.pendant_expired = state.pendant_expired;
  if (input.additional != nullptr) {
    out.stat_inc = input.additional->stat_inc;
    out.unread_elem_boost = input.additional->unread_elem_boost;
  }
  const bool has_android = state.normal[static_cast<size_t>(std::to_underlying(
                               BodyPart::kAndroid))] != nullptr;
  std::array<bool, kMaxStatBodyPart + 1> raw_used{};
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    const item::ItemSlotEquip* real = state.normal[part];
    // BasicStat::SetFrom 0xD22540 skips these two on the normal parts
    const bool expired_pendant = part == pendant && state.pendant_expired;
    const bool lone_heart =
        part == std::to_underlying(BodyPart::kMachineHeart) && !has_android;
    const bool kept = real != nullptr && !expired_pendant && !lone_heart;
    if (!kept) {
      continue;
    }
    const int16_t raw_part = state.zero_beta && part == weapon ? shield : part;
    raw_used[static_cast<size_t>(raw_part)] = true;
    out.items[out.count++] =
        state.normal_options_loaded[part]
            ? MakeEquippedWithOptions(*real, state.normal_item[part], part,
                                      static_cast<int16_t>(-raw_part), false,
                                      state.normal_options[part])
            : MakeEquipped(*real, state.normal_item[part], part,
                           static_cast<int16_t>(-raw_part), false);
  }
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    const item::ItemSlotEquip* raw = scan.normal[static_cast<size_t>(part)];
    if (raw != nullptr && !raw_used[static_cast<size_t>(part)]) {
      out.left_out_items[out.left_out_count++] =
          MakeEquipped(*raw, part, static_cast<int16_t>(-part), false);
    }
  }
  for (int16_t part = 1; part <= kMaxStatBodyPart; ++part) {
    if (const item::ItemSlotEquip* real = state.cash[part]) {
      EquippedItem worn = MakeEquipped(
          *real, state.cash_item[part], part,
          static_cast<int16_t>(-(inventory::kCashEquipOffset + part)), true);
      worn.zero_beta_hidden = state.zero_beta && !IsPetWearPart(part);
      out.items[out.count++] = worn;
    }
  }
  for (size_t i = 0; i < state.non_bp_count; ++i) {
    out.non_bp_items[out.non_bp_count++] = state.non_bp[i];
  }
  return out;
}

EquippedItems GetRealEquip(const CharacterData& character, const int64_t now) {
  const AdditionalItemEffect additional =
      ValidateAdditionalItemEffect(character, now);
  return GetRealEquip(RealEquipInput{.character = character,
                                     .additional = &additional,
                                     .options = {.now = now}});
}

EquippedSetItems CheckEquippedSetItem(const CharacterData& character,
                                      const EquippedItems& equipped) {
  EquippedSetItems out;
  SetCounter counter(out);
  JokerList jokers;
  const auto pendant = std::to_underlying(BodyPart::kPendant2);
  for (const EquippedItem& worn : equipped.view()) {
    if (!worn.cash) {
      CountSetItem(character, counter, jokers, *worn.equip, worn.item, true);
    }
  }
  if (IsZeroBeta(character)) {
    std::array<const item::ItemSlotEquip*, inventory::kZeroPartCount>
        zero_parts{};
    for (const NonBpEquippedItem& worn : equipped.non_bp()) {
      if (worn.array == kZeroNonBpArray && worn.real) {
        zero_parts[static_cast<size_t>(
            worn.worn.part - inventory::kZeroPartFirst)] = worn.worn.equip;
      }
    }
    std::array<const item::ItemSlotEquip*, kMaxStatBodyPart + 1> cash{};
    for (const EquippedItem& worn : equipped.view()) {
      if (worn.cash) {
        cash[static_cast<size_t>(worn.part)] = worn.equip;
      }
    }
    const wz::ItemInfo& items = wz::ItemInfo::Get();
    for (size_t i = 0; i < zero_parts.size(); ++i) {
      if (const item::ItemSlotEquip* equip =
              ZeroBetaPart(character, zero_parts, cash, i)) {
        CountSetItem(character, counter, jokers, *equip,
                     items.GetItem(equip->base.item_id), true);
      }
    }
  } else {
    for (const EquippedItem& worn : equipped.view()) {
      const bool expired_pendant =
          worn.part == pendant && equipped.pendant_expired;
      if (worn.cash && !expired_pendant) {
        CountSetItem(character, counter, jokers, *worn.equip, worn.item, true);
      }
    }
  }
  counter.AddJokers(character, jokers.view());
  std::array<int32_t, kActivePetCount> pet_keys{};
  size_t pet_key_count = 0;
  for (int32_t index = 0; index < kActivePetCount; ++index) {
    const item::ItemSlotPet* pet = inventory::FindActivePet(character, index);
    if (pet == nullptr) {
      continue;
    }
    const wz::ItemTemplate* item = PetTemplate(*pet);
    if (item == nullptr || item->set_item_id() == 0) {
      continue;
    }
    EquippedSetItem* set = counter.Get(item->set_item_id());
    if (set == nullptr) {
      continue;
    }
    if (item->allow_overlapped_set() == 0) {
      if (!counter.TakeHead(*set->info, pet->base.item_id)) {
        continue;
      }
      int32_t key = pet->base.item_id;
      if (set->info->parts != 0) {
        if (const int32_t head =
                SetCounter::HeadOf(*set->info, pet->base.item_id);
            head != 0) {
          key = head;
        }
      }
      if (std::ranges::contains(std::span(pet_keys).first(pet_key_count),
                                key)) {
        continue;
      }
      pet_keys[pet_key_count++] = key;
    }
    ++set->count;
  }
  const bool mechanic =
      job::IsJobBranch(character.character_stat().job, job::Job::kMechanic);
  for (const NonBpEquippedItem& worn : equipped.non_bp()) {
    const int32_t set_item_id = GetSetKeys(worn.worn.item).set_item_id;
    if (!worn.real || set_item_id == 0) {
      continue;
    }
    if ((worn.array == kBitsNonBpArray && equipped.bits_case) ||
        (worn.array == kMechanicNonBpArray && mechanic)) {
      counter.Add(set_item_id, worn.worn.equip->base.item_id, true);
    }
  }
  size_t kept = 0;
  for (size_t i = 0; i < out.count; ++i) {
    if (out.sets[i].count > 0) {
      out.sets[kept++] = out.sets[i];
    }
  }
  out.count = kept;
  return out;
}

EquippedSetItems CheckEquippedSetItem(const EquippedItems& equipped) {
  if (equipped.character == nullptr) {
    return {};
  }
  return CheckEquippedSetItem(*equipped.character, equipped);
}

int32_t GetSetItemAllSkillBonus(const EquippedSetItems& sets) {
  int32_t total = 0;
  ForEachActiveSetEffect(
      sets, [&total](const EquippedSetItem&, const wz::SetItemEffect& effect) {
        for (const wz::SetItemOption& option : effect.options) {
          if (const wz::ItemOptionLevelData* data =
                  wz::FindItemOptionLevel(option.option, option.level)) {
            total += data->inc_allskill();
          }
        }
      });
  return total;
}

bool IsDisabledSetItemSkill(const EquippedSetItems& sets,
                            const wz::SkillEntry& skill) {
  const int32_t set_id = skill.set_item_reason();
  if (set_id == 0) {
    return false;
  }
  const EquippedSetItem* set = sets.Find(set_id);
  return set == nullptr || set->count < skill.set_item_parts_count();
}

}  // namespace lonems::game::stat
