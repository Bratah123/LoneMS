#include "wz/game_data.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include "util/log.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::wz {

namespace {

const GameData* g_game_data = nullptr;

std::filesystem::path EnvironmentPathOr(const char* name,
                                        std::string_view fallback) {
  const char* value = std::getenv(name);
  return value != nullptr ? std::filesystem::path(value)
                          : std::filesystem::path(fallback);
}

double MillisecondsSince(std::chrono::steady_clock::time_point start) {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now() - start)
      .count();
}

WzPackage OpenPackage(const WzConfig& config, std::string_view name) {
  const auto start = std::chrono::steady_clock::now();
  WzPackage package =
      WzPackage::Open(config.source_dir, config.cache_dir, name);
  util::LogInfo("[Wz] {}: {} {} nodes ({:.1f} MiB) in {:.0f} ms.", name,
                package.cache_result() == WzCacheResult::kBaked
                    ? "baked from XML,"
                    : "loaded cache,",
                package.node_count(),
                static_cast<double>(package.byte_size()) / (1024.0 * 1024.0),
                MillisecondsSince(start));
  return package;
}

SkillInfo LoadSkillInfo(const WzConfig& config) {
  const WzPackage package = OpenPackage(config, "Skill.wz");
  const auto start = std::chrono::steady_clock::now();
  SkillInfo info = SkillInfo::Load(package);
  const SkillInfoStats& stats = info.stats();
  util::LogInfo(
      "[Wz] SkillInfo: {} skills, {} levels, {} values in {:.0f} ms ({} WZ "
      "keys not mapped, {} formula errors).",
      stats.skills, stats.levels, stats.values, MillisecondsSince(start),
      stats.ignored_keys, stats.formula_errors);
  for (const std::string& sample : stats.formula_error_samples) {
    util::LogWarn("[Wz] SkillInfo: unparsed formula {}", sample);
  }
  return info;
}

}  // namespace

WzConfig WzConfig::FromEnvironment() {
  return {.source_dir = EnvironmentPathOr("LONEMS_WZ_DIR", LONEMS_WZ_DIR),
          .cache_dir =
              EnvironmentPathOr("LONEMS_WZ_CACHE_DIR", LONEMS_WZ_CACHE_DIR)};
}

GameData::GameData(const WzConfig& config)
    : skill_info_(LoadSkillInfo(config)) {
  g_game_data = this;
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
