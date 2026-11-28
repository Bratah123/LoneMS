#include "wz/game_data.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/effect_art_info.h"
#include "wz/elite_mob_info.h"
#include "wz/field_info.h"
#include "wz/field_skill_info.h"
#include "wz/inner_ability_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/item_pot_life_info.h"
#include "wz/level_up_incentive_info.h"
#include "wz/mob_info.h"
#include "wz/monster_book_info.h"
#include "wz/monster_defense_info.h"
#include "wz/npc_info.h"
#include "wz/piece_item_info.h"
#include "wz/quest_info.h"
#include "wz/reactor_info.h"
#include "wz/skill_info.h"
#include "wz/string_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

const GameData* g_game_data = nullptr;

std::filesystem::path EnvironmentPathOr(const char* name,
                                        const std::string_view fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? std::filesystem::path(value)
                          : std::filesystem::path(fallback);
}

std::vector<std::string> PackageNames(const WzConfig& config) {
  std::set<std::string> names;
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(config.source_dir, error)) {
    if (entry.is_directory() && entry.path().extension() == ".wz") {
      names.insert(entry.path().filename().string());
    }
  }
  for (const auto& entry :
       std::filesystem::directory_iterator(config.cache_dir, error)) {
    const std::string file = entry.path().filename().string();
    if (entry.is_regular_file() && file.ends_with(".wz.bin")) {
      names.insert(file.substr(0, file.size() - 4));
    }
  }
  return {names.begin(), names.end()};
}

WzPackage OpenPackage(const WzConfig& config, const std::string_view name) {
  const auto start = std::chrono::steady_clock::now();
  WzPackage package =
      WzPackage::Open(config.source_dir, config.cache_dir, name);
  util::LogInfo("[Wz] {}: {} {} nodes ({:.1f} MiB) in {:.0f} ms.", name,
                package.cache_result() == WzCacheResult::kBaked
                    ? "baked from XML,"
                    : "loaded cache,",
                package.node_count(), util::BytesToMiB(package.byte_size()),
                util::MillisSince(start));
  return package;
}

// One thread per package: the big ones (Map, Character) dominate, so this
// finishes in about the time of the largest package
std::vector<std::unique_ptr<WzPackage>> OpenAllPackages(
    const WzConfig& config) {
  const auto start = std::chrono::steady_clock::now();
  const std::vector<std::string> names = PackageNames(config);
  if (names.empty()) {
    throw std::runtime_error(std::format("no WZ packages in {} or {}",
                                         config.source_dir.string(),
                                         config.cache_dir.string()));
  }
  std::vector<std::unique_ptr<WzPackage>> packages(names.size());
  std::vector<std::exception_ptr> errors(names.size());
  {
    std::vector<std::jthread> threads;
    threads.reserve(names.size());
    for (size_t i = 0; i < names.size(); ++i) {
      threads.emplace_back([&, i] {
        try {
          packages[i] =
              std::make_unique<WzPackage>(OpenPackage(config, names[i]));
        } catch (...) {
          errors[i] = std::current_exception();
        }
      });
    }
  }
  for (const std::exception_ptr& error : errors) {
    if (error) {
      std::rethrow_exception(error);
    }
  }
  size_t nodes = 0;
  size_t bytes = 0;
  for (const auto& package : packages) {
    nodes += package->node_count();
    bytes += package->byte_size();
  }
  util::LogInfo("[Wz] {} packages, {} nodes ({:.1f} MiB) ready in {:.0f} ms.",
                packages.size(), nodes, util::BytesToMiB(bytes),
                util::MillisSince(start));
  return packages;
}

const WzPackage& RequirePackage(
    const std::vector<std::unique_ptr<WzPackage>>& packages,
    const std::string_view name) {
  const auto found = std::ranges::find_if(
      packages, [&](const auto& package) { return package->name() == name; });
  if (found == packages.end()) {
    throw std::runtime_error(std::format("missing WZ package {}", name));
  }
  return **found;
}

SkillInfo LoadSkillInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  SkillInfo info = SkillInfo::Load(package);
  const SkillInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] SkillInfo: {} skills, {} levels, {} values, {} mob skills in "
      "{:.0f} ms ({} WZ keys not mapped, {} formula errors).",
      stats.skills, stats.levels, stats.values, info.mob_skills().size(),
      util::MillisSince(start), stats.ignored_keys, stats.formula_errors);
  for (const std::string& sample : stats.formula_error_samples) {
    util::LogWarn("[Wz] SkillInfo: unparsed formula {}", sample);
  }
  return info;
}

