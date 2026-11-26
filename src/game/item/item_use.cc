#include "game/item/item_use.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_stat.h"
#include "game/item/item.h"
#include "game/stat/character_temporary_stat.h"
#include "util/find.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::item {

namespace {

using Cts = stat::CharacterTemporaryStat;
namespace cs = character::cs;
using wz::ItemSpecInt;

// Where an item buff's n comes from
enum class ItemBuffValue : uint8_t {
  // The key's own value
  kSpec,
  // The item's spec/prob: the key itself is only a flag (1-4)
  kProb,
};

struct ItemBuffKey {
  ItemSpecInt key = ItemSpecInt{};
  Cts stat = Cts{};
  ItemBuffValue value = ItemBuffValue::kSpec;
};

// Item.wz spec key -> CTS, which the client never maps itself
constexpr auto kItemBuffKeys = std::to_array<ItemBuffKey>({
    // SecondaryStat::GetPAD 0xD0C610 and the other window getters
    {.key = ItemSpecInt::kPad, .stat = Cts::kPAD},
    {.key = ItemSpecInt::kMad, .stat = Cts::kMAD},
    {.key = ItemSpecInt::kPdd, .stat = Cts::kPDD},
    {.key = ItemSpecInt::kMdd, .stat = Cts::kMDD},
    {.key = ItemSpecInt::kAcc, .stat = Cts::kACC},
    {.key = ItemSpecInt::kEva, .stat = Cts::kEVA},
    // GetSpeed 0xD0F300 / GetJump 0x160FAB0
    {.key = ItemSpecInt::kSpeed, .stat = Cts::kSpeed},
    {.key = ItemSpecInt::kJump, .stat = Cts::kJump},
    // get_attack_speed_degree 0xCDEBB0
    {.key = ItemSpecInt::kBooster, .stat = Cts::kBooster},
    // BasicStat::SetFrom 0xD22540
    {.key = ItemSpecInt::kStr, .stat = Cts::kSTR},
    {.key = ItemSpecInt::kDex, .stat = Cts::kDEX},
    {.key = ItemSpecInt::kInt, .stat = Cts::kINT},
    {.key = ItemSpecInt::kLuk, .stat = Cts::kLUK},
    // The indie bits of the same name, one list entry per item
    {.key = ItemSpecInt::kIndiePad, .stat = Cts::kIndiePAD},
    {.key = ItemSpecInt::kIndieMad, .stat = Cts::kIndieMAD},
    {.key = ItemSpecInt::kIndiePdd, .stat = Cts::kIndiePDD},
    {.key = ItemSpecInt::kIndieMdd, .stat = Cts::kIndieMDD},
    {.key = ItemSpecInt::kIndieMhp, .stat = Cts::kIndieMHP},
    {.key = ItemSpecInt::kIndieMhpR, .stat = Cts::kIndieMHPR},
    {.key = ItemSpecInt::kIndieMmp, .stat = Cts::kIndieMMP},
    {.key = ItemSpecInt::kIndieMmpR, .stat = Cts::kIndieMMPR},
    {.key = ItemSpecInt::kIndieAcc, .stat = Cts::kIndieACC},
    {.key = ItemSpecInt::kIndieEva, .stat = Cts::kIndieEVA},
    {.key = ItemSpecInt::kIndieJump, .stat = Cts::kIndieJump},
    {.key = ItemSpecInt::kIndieSpeed, .stat = Cts::kIndieSpeed},
    {.key = ItemSpecInt::kIndieAllStat, .stat = Cts::kIndieAllStat},
    {.key = ItemSpecInt::kIndieExp, .stat = Cts::kIndieEXP},
    {.key = ItemSpecInt::kIndieBooster, .stat = Cts::kIndieBooster},
    {.key = ItemSpecInt::kIndieStr, .stat = Cts::kIndieSTR},
    {.key = ItemSpecInt::kIndieDex, .stat = Cts::kIndieDEX},
    {.key = ItemSpecInt::kIndieInt, .stat = Cts::kIndieINT},
    {.key = ItemSpecInt::kIndieLuk, .stat = Cts::kIndieLUK},
    {.key = ItemSpecInt::kIndieDamR, .stat = Cts::kIndieDamR},
    {.key = ItemSpecInt::kIndieScriptBuff, .stat = Cts::kIndieScriptBuff},
    {.key = ItemSpecInt::kIndieBdr, .stat = Cts::kIndieBDR},
    {.key = ItemSpecInt::kIndieStatR, .stat = Cts::kIndieStatR},
    {.key = ItemSpecInt::kIndieIgnoreMobpdpR, .stat = Cts::kIndieIgnoreMobpdpR},
    // BasicStat::SetFrom adds IndieMHPR n as a max HP percent
    {.key = ItemSpecInt::kMhpR, .stat = Cts::kIndieMHPR},
    {.key = ItemSpecInt::kMmpR, .stat = Cts::kIndieMMPR},
    // BasicStat::SetFrom adds IncMaxHP n flat. No Skill.wz key sets it
    {.key = ItemSpecInt::kImhp, .stat = Cts::kIncMaxHP},
    {.key = ItemSpecInt::kImmp, .stat = Cts::kIncMaxMP},
    // CUserLocal::ValidateSkillBonus 0x14CF8F0: 45 n -> all-skill bonus +2142
    {.key = ItemSpecInt::kIndieAllSkill, .stat = Cts::kIndieAllSkill},
    // CUser::OnTemporaryStatChanged draws n as the Morph.wz id
    {.key = ItemSpecInt::kMorph, .stat = Cts::kMorph},
    // MDamageForPvM 0xD35B92 reads member 0x1704 (162) as the size percent
    {.key = ItemSpecInt::kInflation, .stat = Cts::kInflation},
    // Item-only CTS of that name. The client only shows the rate stats
    {.key = ItemSpecInt::kMesoupbyitem,
     .stat = Cts::kMesoUpByItem,
     .value = ItemBuffValue::kProb},
    {.key = ItemSpecInt::kItemupbyitem,
     .stat = Cts::kItemUpByItem,
     .value = ItemBuffValue::kProb},
    {.key = ItemSpecInt::kExpBuff, .stat = Cts::kExpBuffRate},
    {.key = ItemSpecInt::kPlusExpRate, .stat = Cts::kPlusExpRate},
    {.key = ItemSpecInt::kDropRate, .stat = Cts::kDropRate},
    {.key = ItemSpecInt::kDropRIncrease, .stat = Cts::kDropRIncrease},
    {.key = ItemSpecInt::kEventRate, .stat = Cts::kEventRate},
    // PDamageForPvM / MDamageForPvM add ItemCritical n to the crit rate
    {.key = ItemSpecInt::kCriticalProb, .stat = Cts::kItemCritical},
    // CheckPDamageMiss 0xD11130 reads ItemEvade
    {.key = ItemSpecInt::kEvadeProb, .stat = Cts::kItemEvade},
    // Both PvM functions multiply the damage by DojangBerserk n / 100
    {.key = ItemSpecInt::kBerserk, .stat = Cts::kDojangBerserk},
    // get_boss_damR 0xD0AF10 adds BdR n * extra 0 to the boss damage rate
    {.key = ItemSpecInt::kBdR, .stat = Cts::kBdR},
    // get_common_ignore_def 0xD2C7E0 pushes IgnoreMobpdpR n * extra 0
    {.key = ItemSpecInt::kIgnoreMobpdpR, .stat = Cts::kIgnoreMobpdpR},
    // Item-only CTS of that name
    {.key = ItemSpecInt::kAsrR, .stat = Cts::kAsrRByItem},
    {.key = ItemSpecInt::kItemInvincible, .stat = Cts::kItemInvincible},
    {.key = ItemSpecInt::kGhost, .stat = Cts::kGhost},
    {.key = ItemSpecInt::kBarrier, .stat = Cts::kBarrier},
    {.key = ItemSpecInt::kRespectPimmune, .stat = Cts::kRespectPImmune},
    {.key = ItemSpecInt::kRespectMimmune, .stat = Cts::kRespectMImmune},
    {.key = ItemSpecInt::kDojangshield, .stat = Cts::kDojangShield},
    {.key = ItemSpecInt::kRepeatEffect, .stat = Cts::kRepeatEffect},
    {.key = ItemSpecInt::kDojangLuckyBonus, .stat = Cts::kDojangLuckyBonus},
    {.key = ItemSpecInt::kIncEffectHpPotion, .stat = Cts::kIncEffectHPPotion},
    {.key = ItemSpecInt::kIncEffectMpPotion, .stat = Cts::kIncEffectMPPotion},
    {.key = ItemSpecInt::kDebuffTolerance, .stat = Cts::kDebuffTolerance},
    {.key = ItemSpecInt::kThaw, .stat = Cts::kThaw},
});

#define LONEMS_ITEM_USE_KEY_NAME(name, accessor, key) std::string_view(key),
constexpr std::array kSpecIntNames{
    LONEMS_ITEM_SPEC_INTS(LONEMS_ITEM_USE_KEY_NAME)};
constexpr std::array kSpecStringNames{
    LONEMS_ITEM_SPEC_STRINGS(LONEMS_ITEM_USE_KEY_NAME)};
#undef LONEMS_ITEM_USE_KEY_NAME

std::string_view SpecIntName(const ItemSpecInt key) {
  return kSpecIntNames[std::to_underlying(key)];
}

std::string_view SpecStringName(const wz::ItemSpecString key) {
  return kSpecStringNames[std::to_underlying(key)];
}

struct ItemBuffSlot {
  Cts stat = Cts{};
  ItemBuffValue value = ItemBuffValue::kSpec;
  bool valid = false;
};

constexpr auto kItemBuffLookup = [] {
  std::array<ItemBuffSlot, kSpecIntNames.size()> table{};
  for (const ItemBuffKey& entry : kItemBuffKeys) {
    table[std::to_underlying(entry.key)] = {
        .stat = entry.stat, .value = entry.value, .valid = true};
  }
  return table;
}();

const ItemBuffSlot* FindItemBuffKey(const ItemSpecInt key) {
  const ItemBuffSlot& slot = kItemBuffLookup[std::to_underlying(key)];
  return slot.valid ? &slot : nullptr;
}

// CalcBuffDefenseAttr 0x14884F0 compares the letter with I, F, L and S
bool IsDefenseAttLetter(const std::string_view value) {
  return value.size() == 1 && std::string_view("IFLS").contains(value.front());
}

// spec/con type: 0 is a field range (sMap, eMap)
constexpr int32_t kItemConditionFieldRange = 0;

uint8_t CureBit(const StatChangeCure cure) { return std::to_underlying(cure); }

int32_t Percent(const int32_t max, const int32_t rate) {
  return static_cast<int32_t>(
      std::clamp<int64_t>(int64_t{max} * rate / util::kPercent, 0, max));
}

void AddBuffStat(StatChangeEffect& effect, const Cts stat, const int32_t value,
                 auto& on_unmapped) {
  ItemBuffEffect& buff = effect.buff;
  if (buff.count == buff.stats.size()) {
    on_unmapped(std::string_view("too many stats"));
    return;
  }
  buff.stats[buff.count++] = {.stat = stat, .value = value};
}

// The spec children that are not single values (con, morphRandom, ...)
void ReadSpecNodes(const wz::ItemTemplate& item, StatChangeEffect& effect,
                   auto& on_unmapped) {
  if (!item.has_spec_dir()) {
    return;
  }
  for (const wz::WzProperty child : item.spec()) {
    if (child.type() != wz::WzNodeType::kDirectory) {
      continue;
    }
    if (child.name() != "con") {
      on_unmapped(child.name());
      continue;
    }
    ItemBuffEffect& buff = effect.buff;
    for (const wz::WzProperty condition : child) {
      if (condition.GetInt("type", -1) != kItemConditionFieldRange ||
          buff.field_range_count == buff.field_ranges.size()) {
        on_unmapped(std::string_view("con"));
        continue;
      }
      const int32_t first = condition.GetInt("sMap", 0);
      buff.field_ranges[buff.field_range_count++] = {
          .first = first, .last = condition.GetInt("eMap", first)};
    }
  }
}

void SetTraitExp(StatChangeEffect& effect, const uint64_t flag,
                 const int32_t value) {
  effect.trait_exp[character::NonCombatStatIndex(flag)] = std::max(value, 0);
}

StatChangeEffect ReadStatChangeEffect(const wz::ItemTemplate& item,
                                      const auto& on_unmapped) {
  StatChangeEffect effect;
  const int32_t prob = item.spec_prob();
  for (const auto& [field, value] : item.spec_ints().all()) {
    if (const ItemBuffSlot* key = FindItemBuffKey(field); key != nullptr) {
      if (value == 0) {
        continue;
      }
      if (key->value == ItemBuffValue::kProb && prob <= 0) {
        on_unmapped(SpecIntName(field));
        continue;
      }
      AddBuffStat(effect, key->stat,
                  key->value == ItemBuffValue::kProb ? prob : value,
                  on_unmapped);
      continue;
    }
    switch (field) {
      case ItemSpecInt::kHp:
        effect.hp = std::max(value, 0);
        break;
      case ItemSpecInt::kMp:
        effect.mp = std::max(value, 0);
        break;
      case ItemSpecInt::kHpR:
        effect.hp_rate = std::max(value, 0);
        break;
      case ItemSpecInt::kMpR:
        effect.mp_rate = std::max(value, 0);
        break;
      case ItemSpecInt::kPoison:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kPoison) : 0;
        break;
      case ItemSpecInt::kDarkness:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kDarkness) : 0;
        break;
      case ItemSpecInt::kWeakness:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kWeakness) : 0;
        break;
      case ItemSpecInt::kCurse:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kCurse) : 0;
        break;
      case ItemSpecInt::kSeal:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kSeal) : 0;
        break;
      case ItemSpecInt::kDeathmark:
        effect.cures |= value != 0 ? CureBit(StatChangeCure::kDeathMark) : 0;
        break;
      case ItemSpecInt::kTime:
        effect.buff.duration_ms = std::max(value, 0);
        break;
      case ItemSpecInt::kCharismaExp:
        SetTraitExp(effect, cs::kCharismaExp, value);
        break;
      case ItemSpecInt::kInsightExp:
        SetTraitExp(effect, cs::kInsightExp, value);
        break;
      case ItemSpecInt::kWillExp:
        SetTraitExp(effect, cs::kWillExp, value);
        break;
      case ItemSpecInt::kCraftExp:
        SetTraitExp(effect, cs::kCraftExp, value);
        break;
      case ItemSpecInt::kSenseExp:
        SetTraitExp(effect, cs::kSenseExp, value);
        break;
      case ItemSpecInt::kCharmExp:
        SetTraitExp(effect, cs::kCharmExp, value);
        break;
      case ItemSpecInt::kProb:
      case ItemSpecInt::kAccountSharable:
      case ItemSpecInt::kTradeBlock:
      case ItemSpecInt::kNotSale:
      case ItemSpecInt::kTimeLimited:
      case ItemSpecInt::kNoTimeLimit:
      case ItemSpecInt::kConsumeOnPickup:
      case ItemSpecInt::kNotPickupByPet:
      case ItemSpecInt::kOnlyPickup:
      case ItemSpecInt::kGrade:
      case ItemSpecInt::kItemCode:
      case ItemSpecInt::kItemRange:
      case ItemSpecInt::kRechargeDrop:
      case ItemSpecInt::kRechargeDropTime:
      // Constant over every tier of a Mu Lung Dojo item, so not the stat
      case ItemSpecInt::kPadRate:
      case ItemSpecInt::kMadRate:
      case ItemSpecInt::kPddRate:
      case ItemSpecInt::kMddRate:
      case ItemSpecInt::kAccRate:
      case ItemSpecInt::kEvaRate:
      case ItemSpecInt::kSpeedRate:
      case ItemSpecInt::kMhpRRate:
      case ItemSpecInt::kMmpRRate:
        break;
      default:
        if (value != 0) {
          on_unmapped(SpecIntName(field));
        }
        break;
    }
  }
  for (const auto& [field, value] : item.spec_strings().all()) {
    switch (field) {
      case wz::ItemSpecString::kIndieStance:
        if (const std::optional<int32_t> stance = util::ParseInt32(value);
            stance.has_value()) {
          AddBuffStat(effect, Cts::kIndieStance, *stance, on_unmapped);
        } else {
          on_unmapped(SpecStringName(field));
        }
        break;
      case wz::ItemSpecString::kDefenseAtt:
        if (IsDefenseAttLetter(value) && prob > 0) {
          AddBuffStat(effect, Cts::kDefenseAtt, prob, on_unmapped);
          effect.buff.defense_att = static_cast<uint8_t>(value.front());
        } else {
          on_unmapped(SpecStringName(field));
        }
        break;
      case wz::ItemSpecString::kDefenseState:
      case wz::ItemSpecString::kScreenMsg:
        on_unmapped(SpecStringName(field));
        break;
      default:
        break;
    }
  }
  ReadSpecNodes(item, effect, on_unmapped);
  if (effect.buff.duration_ms == 0 && !effect.buff.empty()) {
    on_unmapped(std::string_view("time"));
  }
  return effect;
}

}  // namespace

