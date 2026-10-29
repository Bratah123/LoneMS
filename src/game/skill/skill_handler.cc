#include "game/skill/skill_handler.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

template <typename Function>
struct SkillTableEntry {
  int32_t skill_id = 0;
  Function function = nullptr;
};

std::vector<SkillTableEntry<SkillHandlerFunction>>& SkillHandlers() {
  static std::vector<SkillTableEntry<SkillHandlerFunction>> handlers;
  return handlers;
}

std::vector<SkillTableEntry<SkillCooltimeFunction>>& SkillCooltimes() {
  static std::vector<SkillTableEntry<SkillCooltimeFunction>> cooltimes;
  return cooltimes;
}

template <typename Entry>
bool FreezeTable(std::vector<Entry>& table, const std::string_view kind) {
  std::ranges::stable_sort(table, {}, &Entry::skill_id);
  bool valid = true;
  for (size_t i = 0; i < table.size(); ++i) {
    const int32_t skill_id = table[i].skill_id;
    if (i > 0 && table[i - 1].skill_id == skill_id) {
      util::LogError("[Skill] skill {} has two {}", skill_id, kind);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
      util::LogError("[Skill] {} for skill {}, which Skill.wz lacks", kind,
                     skill_id);
      valid = false;
    }
  }
  table.shrink_to_fit();
  util::LogInfo("[Skill] {} {} registered", table.size(), kind);
  return valid;
}

template <typename Function>
Function FindInTable(const std::vector<SkillTableEntry<Function>>& table,
                     const int32_t skill_id) {
  const auto found = std::ranges::lower_bound(
      table, skill_id, {}, &SkillTableEntry<Function>::skill_id);
  return found != table.end() && found->skill_id == skill_id ? found->function
                                                             : nullptr;
}

}  // namespace

void RegisterSkillHandler(const int32_t skill_id,
                          const SkillHandlerFunction handler) {
  SkillHandlers().push_back({.skill_id = skill_id, .function = handler});
}

void RegisterSkillCooltime(const int32_t skill_id,
                           const SkillCooltimeFunction rule) {
  SkillCooltimes().push_back({.skill_id = skill_id, .function = rule});
}

bool FreezeSkillHandlers() {
  const bool handlers = FreezeTable(SkillHandlers(), "skill handlers");
  const bool cooltimes = FreezeTable(SkillCooltimes(), "skill cooltime rules");
  return handlers && cooltimes;
}

SkillHandlerFunction FindSkillHandler(const int32_t skill_id) {
  return FindInTable(SkillHandlers(), skill_id);
}

SkillCooltimeFunction FindSkillCooltime(const int32_t skill_id) {
  return FindInTable(SkillCooltimes(), skill_id);
}

}  // namespace lonems::game::skill
