#include "game/stat/stat_bonus.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/character/job.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/skill/skill_id.h"
#include "game/stat/real_equip.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::stat {

namespace {

// CCharacterCardMan::GetApplySkillList 0x5EE540: 3 decks of 3 cards
constexpr size_t kCharacterCardDecks = 3;
constexpr size_t kCardsPerDeck = 3;
// The same function keys Card/<id> by the card's job / 10
constexpr int32_t kCardJobDivisor = 10;
// The same function starts a deck's lowest rank here, above SS
constexpr int32_t kDeckRankStart = 4;
// CharacterCard_GetRankByLevelAndJob 0x5ECC50: the level of each rank B to SS
constexpr auto kCardRankLevels = std::to_array<int32_t>({30, 60, 100, 200});
constexpr auto kZeroCardRankLevels =
    std::to_array<int32_t>({110, 130, 160, 200});
// The reqRank strings of Etc/CharacterCard.img/Deck, rank 1 to 4
constexpr auto kCardRankNames =
    std::to_array<std::string_view>({"B", "A", "S", "SS"});

// CFarmPotentialMan::GetApplySkillList 0x76F040: grade of a monster with no
// CFarmMonsterTemplate, and its group key
constexpr int32_t kFarmUntemplatedGrade = 1;
constexpr int32_t kFarmUntemplatedGroup = 0x7FFFFFFF;
// CFarmMonsterTemplate::Load 0x7664C0 stores MonCategory grade index + 1
constexpr int32_t kFarmGradeBase = 1;

// CMonsterBattleMan::GetMyTierByPoint 0xB0DE60 walks TierDefine 0 to 7
constexpr size_t kMonsterBattleTierCount = 8;
// CharacterData::GetMonsterBattleInGameAbillityContiditon 0x6AC720
constexpr auto kMonsterBattleTierConditions =
    std::to_array<int32_t>({50, 50, 50, 50, 50, 40, 30, 20});
// sub_B0EC70 0xB0EC70 returns this for a mob with no whitelist entry
constexpr int32_t kNoMonsterBattleTier = -1;

// UpdatePassiveSkillData 0x152D41E applies only a scroll whose id / 100 is this
constexpr int32_t kPsEnchantItemGroupDivisor = 100;
constexpr int32_t kPsEnchantItemGroup = 20486;
// The same call applies the scroll's nEnchantSkill (Item.wz info/skill) at 1
constexpr int32_t kPsEnchantSkillLevel = 1;
// sub_1426720: QuestEx 14489 `date`, YYYYMMDDHH, ends every worn name tag
constexpr uint16_t kEventNameTagExpiryQuest = 14489;
constexpr std::string_view kEventNameTagExpiryKey = "date";

struct CardSkill {
  int32_t card_id = 0;
  int32_t skill_id = 0;
  bool unique_effect = false;
};

struct DeckSkill {
  int32_t deck_id = 0;
  std::vector<int32_t> req_card_ids;
  int32_t req_rank = 0;
  int32_t skill_id = 0;
  bool unique_effect = false;
};

struct CharacterCardTables {
  std::vector<CardSkill> cards;
  std::vector<DeckSkill> decks;
};

struct FarmMonsterTemplate {
  int32_t monster_id = 0;
  int32_t category = 0;
  int32_t grade = 0;
};

struct FarmPotentialSkill {
  int32_t monster_id = 0;
  int32_t skill_id = 0;
};

struct FarmTables {
  std::vector<FarmPotentialSkill> skills;
  std::vector<FarmMonsterTemplate> templates;
};

struct MonsterBattleWhitelist {
  int32_t real_id = 0;
  int32_t tier = 0;
};

struct MonsterBattleTables {
  std::vector<MonsterBattleWhitelist> mobs;
  std::array<int32_t, kMonsterBattleTierCount> lower_bounds{};
};

wz::WzProperty EtcImage(const std::string_view image) {
  const wz::WzPackage* etc = wz::GameData::Get().package("Etc.wz");
  return etc != nullptr ? etc->root()[image] : wz::WzProperty();
}

int32_t NodeId(const wz::WzProperty& node) {
  return util::ParseInt32(node.name()).value_or(0);
}

int32_t CardRankFromName(const std::string_view name) {
  for (size_t i = 0; i < kCardRankNames.size(); ++i) {
    if (kCardRankNames[i] == name) {
      return static_cast<int32_t>(i) + 1;
    }
  }
  return 0;
}

// The rank of a level on a B to SS ladder, 0 below B
int32_t RankByLevel(const std::span<const int32_t> levels,
                    const int32_t level) {
  int32_t rank = 0;
  for (const int32_t need : levels) {
    if (level >= need) {
      ++rank;
    }
  }
  return rank;
}

CharacterCardTables LoadCharacterCardTables() {
  CharacterCardTables tables;
  const wz::WzProperty image = EtcImage("CharacterCard.img");
  for (const wz::WzProperty card : image["Card"]) {
    tables.cards.push_back(
        {.card_id = NodeId(card),
         .skill_id = card.GetInt("skillID", 0),
         .unique_effect = card.GetInt("uniqueEffect", 0) != 0});
  }
  for (const wz::WzProperty deck : image["Deck"]) {
    DeckSkill skill{.deck_id = NodeId(deck),
                    .req_card_ids = {},
                    .req_rank = CardRankFromName(deck["reqRank"].GetString()),
                    .skill_id = deck.GetInt("skillID", 0),
                    .unique_effect = deck.GetInt("uniqueEffect", 0) != 0};
    for (const wz::WzProperty card : deck["reqCardID"]) {
      skill.req_card_ids.push_back(card.GetInt(0));
    }
    std::ranges::sort(skill.req_card_ids);
    tables.decks.push_back(std::move(skill));
  }
  std::ranges::stable_sort(tables.cards, {}, &CardSkill::card_id);
  std::ranges::stable_sort(tables.decks, {}, &DeckSkill::deck_id);
  return tables;
}

const CharacterCardTables& GetCharacterCardTables() {
  static const CharacterCardTables tables = LoadCharacterCardTables();
  return tables;
}

FarmTables LoadFarmTables() {
  FarmTables tables;
  for (const wz::WzProperty monster :
       EtcImage("FarmPotential.img")["Monster"]) {
    tables.skills.push_back({.monster_id = NodeId(monster),
                             .skill_id = monster["SkillId"].GetInt(0)});
  }
  for (const wz::WzProperty category : EtcImage("MonCategory.img")) {
    for (const wz::WzProperty grade : category) {
      for (const wz::WzProperty monster : grade) {
        tables.templates.push_back({.monster_id = NodeId(monster),
                                    .category = NodeId(category),
                                    .grade = NodeId(grade) + kFarmGradeBase});
      }
    }
  }
  std::ranges::stable_sort(tables.skills, {}, &FarmPotentialSkill::monster_id);
  std::ranges::stable_sort(tables.templates, {},
                           &FarmMonsterTemplate::monster_id);
  return tables;
}

const FarmTables& GetFarmTables() {
  static const FarmTables tables = LoadFarmTables();
  return tables;
}

MonsterBattleTables LoadMonsterBattleTables() {
  MonsterBattleTables tables;
  const wz::WzProperty image = EtcImage("MonsterBattle.img");
  for (const wz::WzProperty mob : image["MonsterInfo"]) {
    tables.mobs.push_back(
        {.real_id = mob.GetInt("realID", 0), .tier = mob.GetInt("tier", 0)});
  }
  std::ranges::stable_sort(tables.mobs, {}, &MonsterBattleWhitelist::real_id);
  const wz::WzProperty tiers = image["TierDefine"];
  for (size_t tier = 0; tier < kMonsterBattleTierCount; ++tier) {
    tables.lower_bounds[tier] =
        tiers.Resolve(std::to_string(tier)).GetInt("lower_bound", 0);
  }
  return tables;
}

const MonsterBattleTables& GetMonsterBattleTables() {
  static const MonsterBattleTables tables = LoadMonsterBattleTables();
  return tables;
}

template <typename T>
const T* FindById(const std::span<const T> entries, const int32_t id,
                  int32_t T::* key) {
  const auto found = std::ranges::lower_bound(entries, id, {}, key);
  if (found == entries.end()) {
    return nullptr;
  }
  const T& entry = *found;
  return entry.*key == id ? &entry : nullptr;
}

// Raises every entry of the skill to level, or adds it when none exists
void MergeUnique(ApplySkillList& list, const int32_t skill_id,
                 const int32_t level) {
  bool found = false;
  for (ApplySkill& entry : list.mutable_view()) {
    if (entry.skill_id == skill_id) {
      found = true;
      entry.level = std::max(entry.level, level);
    }
  }
  if (!found) {
    list.Push({.skill_id = skill_id, .level = level});
  }
}

}  // namespace