bool ItemBuffEffect::AllowsField(const int32_t field_id) const {
  if (field_range_count == 0) {
    return true;
  }
  return std::ranges::any_of(std::span(field_ranges).first(field_range_count),
                             [&](const ItemFieldRange& range) {
                               return field_id >= range.first &&
                                      field_id <= range.last;
                             });
}

StatChangeEffect GetStatChangeEffect(const wz::ItemTemplate& item) {
  bool unsupported = false;
  std::string_view unsupported_key;
  StatChangeEffect effect =
      ReadStatChangeEffect(item, [&](const std::string_view key) {
        if (!unsupported) {
          unsupported_key = key;
        }
        unsupported = true;
      });
  effect.unsupported = unsupported;
  effect.unsupported_key = unsupported_key;
  return effect;
}

StatChangeEffect GetFamiliarPassiveEffect(const wz::ItemTemplate& item) {
  StatChangeEffect effect =
      ReadStatChangeEffect(item, [](const std::string_view) {});
  effect.buff.duration_ms = 0;
  return effect;
}

StatChangeHeal ResolveHeal(const StatChangeEffect& effect, const int32_t max_hp,
                           const int32_t max_mp,
                           const int32_t hp_rate_percent) {
  const int64_t hp = (int64_t{effect.hp} + Percent(max_hp, effect.hp_rate)) *
                     std::max(hp_rate_percent, 0) / util::kPercent;
  return {
      .hp = static_cast<int32_t>(std::min<int64_t>(hp, max_hp)),
      .mp = static_cast<int32_t>(std::min<int64_t>(
          int64_t{effect.mp} + Percent(max_mp, effect.mp_rate), max_mp)),
  };
}

