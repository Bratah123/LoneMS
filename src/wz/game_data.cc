#include "wz/game_data.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/mob_info.h"
#include "wz/monster_book_info.h"
#include "wz/npc_info.h"
#include "wz/quest_info.h"
#include "wz/reactor_info.h"
#include "wz/skill_info.h"
#include "wz/string_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

const GameData* g_game_data = nullptr;

template <typename T>
T TakeLoaded(std::optional<T>& slot) {
  if (!slot.has_value()) {
    throw std::logic_error("WZ table was not loaded");
  }
  return *std::move(slot);
}

bool IsUnusedRuntimePackage(const std::string_view name) noexcept {
  return name == "Base.wz" || name == "Morph.wz" || name == "Sound.wz" ||
         name == "UI.wz";
}

std::filesystem::path EnvironmentPathOr(const char* name,
                                        const std::string_view fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? std::filesystem::path(value)
                          : std::filesystem::path(fallback);
}

std::vector<std::string> PackageNames(const WzConfig& config) {
  std::vector<std::string> names;
  names.reserve(20);
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(config.source_dir, error)) {
    if (entry.is_directory() && entry.path().extension() == ".wz") {
      names.push_back(entry.path().filename().string());
    }
  }
  for (const auto& entry :
       std::filesystem::directory_iterator(config.cache_dir, error)) {
    const std::string file = entry.path().filename().string();
    if (entry.is_regular_file() && file.ends_with(".wz.bin")) {
      names.push_back(file.substr(0, file.size() - 4));
    }
  }
  std::ranges::sort(names);
  const auto [first, last] = std::ranges::unique(names);
  names.erase(first, last);
  return names;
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

void LoadSkillInfo(std::optional<SkillInfo>& out, const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const SkillInfo& info = out.emplace(SkillInfo::Load(package));
  const SkillInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] SkillInfo: {} skills, {} levels, {} values, {} mob skills in "
      "{:.0f} ms ({} WZ keys not mapped, {} formula errors).",
      stats.skills, stats.levels, stats.values, info.mob_skills().size(),
      util::MillisSince(start), stats.ignored_keys, stats.formula_errors);
  for (const std::string& sample : stats.formula_error_samples) {
    util::LogWarn("[Wz] SkillInfo: unparsed formula {}", sample);
  }
}

void LoadFieldInfo(std::optional<FieldInfo>& out, const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const FieldInfo& info = out.emplace(FieldInfo::Load(package));
  package.ReleaseColdPages();
  const FieldInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] FieldInfo: {} fields ({} linked), {} footholds, {} ladders/ropes, "
      "{} portals, {} life, {} reactors, {} areas, {} seats in {:.0f} ms.",
      stats.fields, stats.linked_fields, stats.footholds, stats.ladder_ropes,
      stats.portals, stats.lives, stats.reactors, stats.areas, stats.seats,
      util::MillisSince(start));
}

void LoadMobInfo(std::optional<MobInfo>& out, const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const MobInfo& info = out.emplace(MobInfo::Load(package));
  package.ReleaseColdPages();
  const MobInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] MobInfo: {} mobs, {} skills, {} attacks, {} revives in {:.0f} ms.",
      stats.mobs, stats.skills, stats.attacks, stats.revives,
      util::MillisSince(start));
}

void LoadMobZoneInfo(std::optional<MobZoneInfo>& out,
                     const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const MobZoneInfo& info = out.emplace(MobZoneInfo::Load(package));
  util::LogInfo("[Wz] MobZoneInfo: {} zone mobs in {:.0f} ms.",
                info.entries().size(), util::MillisSince(start));
}

void LoadNpcInfo(std::optional<NpcInfo>& out, const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const NpcInfo& info = out.emplace(NpcInfo::Load(package));
  package.ReleaseColdPages();
  util::LogInfo("[Wz] NpcInfo: {} npcs in {:.0f} ms.", info.npcs().size(),
                util::MillisSince(start));
}

void LoadReactorInfo(std::optional<ReactorInfo>& out,
                     const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const ReactorInfo& info = out.emplace(ReactorInfo::Load(package));
  package.ReleaseColdPages();
  util::LogInfo("[Wz] ReactorInfo: {} reactors in {:.0f} ms.",
                info.reactors().size(), util::MillisSince(start));
}