void ApplySkillList::Push(const ApplySkill skill) {
  if (count < skills.size()) {
    skills[count++] = skill;
  }
}

int32_t GetCharacterCardRank(const int32_t level, const int32_t job) {
  if (character::IsZeroJob(job)) {
    return RankByLevel(kZeroCardRankLevels, level);
  }
  return RankByLevel(kCardRankLevels, level);
}

ApplySkillList GetCharacterCardApplySkills(
    const character::CharacterCard& card) {
  const CharacterCardTables& tables = GetCharacterCardTables();
  const std::span<const CardSkill> cards = tables.cards;
  ApplySkillList list;
  for (size_t deck = 0; deck < kCharacterCardDecks; ++deck) {
    std::array<int32_t, kCardsPerDeck> slots{};
    int32_t lowest_rank = kDeckRankStart;
    int32_t level_sum = 0;
    for (size_t i = 0; i < kCardsPerDeck; ++i) {
      const character::CharacterCard::Card& slot =
          card.cards[(deck * kCardsPerDeck) + i];
      const int32_t card_id = slot.job / kCardJobDivisor;
      const CardSkill* skill = FindById(cards, card_id, &CardSkill::card_id);
      if (slot.character_id == 0 || skill == nullptr || skill->skill_id == 0) {
        lowest_rank = 0;
        continue;
      }
      slots[i] = card_id;
      const int32_t rank = GetCharacterCardRank(slot.level, slot.job);
      if (skill->unique_effect) {
        MergeUnique(list, skill->skill_id, rank);
      } else {
        list.Push({.skill_id = skill->skill_id, .level = rank});
      }
      level_sum += slot.level;
      lowest_rank = std::min(lowest_rank, rank);
    }
    for (const DeckSkill& deck_skill : tables.decks) {
      if (!deck_skill.req_card_ids.empty() &&
          !std::ranges::all_of(slots, [&](const int32_t card_id) {
            return card_id != 0 &&
                   std::ranges::binary_search(deck_skill.req_card_ids, card_id);
          })) {
        continue;
      }
      if (deck_skill.req_rank > 0 && lowest_rank != deck_skill.req_rank) {
        continue;
      }
      const int32_t level =
          deck_skill.req_rank > 0
              ? 1
              : RankByLevel(kCardRankLevels,
                            level_sum / static_cast<int32_t>(kCardsPerDeck));
      if (deck_skill.unique_effect) {
        MergeUnique(list, deck_skill.skill_id, level);
      } else {
        list.Push({.skill_id = deck_skill.skill_id, .level = level});
      }
    }
  }
  return list;
}