std::optional<stat::CharacterTemporaryStat> FindItemBuffStat(
    const std::string_view spec_key) {
  const auto* const name = std::ranges::find(kSpecIntNames, spec_key);
  if (name == kSpecIntNames.end()) {
    return std::nullopt;
  }
  const ItemBuffSlot* key = FindItemBuffKey(
      static_cast<ItemSpecInt>(std::distance(kSpecIntNames.begin(), name)));
  if (key == nullptr || key->value != ItemBuffValue::kSpec) {
    return std::nullopt;
  }
  return key->stat;
}

void LogItemBuffCoverage(const wz::ItemInfo& items) {
  size_t timed = 0;
  size_t mapped = 0;
  std::vector<std::pair<std::string_view, size_t>> unmapped;
  for (const wz::ItemTemplate& item : items.items()) {
    if (!IsStateChangeItem(item.item_id()) || item.spec_time() <= 0) {
      continue;
    }
    ++timed;
    bool complete = true;
    std::ignore = ReadStatChangeEffect(item, [&](const std::string_view key) {
      complete = false;
      const auto found = std::ranges::find(
          unmapped, key, &std::pair<std::string_view, size_t>::first);
      if (found != unmapped.end()) {
        ++found->second;
      } else {
        unmapped.emplace_back(key, 1);
      }
    });
    mapped += complete ? 1 : 0;
  }
  std::ranges::sort(unmapped, [](const auto& left, const auto& right) {
    return left.second > right.second;
  });
  std::string keys;
  for (const auto& [key, count] : unmapped) {
    keys += std::format("{}{} {}", keys.empty() ? "" : ", ", key, count);
  }
  util::LogInfo(
      "[Item] Buff coverage: {} of {} timed CP 160 items fully mapped. "
      "Unmapped keys: {}",
      mapped, timed, keys.empty() ? "none" : keys);
}

const wz::ItemReward* RollItemReward(
    const std::span<const wz::ItemReward> rewards, util::Rng& rng) {
  int64_t total = 0;
  for (const wz::ItemReward& reward : rewards) {
    total += reward.prob;
  }
  if (total <= 0 || total > std::numeric_limits<int32_t>::max()) {
    return nullptr;
  }
  int32_t roll = rng.NextInt(0, static_cast<int32_t>(total) - 1);
  for (const wz::ItemReward& reward : rewards) {
    if (roll < reward.prob) {
      return &reward;
    }
    roll -= reward.prob;
  }
  return nullptr;
}

}  // namespace lonems::game::item