FieldInfo LoadFieldInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  FieldInfo info = FieldInfo::Load(package);
  const FieldInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] FieldInfo: {} fields ({} linked), {} footholds, {} ladders/ropes, "
      "{} portals, {} life, {} reactors, {} areas, {} seats, {} tagged "
      "objects, {} buff zones, {} disease obstacles, {} placed field attack "
      "objects in {:.0f} ms.",
      stats.fields, stats.linked_fields, stats.footholds, stats.ladder_ropes,
      stats.portals, stats.lives, stats.reactors, stats.areas, stats.seats,
      stats.tagged_objects, stats.buff_zones, stats.obstacles,
      stats.field_attack_obj_spawns, util::MillisSince(start));
  return info;
}

MobInfo LoadMobInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  MobInfo info = MobInfo::Load(package);
  const MobInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] MobInfo: {} mobs, {} skills, {} attacks, {} revives in {:.0f} ms.",
      stats.mobs, stats.skills, stats.attacks, stats.revives,
      util::MillisSince(start));
  return info;
}

MobZoneInfo LoadMobZoneInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  MobZoneInfo info = MobZoneInfo::Load(package);
  util::LogInfo("[Wz] MobZoneInfo: {} zone mobs in {:.0f} ms.",
                info.entries().size(), util::MillisSince(start));
  return info;
}

NpcInfo LoadNpcInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  NpcInfo info = NpcInfo::Load(package);
  util::LogInfo("[Wz] NpcInfo: {} npcs in {:.0f} ms.", info.npcs().size(),
                util::MillisSince(start));
  return info;
}

ReactorInfo LoadReactorInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  ReactorInfo info = ReactorInfo::Load(package);
  util::LogInfo("[Wz] ReactorInfo: {} reactors in {:.0f} ms.",
                info.reactors().size(), util::MillisSince(start));
  return info;
}

FamiliarInfo LoadFamiliarInfo(const WzPackage& character_wz,
                              const WzPackage& etc_wz,
                              const WzPackage& skill_wz, const MobInfo& mobs,
                              const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  FamiliarInfo info =
      FamiliarInfo::Load(character_wz, etc_wz, skill_wz, mobs, items);
  util::LogInfo("[Wz] FamiliarInfo: {} familiars, {} skills in {:.0f} ms.",
                info.familiars().size(), info.skills().size(),
                util::MillisSince(start));
  return info;
}

PetInfo LoadPetInfo(const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  PetInfo info = PetInfo::Load(items);
  util::LogInfo("[Wz] PetInfo: {} pets, {} foods in {:.0f} ms.",
                info.pet_count(), info.food_count(), util::MillisSince(start));
  return info;
}

AndroidInfo LoadAndroidInfo(const WzPackage& etc_wz) {
  const auto start = std::chrono::steady_clock::now();
  AndroidInfo info = AndroidInfo::Load(etc_wz);
  util::LogInfo("[Wz] AndroidInfo: {} templates in {:.0f} ms.",
                info.template_count(), util::MillisSince(start));
  return info;
}

FoxManInfo LoadFoxManInfo(const WzPackage& etc_wz) {
  const auto start = std::chrono::steady_clock::now();
  FoxManInfo info = FoxManInfo::Load(etc_wz);
  util::LogInfo("[Wz] FoxManInfo: {} action sets in {:.0f} ms.",
                info.action_set_count(), util::MillisSince(start));
  return info;
}

MonsterBookInfo LoadMonsterBookInfo(const WzPackage& etc_wz,
                                    const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  MonsterBookInfo info = MonsterBookInfo::Load(etc_wz, items);
  util::LogInfo(
      "[Wz] MonsterBookInfo: {} cards, {} sets, {} tiers, {} medals in {:.0f} "
      "ms.",
      info.cards().size(), info.sets().size(), info.general_stats().size(),
      info.medals().size(), util::MillisSince(start));
  return info;
}