ApplySkillList GetFarmApplySkills(
    const std::span<const character::FarmMonster> monsters, const int64_t now) {
  struct FarmGroup {
    int32_t group = 0;
    ApplySkill skill;
  };
  const FarmTables& tables = GetFarmTables();
  const std::span<const FarmPotentialSkill> skills = tables.skills;
  const std::span<const FarmMonsterTemplate> templates = tables.templates;
  std::array<FarmGroup, kMaxApplySkills> groups{};
  size_t group_count = 0;
  for (const character::FarmMonster& monster : monsters) {
    if (now > monster.potential_expire) {
      continue;
    }
    const auto monster_id = static_cast<int32_t>(monster.monster_id);
    const FarmPotentialSkill* potential =
        FindById(skills, monster_id, &FarmPotentialSkill::monster_id);
    const int32_t skill_id = potential != nullptr ? potential->skill_id : 0;
    const FarmMonsterTemplate* farm_template =
        FindById(templates, monster_id, &FarmMonsterTemplate::monster_id);
    const int32_t grade =
        farm_template != nullptr ? farm_template->grade : kFarmUntemplatedGrade;
    if (grade == 0 || skill_id == 0) {
      continue;
    }
    int32_t group = kFarmUntemplatedGroup;
    if (farm_template != nullptr) {
      group =
          farm_template->category != 0 ? farm_template->category : monster_id;
    }
    const std::span<FarmGroup> used = std::span(groups).first(group_count);
    const auto existing = std::ranges::find(used, group, &FarmGroup::group);
    FarmGroup* found = existing != used.end() ? &*existing : nullptr;
    if (found == nullptr) {
      if (group_count == groups.size()) {
        continue;
      }
      found = &groups[group_count++];
      *found = {.group = group, .skill = {}};
    }
    if (found->skill.level <= 0 || found->skill.level < grade) {
      found->skill = {.skill_id = skill_id, .level = grade};
    }
  }
  const std::span<FarmGroup> used = std::span(groups).first(group_count);
  std::ranges::sort(used, {}, &FarmGroup::group);
  ApplySkillList list;
  for (const FarmGroup& group : used) {
    if (group.skill.skill_id > 0 && group.skill.level > 0) {
      list.Push(group.skill);
    }
  }
  return list;
}