void LoadFamiliarInfo(std::optional<FamiliarInfo>& out,
                      const WzPackage& character_wz, const WzPackage& etc_wz,
                      const WzPackage& skill_wz, const MobInfo& mobs,
                      const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  const FamiliarInfo& info = out.emplace(
      FamiliarInfo::Load(character_wz, etc_wz, skill_wz, mobs, items));
  util::LogInfo("[Wz] FamiliarInfo: {} familiars, {} skills in {:.0f} ms.",
                info.familiars().size(), info.skills().size(),
                util::MillisSince(start));
}

void LoadMonsterBookInfo(std::optional<MonsterBookInfo>& out,
                         const WzPackage& etc_wz, const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  const MonsterBookInfo& info =
      out.emplace(MonsterBookInfo::Load(etc_wz, items));
  util::LogInfo(
      "[Wz] MonsterBookInfo: {} cards, {} sets, {} tiers, {} medals in {:.0f} "
      "ms.",
      info.cards().size(), info.sets().size(), info.general_stats().size(),
      info.medals().size(), util::MillisSince(start));
}

void LoadQuestInfo(std::optional<QuestInfo>& out, const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const QuestInfo& info = out.emplace(QuestInfo::Load(package));
  package.ReleaseColdPages();
  util::LogInfo("[Wz] QuestInfo: {} quests in {:.0f} ms.",
                info.quests().size(), util::MillisSince(start));
}

void LoadItemInfo(std::optional<ItemInfo>& out, const WzPackage& item_wz,
                  const WzPackage& character_wz, const WzPackage& etc_wz) {
  const auto start = std::chrono::steady_clock::now();
  const ItemInfo& info =
      out.emplace(ItemInfo::Load(item_wz, character_wz, etc_wz));
  util::LogInfo(
      "[Wz] ItemInfo: {} items and equips, {} set items in {:.0f} ms.",
      info.items().size(), info.set_items().size(), util::MillisSince(start));
}

void LoadItemOptionInfo(std::optional<ItemOptionInfo>& out,
                        const WzPackage& item_wz, const ItemInfo& items) {
  const auto start = std::chrono::steady_clock::now();
  const ItemOptionInfo& info =
      out.emplace(ItemOptionInfo::Load(item_wz, items));
  util::LogInfo(
      "[Wz] ItemOptionInfo: {} options, {} levels, {} equips with fixed "
      "options, {} nebulites in {:.0f} ms.",
      info.options().size(), info.stats().levels,
      info.equip_fixed_options().size(), info.stats().socket_options,
      util::MillisSince(start));
}

void LoadStringInfo(std::optional<StringInfo>& out, const WzPackage& package) {
  const auto start = std::chrono::steady_clock::now();
  const StringInfo& info = out.emplace(StringInfo::Load(package));
  package.ReleaseColdPages();
  util::LogInfo(
      "[Wz] StringInfo: {} item, {} mob, {} npc, {} map, {} skill names in "
      "{:.0f} ms.",
      info.items().entries().size(), info.mobs().entries().size(),
      info.npcs().entries().size(), info.maps().entries().size(),
      info.skills().entries().size(), util::MillisSince(start));
}

}  // namespace

struct GameData::LoadedData {
  std::vector<std::unique_ptr<WzPackage>> packages;
  std::optional<SkillInfo> skill_info;
  std::optional<FieldInfo> field_info;
  std::optional<MobInfo> mob_info;
  std::optional<MobZoneInfo> mob_zone_info;
  std::optional<ItemInfo> item_info;
  std::optional<ItemOptionInfo> item_option_info;
  std::optional<StringInfo> string_info;
  std::optional<NpcInfo> npc_info;
  std::optional<ReactorInfo> reactor_info;
  std::optional<QuestInfo> quest_info;
  std::optional<FamiliarInfo> familiar_info;
  std::optional<MonsterBookInfo> monster_book_info;