FieldAttackObjInfo LoadFieldAttackObjInfo(const WzPackage& etc_wz) {
  const auto start = std::chrono::steady_clock::now();
  FieldAttackObjInfo info = FieldAttackObjInfo::Load(etc_wz);
  util::LogInfo(
      "[Wz] FieldAttackObjInfo: {} templates, {} attacks in {:.0f} ms.",
      info.templates().size(), info.attack_infos().size(),
      util::MillisSince(start));
  return info;
}

InnerAbilityInfo LoadInnerAbilityInfo(const WzPackage& etc_wz) {
  InnerAbilityInfo info = InnerAbilityInfo::Load(etc_wz);
  util::LogInfo("[Wz] InnerAbilityInfo: {} rank lock and {} line lock costs.",
                info.rank_lock_points().size(), info.line_lock_points().size());
  return info;
}

WaitingLinesBossInfo LoadWaitingLinesBossInfo(const WzPackage& etc_wz) {
  WaitingLinesBossInfo info = WaitingLinesBossInfo::Load(etc_wz);
  util::LogInfo("[Wz] WaitingLinesBossInfo: {} bosses, {} grades.",
                info.bosses().size(), info.grades().size());
  return info;
}

MirrorDungeonInfo LoadMirrorDungeonInfo(const WzPackage& etc_wz,
                                        const WzPackage& string_wz) {
  MirrorDungeonInfo info = MirrorDungeonInfo::Load(etc_wz, string_wz);
  util::LogInfo("[Wz] MirrorDungeonInfo: {} dungeons, {} stages.",
                info.dungeons().size(), info.unit_count());
  return info;
}

CommerceInfo LoadCommerceInfo(const WzPackage& etc_wz,
                              const WzPackage& item_wz) {
  CommerceInfo info = CommerceInfo::Load(etc_wz, item_wz);
  util::LogInfo(
      "[Wz] CommerceInfo: {} destinations, {} vessels, {} goods, {} ship "
      "gear, {} transfer targets, {} action bars.",
      info.locals().size(), info.vessels().size(), info.goods().size(),
      info.ship_gear().size(), info.transfer().targets.size(),
      info.action_bars().size());
  return info;
}

TimeGateInfo LoadTimeGateInfo(const WzPackage& etc_wz) {
  TimeGateInfo info = TimeGateInfo::Load(etc_wz);
  util::LogInfo("[Wz] TimeGateInfo: {} villages.", info.villages().size());
  return info;
}

StarPlanetInfo LoadStarPlanetInfo(const WzPackage& ui_wz) {
  StarPlanetInfo info = StarPlanetInfo::Load(ui_wz);
  util::LogInfo("[Wz] StarPlanetInfo: {} grade benefits.",
                info.benefit_count());
  return info;
}

TenthBoardGameInfo LoadTenthBoardGameInfo(const WzPackage& etc_wz) {
  TenthBoardGameInfo info = TenthBoardGameInfo::Load(etc_wz);
  if (info.loaded_cells() != kTenthBoardCellCount) {
    util::LogWarn("[Wz] TenthBoardGameInfo: {} of {} cells.",
                  info.loaded_cells(), kTenthBoardCellCount);
  } else {
    util::LogInfo("[Wz] TenthBoardGameInfo: {} cells.", info.loaded_cells());
  }
  return info;
}

MonsterDefenseInfo LoadMonsterDefenseInfo(const FieldInfo& fields) {
  MonsterDefenseInfo info = MonsterDefenseInfo::Load(fields);
  util::LogInfo("[Wz] MonsterDefenseInfo: {} fields, {} schedules, {} spawns.",
                info.field_count(), info.schedule_count(), info.spawn_count());
  return info;
}

PQuestInfo LoadPQuestInfo(const WzPackage& quest_wz) {
  PQuestInfo info = PQuestInfo::Load(quest_wz);
  util::LogInfo("[Wz] PQuestInfo: {} party quests.", info.infos().size());
  return info;
}

RuneStoneInfo LoadRuneStoneInfo(const WzPackage& etc_wz) {
  RuneStoneInfo info = RuneStoneInfo::Load(etc_wz);
  if (!info.loaded()) {
    util::LogError(
        "[Wz] RuneStoneInfo: no Etc.wz/RuneStone.img/info, no rune "
        "stone will spawn.");
    return info;
  }
  util::LogInfo("[Wz] RuneStoneInfo: levels {}-{}, {} except maps.",
                info.min_level(), info.max_level(), info.except_maps().size());
  return info;
}