int32_t GetMonsterBattleInGameAbilityRate(
    const character::CharacterData& character) {
  if (character.ex().monster_battle_ladder_user == 0) {
    return 0;
  }
  const MonsterBattleTables& tables = GetMonsterBattleTables();
  const int32_t point = character.ex().monster_battle_ladder_info.point;
  // CMonsterBattleSystem::CalculateRank 0xB13D10, -1 below every tier
  int32_t my_tier = kNoMonsterBattleTier;
  for (size_t tier = 0; tier < kMonsterBattleTierCount; ++tier) {
    if (point >= tables.lower_bounds[tier]) {
      my_tier = static_cast<int32_t>(tier);
      break;
    }
  }
  const std::span<const MonsterBattleWhitelist> mobs = tables.mobs;
  std::array<int32_t, kMonsterBattleTierCount> counts{};
  for (const character::MonsterBattleMobInfo& mob :
       character.records().monster_battle_mobs) {
    const MonsterBattleWhitelist* entry =
        FindById(mobs, static_cast<int32_t>(mob.mob_id),
                 &MonsterBattleWhitelist::real_id);
    const int32_t tier = entry != nullptr ? entry->tier : kNoMonsterBattleTier;
    if (tier >= my_tier && tier >= 0 &&
        std::cmp_less(tier, kMonsterBattleTierCount)) {
      ++counts[static_cast<size_t>(tier)];
    }
  }
  int32_t rate = 0;
  for (size_t tier = 0; tier < kMonsterBattleTierCount; ++tier) {
    if (counts[tier] >= kMonsterBattleTierConditions[tier]) {
      ++rate;
    }
  }
  return rate;
}

ApplySkill GetPsEnchantApplySkill(const EquippedItems& real_equip) {
  const EquippedItem* weapon =
      real_equip.Find(static_cast<int16_t>(item::BodyPart::kWeapon), false);
  if (weapon == nullptr || weapon->equip == nullptr) {
    return {};
  }
  const int32_t scroll = weapon->equip->GetPsEnchantId();
  if (scroll / kPsEnchantItemGroupDivisor != kPsEnchantItemGroup) {
    return {};
  }
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(scroll);
  if (item == nullptr || item->skill() == 0) {
    return {};
  }
  return {.skill_id = item->skill(), .level = kPsEnchantSkillLevel};
}

ApplySkill GetEventNameTagApplySkill(const character::CharacterData& character,
                                     const int64_t now) {
  // sub_1426720 clears every worn tag once QuestEx 14489 date is not ahead
  const std::optional<int64_t> expiry = util::ParseDateHour(
      character.GetQuestEx(kEventNameTagExpiryQuest, kEventNameTagExpiryKey));
  if (expiry.has_value() && *expiry <= now) {
    return {};
  }
  int32_t worn = 0;
  for (uint8_t category = 0; category < character::kEventNameTagCategoryCount;
       ++category) {
    if (character::GetEventNameTag(character.records(), category).active_tag !=
        character::kNoEventNameTag) {
      ++worn;
    }
  }
  if (worn == 0) {
    return {};
  }
  return {
      .skill_id = skill::SkillIdValue(skill::SkillId::kCommonKingOfNeckbraces),
      .level = worn};
}

}  // namespace lonems::game::stat
