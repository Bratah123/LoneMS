#include "game/skill/skill_handler.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

struct SkillHandlerEntry {
  int32_t skill_id = 0;
  SkillHandlerFunction handler = nullptr;
};

std::vector<SkillHandlerEntry>& SkillHandlers() {
  static std::vector<SkillHandlerEntry> handlers;
  return handlers;
}

}  // namespace

void RegisterSkillHandler(const int32_t skill_id,
                          const SkillHandlerFunction handler) {
  SkillHandlers().push_back({.skill_id = skill_id, .handler = handler});
}

bool FreezeSkillHandlers() {
  std::vector<SkillHandlerEntry>& handlers = SkillHandlers();
  std::ranges::stable_sort(handlers, {}, &SkillHandlerEntry::skill_id);
  bool valid = true;
  for (size_t i = 0; i < handlers.size(); ++i) {
    const int32_t skill_id = handlers[i].skill_id;
    if (i > 0 && handlers[i - 1].skill_id == skill_id) {
      util::LogError("[Skill] skill {} has two handlers", skill_id);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
      util::LogError("[Skill] handler for skill {}, which Skill.wz lacks",
                     skill_id);
      valid = false;
    }
  }
  handlers.shrink_to_fit();
  util::LogInfo("[Skill] {} skill handlers registered", handlers.size());
  return valid;
}

SkillHandlerFunction FindSkillHandler(const int32_t skill_id) {
  const std::vector<SkillHandlerEntry>& handlers = SkillHandlers();
  const auto found = std::ranges::lower_bound(handlers, skill_id, {},
                                              &SkillHandlerEntry::skill_id);
  return found != handlers.end() && found->skill_id == skill_id ? found->handler
                                                                : nullptr;
}

}  // namespace lonems::game::skill