const WzPackage* FindPackage(
    const std::vector<std::unique_ptr<WzPackage>>& packages,
    const std::string_view name) {
  const auto found = std::ranges::find_if(
      packages, [&](const auto& package) { return package->name() == name; });
  return found != packages.end() ? found->get() : nullptr;
}

EliteMobInfo LoadEliteMobInfo(
    const std::vector<std::unique_ptr<WzPackage>>& packages) {
  EliteMobInfo info = EliteMobInfo::Load(FindPackage(packages, "Skill.wz"),
                                         FindPackage(packages, "Effect.wz"));
  if (info.empty()) {
    util::LogWarn(
        "[Wz] EliteMobInfo: no EliteMobSkill.img or EliteMobEff.img, no mob "
        "will turn elite.");
    return info;
  }
  util::LogInfo("[Wz] EliteMobInfo: {} / {} / {} skill pairs, {} modifiers.",
                info.grade_skills(0).size(), info.grade_skills(1).size(),
                info.grade_skills(2).size(), info.modifier_count());
  return info;
}

FieldSkillInfo LoadFieldSkillInfo(const WzPackage& skill_wz) {
  FieldSkillInfo info = FieldSkillInfo::Load(skill_wz);
  util::LogInfo("[Wz] FieldSkillInfo: {} field skills.", info.size());
  return info;
}

LevelUpIncentiveInfo LoadLevelUpIncentiveInfo(const WzPackage& etc_wz) {
  LevelUpIncentiveInfo info = LevelUpIncentiveInfo::Load(etc_wz);
  if (info.steps().empty()) {
    util::LogWarn(
        "[Wz] LevelUpIncentiveInfo: no Etc.wz/LevelUpIncentiveBT.img steps, "
        "no Guardian's Blessings coin will be given.");
    return info;
  }
  util::LogInfo("[Wz] LevelUpIncentiveInfo: {} steps, {} gifts.",
                info.steps().size(), info.gift_count());
  return info;
}

PieceItemInfo LoadPieceItemInfo(const WzPackage& etc_wz) {
  PieceItemInfo info = PieceItemInfo::Load(etc_wz);
  util::LogInfo("[Wz] PieceItemInfo: {} piece rewards.", info.entries().size());
  return info;
}

ItemPotLifeInfo LoadItemPotLifeInfo(const WzPackage& etc_wz) {
  ItemPotLifeInfo info = ItemPotLifeInfo::Load(etc_wz);
  util::LogInfo("[Wz] ItemPotLifeInfo: {} item pot lives.",
                info.lives().size());
  return info;
}

EffectArtInfo LoadEffectArtInfo(
    const std::vector<std::unique_ptr<WzPackage>>& packages) {
  EffectArtInfo info = EffectArtInfo::Load(FindPackage(packages, "Effect.wz"));
  if (info.debuff_obj_count() == 0 && info.obtacle_atom_count() == 0) {
    util::LogWarn(
        "[Wz] EffectArtInfo: no DebuffObjEff.img or BasicEff.img/ObtacleAtom "
        "art, no debuff object or obstacle atom rain can start.");
    return info;
  }
  util::LogInfo("[Wz] EffectArtInfo: {} debuff objects, {} obstacle atoms.",
                info.debuff_obj_count(), info.obtacle_atom_count());
  return info;
}

QuestInfo LoadQuestInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  QuestInfo info = QuestInfo::Load(package);
  util::LogInfo("[Wz] QuestInfo: {} quests in {:.0f} ms.", info.quests().size(),
                util::MillisSince(start));
  return info;
}

ItemInfo LoadItemInfo(const WzPackage& item_wz, const WzPackage& character_wz,
                      const WzPackage& etc_wz) {
  const auto start = std::chrono::steady_clock::now();
  ItemInfo info = ItemInfo::Load(item_wz, character_wz, etc_wz);
  util::LogInfo(
      "[Wz] ItemInfo: {} items and equips, {} set items in {:.0f} ms.",
      info.items().size(), info.set_items().size(), util::MillisSince(start));
  return info;
}

