#ifndef LONEMS_WZ_GAME_DATA_H_
#define LONEMS_WZ_GAME_DATA_H_

#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "wz/android_info.h"
#include "wz/commerce_info.h"
#include "wz/core_info.h"
#include "wz/effect_art_info.h"
#include "wz/elite_mob_info.h"
#include "wz/familiar_info.h"
#include "wz/field_attack_obj_info.h"
#include "wz/field_info.h"
#include "wz/field_skill_info.h"
#include "wz/fox_man_info.h"
#include "wz/inner_ability_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/item_pot_life_info.h"
#include "wz/level_up_incentive_info.h"
#include "wz/making_skill_recipe_info.h"
#include "wz/mirror_dungeon_info.h"
#include "wz/mob_info.h"
#include "wz/monster_book_info.h"
#include "wz/monster_defense_info.h"
#include "wz/npc_info.h"
#include "wz/p_quest_info.h"
#include "wz/pet_info.h"
#include "wz/piece_item_info.h"
#include "wz/quest_info.h"
#include "wz/reactor_info.h"
#include "wz/rune_stone_info.h"
#include "wz/skill_info.h"
#include "wz/soul_collection_info.h"
#include "wz/star_planet_info.h"
#include "wz/string_info.h"
#include "wz/tenth_board_game_info.h"
#include "wz/time_gate_info.h"
#include "wz/waiting_lines_boss_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

struct WzConfig {
  std::filesystem::path source_dir;
  std::filesystem::path cache_dir;

  [[nodiscard]] static WzConfig FromEnvironment();
};

// Everything the server reads from WZ, loaded once before any server thread
// starts and immutable afterwards, so every thread may read it without locks
class GameData {
 public:
  explicit GameData(const WzConfig& config);
  ~GameData();

  GameData(const GameData&) = delete;
  GameData& operator=(const GameData&) = delete;
  GameData(GameData&&) = delete;
  GameData& operator=(GameData&&) = delete;

  [[nodiscard]] static const GameData& Get();

  // Every dumped package stays loaded. Returns nullptr for an unknown name
  [[nodiscard]] const WzPackage* package(std::string_view name) const;
  [[nodiscard]] std::span<const std::unique_ptr<WzPackage>> packages() const {
    return packages_;
  }