  static LoadedData Load(const WzConfig& config) {
    LoadedData data;
    data.packages = OpenAllPackages(config);
    const WzPackage& skill_wz = RequirePackage(data.packages, "Skill.wz");
    const WzPackage& map_wz = RequirePackage(data.packages, "Map.wz");
    const WzPackage& mob_wz = RequirePackage(data.packages, "Mob.wz");
    const WzPackage& etc_wz = RequirePackage(data.packages, "Etc.wz");
    const WzPackage& item_wz = RequirePackage(data.packages, "Item.wz");
    const WzPackage& character_wz =
        RequirePackage(data.packages, "Character.wz");
    const WzPackage& string_wz = RequirePackage(data.packages, "String.wz");
    const WzPackage& npc_wz = RequirePackage(data.packages, "Npc.wz");
    const WzPackage& reactor_wz = RequirePackage(data.packages, "Reactor.wz");
    const WzPackage& quest_wz = RequirePackage(data.packages, "Quest.wz");

    // Evict cold interior pages on unused runtime packages upfront.
    for (const auto& package : data.packages) {
      if (IsUnusedRuntimePackage(package->name())) {
        package->ReleaseColdPages(true);
      }
    }

    constexpr size_t kWorkerCount = 7;
    std::vector<std::exception_ptr> errors(kWorkerCount);
    std::atomic<int> familiar_deps{2};
    {
      std::vector<std::jthread> threads;
      threads.reserve(kWorkerCount - 1);
      const auto spawn = [&](const size_t slot, auto fn) {
        threads.emplace_back([&, slot, fn = std::move(fn)] {
          try {
            fn();
          } catch (...) {
            errors[slot] = std::current_exception();
          }
        });
      };

      // Wave DAG: independent providers run concurrently; ItemOptionInfo and
      // MonsterBookInfo chain immediately after ItemInfo, and FamiliarInfo runs
      // on whichever of the ItemInfo / MobInfo workers finishes second
      // (acquire-release synced)
      spawn(1, [&] {
        LoadItemInfo(data.item_info, item_wz, character_wz, etc_wz);
        const bool run_familiar =
            familiar_deps.fetch_sub(1, std::memory_order_acq_rel) == 1;
        LoadItemOptionInfo(data.item_option_info, item_wz,
                           data.item_info.value());
        LoadMonsterBookInfo(data.monster_book_info, etc_wz,
                            data.item_info.value());
        if (run_familiar) {
          LoadFamiliarInfo(data.familiar_info, character_wz, etc_wz, skill_wz,
                           data.mob_info.value(), data.item_info.value());
        }
      });
      spawn(2, [&] {
        LoadMobInfo(data.mob_info, mob_wz);
        if (familiar_deps.fetch_sub(1, std::memory_order_acq_rel) == 1) {
          LoadFamiliarInfo(data.familiar_info, character_wz, etc_wz, skill_wz,
                           data.mob_info.value(), data.item_info.value());
        }
        LoadMobZoneInfo(data.mob_zone_info, etc_wz);
      });
      spawn(3, [&] { LoadQuestInfo(data.quest_info, quest_wz); });
      spawn(4, [&] { LoadSkillInfo(data.skill_info, skill_wz); });
      spawn(5, [&] {
        LoadNpcInfo(data.npc_info, npc_wz);
        LoadReactorInfo(data.reactor_info, reactor_wz);
      });
      spawn(6, [&] { LoadStringInfo(data.string_info, string_wz); });

      try {
        LoadFieldInfo(data.field_info, map_wz);
      } catch (...) {
        errors[0] = std::current_exception();
      }
    }
    for (const std::exception_ptr& error : errors) {
      if (error) {
        std::rethrow_exception(error);
      }
    }
    return data;
  }
};

WzConfig WzConfig::FromEnvironment() {
  return {.source_dir = EnvironmentPathOr("LONEMS_WZ_DIR", LONEMS_WZ_DIR),
          .cache_dir =
              EnvironmentPathOr("LONEMS_WZ_CACHE_DIR", LONEMS_WZ_CACHE_DIR)};
}

GameData::GameData(LoadedData loaded)
    : packages_(std::move(loaded.packages)),
      skill_info_(TakeLoaded(loaded.skill_info)),
      field_info_(TakeLoaded(loaded.field_info)),
      mob_info_(TakeLoaded(loaded.mob_info)),
      mob_zone_info_(TakeLoaded(loaded.mob_zone_info)),
      item_info_(TakeLoaded(loaded.item_info)),
      item_option_info_(TakeLoaded(loaded.item_option_info)),
      string_info_(TakeLoaded(loaded.string_info)),
      npc_info_(TakeLoaded(loaded.npc_info)),
      reactor_info_(TakeLoaded(loaded.reactor_info)),
      quest_info_(TakeLoaded(loaded.quest_info)),
      familiar_info_(TakeLoaded(loaded.familiar_info)),
      monster_book_info_(TakeLoaded(loaded.monster_book_info)) {
  ReleaseColdPages();
  g_game_data = this;
}

GameData::GameData(const WzConfig& config)
    : GameData(LoadedData::Load(config)) {}

void GameData::ReleaseColdPages() const noexcept {
  for (const auto& package : packages_) {
    package->ReleaseColdPages(IsUnusedRuntimePackage(package->name()));
  }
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