ItemOptionInfo LoadItemOptionInfo(const WzPackage& item_wz,
                                  const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  ItemOptionInfo info = ItemOptionInfo::Load(item_wz, items);
  util::LogInfo(
      "[Wz] ItemOptionInfo: {} options, {} levels, {} equips with fixed "
      "options, {} nebulites (D {} C {} B {} A {} S {}), {} soul sockets, {} "
      "souls, {} soul inc tables in {:.0f} ms.",
      info.options().size(), info.stats().levels,
      info.equip_fixed_options().size(), info.stats().socket_options,
      info.GetNebulites(0).size(), info.GetNebulites(1).size(),
      info.GetNebulites(2).size(), info.GetNebulites(3).size(),
      info.GetNebulites(4).size(), info.stats().skill_sockets,
      info.stats().skill_options, info.stats().skill_inc_tables,
      util::MillisSince(start));
  return info;
}

SoulCollectionInfo LoadSoulCollectionInfo(const WzPackage& etc_wz) {
  const auto start = std::chrono::steady_clock::now();
  SoulCollectionInfo info = SoulCollectionInfo::Load(etc_wz);
  util::LogInfo("[Wz] SoulCollectionInfo: {} pages, {} slots in {:.0f} ms.",
                info.page_count(), info.slot_count(), util::MillisSince(start));
  return info;
}

StringInfo LoadStringInfo(const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  StringInfo info = StringInfo::Load(package);
  util::LogInfo(
      "[Wz] StringInfo: {} item, {} mob, {} npc, {} map, {} skill names in "
      "{:.0f} ms.",
      info.items().entries().size(), info.mobs().entries().size(),
      info.npcs().entries().size(), info.maps().entries().size(),
      info.skills().entries().size(), util::MillisSince(start));
  return info;
}

}  // namespace

WzConfig WzConfig::FromEnvironment() {
  return {.source_dir = EnvironmentPathOr("LONEMS_WZ_DIR", LONEMS_WZ_DIR),
          .cache_dir =
              EnvironmentPathOr("LONEMS_WZ_CACHE_DIR", LONEMS_WZ_CACHE_DIR)};
}

struct GameData::Loaded {
  std::vector<std::unique_ptr<WzPackage>> packages;
  std::optional<SkillInfo> skill_info;
  std::optional<FieldInfo> field_info;
  std::optional<MobInfo> mob_info;
  std::optional<MobZoneInfo> mob_zone_info;
  std::optional<ItemInfo> item_info;
  std::optional<CoreInfo> core_info;
  std::optional<ItemOptionInfo> item_option_info;
  std::optional<StringInfo> string_info;
  std::optional<NpcInfo> npc_info;
  std::optional<ReactorInfo> reactor_info;
  std::optional<QuestInfo> quest_info;
  std::optional<FamiliarInfo> familiar_info;
  std::optional<PetInfo> pet_info;
  std::optional<AndroidInfo> android_info;
  std::optional<FoxManInfo> fox_man_info;
  std::optional<MonsterBookInfo> monster_book_info;
  std::optional<FieldAttackObjInfo> field_attack_obj_info;
  std::optional<FieldSkillInfo> field_skill_info;
  std::optional<InnerAbilityInfo> inner_ability_info;
  std::optional<WaitingLinesBossInfo> waiting_lines_boss_info;
  std::optional<MirrorDungeonInfo> mirror_dungeon_info;
  std::optional<TimeGateInfo> time_gate_info;
  std::optional<PQuestInfo> p_quest_info;
  std::optional<SoulCollectionInfo> soul_collection_info;
  std::optional<RuneStoneInfo> rune_stone_info;
  std::optional<EliteMobInfo> elite_mob_info;
  std::optional<LevelUpIncentiveInfo> level_up_incentive_info;
  std::optional<PieceItemInfo> piece_item_info;
  std::optional<ItemPotLifeInfo> item_pot_life_info;
  std::optional<EffectArtInfo> effect_art_info;
  std::optional<CommerceInfo> commerce_info;
  std::optional<MonsterDefenseInfo> monster_defense_info;
  std::optional<MakingSkillRecipeInfo> making_skill_recipe_info;
  std::optional<StarPlanetInfo> star_planet_info;
  std::optional<TenthBoardGameInfo> tenth_board_game_info;
};