  [[nodiscard]] const SkillInfo& skill_info() const { return skill_info_; }
  // Startup only, for server data that fills what a package leaves empty
  [[nodiscard]] SkillInfo& mutable_skill_info() { return skill_info_; }
  [[nodiscard]] const FieldInfo& field_info() const { return field_info_; }
  [[nodiscard]] const MobInfo& mob_info() const { return mob_info_; }
  [[nodiscard]] const MobZoneInfo& mob_zone_info() const {
    return mob_zone_info_;
  }
  [[nodiscard]] const ItemInfo& item_info() const { return item_info_; }
  [[nodiscard]] const CoreInfo& core_info() const { return core_info_; }
  [[nodiscard]] const ItemOptionInfo& item_option_info() const {
    return item_option_info_;
  }
  [[nodiscard]] const StringInfo& string_info() const { return string_info_; }
  [[nodiscard]] const NpcInfo& npc_info() const { return npc_info_; }
  [[nodiscard]] const ReactorInfo& reactor_info() const {
    return reactor_info_;
  }
  [[nodiscard]] const QuestInfo& quest_info() const { return quest_info_; }
  [[nodiscard]] const FamiliarInfo& familiar_info() const {
    return familiar_info_;
  }
  [[nodiscard]] const PetInfo& pet_info() const { return pet_info_; }
  [[nodiscard]] const AndroidInfo& android_info() const {
    return android_info_;
  }
  [[nodiscard]] const FoxManInfo& fox_man_info() const { return fox_man_info_; }
  [[nodiscard]] const MonsterBookInfo& monster_book_info() const {
    return monster_book_info_;
  }
  [[nodiscard]] const FieldAttackObjInfo& field_attack_obj_info() const {
    return field_attack_obj_info_;
  }
  [[nodiscard]] const InnerAbilityInfo& inner_ability_info() const {
    return inner_ability_info_;
  }
  [[nodiscard]] const WaitingLinesBossInfo& waiting_lines_boss_info() const {
    return waiting_lines_boss_info_;
  }
  [[nodiscard]] const MirrorDungeonInfo& mirror_dungeon_info() const {
    return mirror_dungeon_info_;
  }
  [[nodiscard]] const TimeGateInfo& time_gate_info() const {
    return time_gate_info_;
  }
  [[nodiscard]] const PQuestInfo& p_quest_info() const { return p_quest_info_; }
  [[nodiscard]] const SoulCollectionInfo& soul_collection_info() const {
    return soul_collection_info_;
  }
  [[nodiscard]] const RuneStoneInfo& rune_stone_info() const {
    return rune_stone_info_;
  }
  [[nodiscard]] const EliteMobInfo& elite_mob_info() const {
    return elite_mob_info_;
  }
  [[nodiscard]] const FieldSkillInfo& field_skill_info() const {
    return field_skill_info_;
  }
  [[nodiscard]] const LevelUpIncentiveInfo& level_up_incentive_info() const {
    return level_up_incentive_info_;
  }
  [[nodiscard]] const PieceItemInfo& piece_item_info() const {
    return piece_item_info_;
  }
  [[nodiscard]] const ItemPotLifeInfo& item_pot_life_info() const {
    return item_pot_life_info_;
  }
  [[nodiscard]] const EffectArtInfo& effect_art_info() const {
    return effect_art_info_;
  }
  [[nodiscard]] const CommerceInfo& commerce_info() const {
    return commerce_info_;
  }
  [[nodiscard]] const MonsterDefenseInfo& monster_defense_info() const {
    return monster_defense_info_;
  }
  [[nodiscard]] const MakingSkillRecipeInfo& making_skill_recipe_info() const {
    return making_skill_recipe_info_;
  }
  [[nodiscard]] const StarPlanetInfo& star_planet_info() const {
    return star_planet_info_;
  }
  [[nodiscard]] const TenthBoardGameInfo& tenth_board_game_info() const {
    return tenth_board_game_info_;
  }

 private:
  struct Loaded;

  explicit GameData(Loaded loaded);
  [[nodiscard]] static Loaded LoadAll(const WzConfig& config);

  std::vector<std::unique_ptr<WzPackage>> packages_;
  SkillInfo skill_info_;
  FieldInfo field_info_;
  MobInfo mob_info_;
  MobZoneInfo mob_zone_info_;
  ItemInfo item_info_;
  CoreInfo core_info_;
  ItemOptionInfo item_option_info_;
  StringInfo string_info_;
  NpcInfo npc_info_;
  ReactorInfo reactor_info_;
  QuestInfo quest_info_;
  FamiliarInfo familiar_info_;
  PetInfo pet_info_;
  AndroidInfo android_info_;
  FoxManInfo fox_man_info_;
  MonsterBookInfo monster_book_info_;
  FieldAttackObjInfo field_attack_obj_info_;
  InnerAbilityInfo inner_ability_info_;
  WaitingLinesBossInfo waiting_lines_boss_info_;
  MirrorDungeonInfo mirror_dungeon_info_;
  TimeGateInfo time_gate_info_;
  PQuestInfo p_quest_info_;
  SoulCollectionInfo soul_collection_info_;
  RuneStoneInfo rune_stone_info_;
  EliteMobInfo elite_mob_info_;
  FieldSkillInfo field_skill_info_;
  LevelUpIncentiveInfo level_up_incentive_info_;
  PieceItemInfo piece_item_info_;
  ItemPotLifeInfo item_pot_life_info_;
  EffectArtInfo effect_art_info_;
  CommerceInfo commerce_info_;
  MonsterDefenseInfo monster_defense_info_;
  MakingSkillRecipeInfo making_skill_recipe_info_;
  StarPlanetInfo star_planet_info_;
  TenthBoardGameInfo tenth_board_game_info_;
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_GAME_DATA_H_
