#include "script/script_resolver.h"

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "wz/npc_info.h"

namespace lonems::script {

namespace {

// Npc.wz info/script/<n>/start and end are YYYYMMDD numbers
constexpr int32_t kYearScale = 10000;
constexpr int32_t kMonthScale = 100;
constexpr std::string_view kStorageScript = "storage";

bool InWindow(const wz::NpcScript& script, const int32_t today) {
  const bool after_start = script.start == 0 || today >= script.start;
  const bool before_end = script.end == 0 || today <= script.end;
  return after_start && before_end;
}

}  // namespace

int32_t ScriptDate(const std::chrono::system_clock::time_point now) {
  const std::chrono::year_month_day date{
      std::chrono::floor<std::chrono::days>(now)};
  return (static_cast<int32_t>(date.year()) * kYearScale) +
         (static_cast<int32_t>(static_cast<unsigned>(date.month())) *
          kMonthScale) +
         static_cast<int32_t>(static_cast<unsigned>(date.day()));
}

std::vector<std::string> NpcScriptNames(const int32_t template_id,
                                        const wz::NpcTemplate* npc,
                                        const int32_t today) {
  std::vector<std::string> names;
  if (npc != nullptr) {
    for (const wz::NpcScript& script : npc->scripts()) {
      if (!script.script.empty() && InWindow(script, today)) {
        names.emplace_back(script.script);
        break;
      }
    }
  }
  names.push_back(std::to_string(template_id));
  if (npc != nullptr && npc->trunk_put() != 0) {
    names.emplace_back(kStorageScript);
  }
  return names;
}

}  // namespace lonems::script