GameData::Loaded GameData::LoadAll(const WzConfig& config) {
  Loaded loaded;
  loaded.packages = OpenAllPackages(config);
  const auto& packages = loaded.packages;
  const WzPackage& skill_wz = RequirePackage(packages, "Skill.wz");
  const WzPackage& map_wz = RequirePackage(packages, "Map.wz");
  const WzPackage& mob_wz = RequirePackage(packages, "Mob.wz");
  const WzPackage& etc_wz = RequirePackage(packages, "Etc.wz");
  const WzPackage& item_wz = RequirePackage(packages, "Item.wz");
  const WzPackage& character_wz = RequirePackage(packages, "Character.wz");
  const WzPackage& string_wz = RequirePackage(packages, "String.wz");
  const WzPackage& npc_wz = RequirePackage(packages, "Npc.wz");
  const WzPackage& reactor_wz = RequirePackage(packages, "Reactor.wz");
  const WzPackage& quest_wz = RequirePackage(packages, "Quest.wz");
  const WzPackage& ui_wz = RequirePackage(packages, "UI.wz");

  const auto run_wave = [](auto... tasks) {
    constexpr size_t kTaskCount = sizeof...(tasks);
    std::array<std::exception_ptr, kTaskCount> errors{};
    {
      std::array<std::jthread, kTaskCount> threads;
      size_t index = 0;
      ((threads[index] =
            std::jthread([&errors, i = index, task = std::move(tasks)] mutable {
              try {
                task();
              } catch (...) {
                errors[i] = std::current_exception();
              }
            }),
        ++index),
       ...);
    }
    for (const std::exception_ptr& error : errors) {
      if (error) {
        std::rethrow_exception(error);
      }
    }
  };

  run_wave(
      [&] { loaded.field_info.emplace(LoadFieldInfo(map_wz)); },
      [&] { loaded.mob_info.emplace(LoadMobInfo(mob_wz)); },
      [&] {
        loaded.item_info.emplace(LoadItemInfo(item_wz, character_wz, etc_wz));
      },
      [&] { loaded.quest_info.emplace(LoadQuestInfo(quest_wz)); },
      [&] { loaded.skill_info.emplace(LoadSkillInfo(skill_wz)); },
      [&] {
        loaded.string_info.emplace(LoadStringInfo(string_wz));
        loaded.npc_info.emplace(LoadNpcInfo(npc_wz));
        loaded.reactor_info.emplace(LoadReactorInfo(reactor_wz));
        loaded.core_info.emplace(CoreInfo::Load(item_wz));
        loaded.making_skill_recipe_info.emplace(
            MakingSkillRecipeInfo::Load(skill_wz, character_wz));
        loaded.star_planet_info.emplace(LoadStarPlanetInfo(ui_wz));
      },
      [&] {
        loaded.mob_zone_info.emplace(LoadMobZoneInfo(etc_wz));
        loaded.android_info.emplace(LoadAndroidInfo(etc_wz));
        loaded.fox_man_info.emplace(LoadFoxManInfo(etc_wz));
        loaded.field_attack_obj_info.emplace(LoadFieldAttackObjInfo(etc_wz));
        loaded.inner_ability_info.emplace(LoadInnerAbilityInfo(etc_wz));
        loaded.waiting_lines_boss_info.emplace(
            LoadWaitingLinesBossInfo(etc_wz));
        loaded.mirror_dungeon_info.emplace(
            LoadMirrorDungeonInfo(etc_wz, string_wz));
        loaded.time_gate_info.emplace(LoadTimeGateInfo(etc_wz));
        loaded.p_quest_info.emplace(LoadPQuestInfo(quest_wz));
        loaded.soul_collection_info.emplace(LoadSoulCollectionInfo(etc_wz));
        loaded.rune_stone_info.emplace(LoadRuneStoneInfo(etc_wz));
        loaded.elite_mob_info.emplace(LoadEliteMobInfo(packages));
        loaded.field_skill_info.emplace(LoadFieldSkillInfo(skill_wz));
        loaded.level_up_incentive_info.emplace(
            LoadLevelUpIncentiveInfo(etc_wz));
        loaded.piece_item_info.emplace(LoadPieceItemInfo(etc_wz));
        loaded.item_pot_life_info.emplace(LoadItemPotLifeInfo(etc_wz));
        loaded.effect_art_info.emplace(LoadEffectArtInfo(packages));
        loaded.commerce_info.emplace(LoadCommerceInfo(etc_wz, item_wz));
        loaded.tenth_board_game_info.emplace(LoadTenthBoardGameInfo(etc_wz));
      });

  run_wave(
      [&] {
        loaded.item_option_info.emplace(
            LoadItemOptionInfo(item_wz, *loaded.item_info));
      },
      [&] {
        loaded.familiar_info.emplace(
            LoadFamiliarInfo(character_wz, etc_wz, skill_wz, *loaded.mob_info,
                             *loaded.item_info));
      },
      [&] {
        loaded.pet_info.emplace(LoadPetInfo(*loaded.item_info));
        loaded.monster_book_info.emplace(
            LoadMonsterBookInfo(etc_wz, *loaded.item_info));
        loaded.monster_defense_info.emplace(
            LoadMonsterDefenseInfo(*loaded.field_info));
      });

  return loaded;
}

namespace {

template <typename T>
T TakeLoaded(std::optional<T>& slot) {
  if (!slot.has_value()) {
    throw std::runtime_error("WZ table was not loaded");
  }
  if constexpr (std::is_trivially_copyable_v<T>) {
    return *slot;
  } else {
    return std::move(*slot);
  }
}

}  // namespace

GameData::GameData(const WzConfig& config) : GameData(LoadAll(config)) {}

GameData::GameData(Loaded loaded)
    : packages_(std::move(loaded.packages)),
      skill_info_(TakeLoaded(loaded.skill_info)),
      field_info_(TakeLoaded(loaded.field_info)),
      mob_info_(TakeLoaded(loaded.mob_info)),
      mob_zone_info_(TakeLoaded(loaded.mob_zone_info)),
      item_info_(TakeLoaded(loaded.item_info)),
      core_info_(TakeLoaded(loaded.core_info)),
      item_option_info_(TakeLoaded(loaded.item_option_info)),
      string_info_(TakeLoaded(loaded.string_info)),
      npc_info_(TakeLoaded(loaded.npc_info)),
      reactor_info_(TakeLoaded(loaded.reactor_info)),
      quest_info_(TakeLoaded(loaded.quest_info)),
      familiar_info_(TakeLoaded(loaded.familiar_info)),
      pet_info_(TakeLoaded(loaded.pet_info)),
      android_info_(TakeLoaded(loaded.android_info)),
      fox_man_info_(TakeLoaded(loaded.fox_man_info)),
      monster_book_info_(TakeLoaded(loaded.monster_book_info)),
      field_attack_obj_info_(TakeLoaded(loaded.field_attack_obj_info)),
      inner_ability_info_(TakeLoaded(loaded.inner_ability_info)),
      waiting_lines_boss_info_(TakeLoaded(loaded.waiting_lines_boss_info)),
      mirror_dungeon_info_(TakeLoaded(loaded.mirror_dungeon_info)),
      time_gate_info_(TakeLoaded(loaded.time_gate_info)),
      p_quest_info_(TakeLoaded(loaded.p_quest_info)),
      soul_collection_info_(TakeLoaded(loaded.soul_collection_info)),
      rune_stone_info_(TakeLoaded(loaded.rune_stone_info)),
      elite_mob_info_(TakeLoaded(loaded.elite_mob_info)),
      field_skill_info_(TakeLoaded(loaded.field_skill_info)),
      level_up_incentive_info_(TakeLoaded(loaded.level_up_incentive_info)),
      piece_item_info_(TakeLoaded(loaded.piece_item_info)),
      item_pot_life_info_(TakeLoaded(loaded.item_pot_life_info)),
      effect_art_info_(TakeLoaded(loaded.effect_art_info)),
      commerce_info_(TakeLoaded(loaded.commerce_info)),
      monster_defense_info_(TakeLoaded(loaded.monster_defense_info)),
      making_skill_recipe_info_(TakeLoaded(loaded.making_skill_recipe_info)),
      star_planet_info_(TakeLoaded(loaded.star_planet_info)),
      tenth_board_game_info_(TakeLoaded(loaded.tenth_board_game_info)) {
  item_info_.LoadEquipGenderPairs(string_info_);
  g_game_data = this;
}

const WzPackage* GameData::package(const std::string_view name) const {
  const auto found = std::ranges::find_if(
      packages_, [&](const auto& package) { return package->name() == name; });
  return found != packages_.end() ? found->get() : nullptr;
}

GameData::~GameData() { g_game_data = nullptr; }

const GameData& GameData::Get() {
  if (g_game_data == nullptr) {
    util::LogError("[Wz] GameData::Get() called before GameData was loaded.");
    std::abort();
  }
  return *g_game_data;
}

}  // namespace lonems::wz
