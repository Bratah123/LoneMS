#include "game/combat/attack_handler.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

struct AttackHandlerEntry {
  int32_t skill_id = 0;
  AttackHandlerFunction handler = nullptr;
};

std::vector<AttackHandlerEntry>& AttackHandlers() {
  static std::vector<AttackHandlerEntry> handlers;
  return handlers;
}

}  // namespace

void RegisterAttackHandler(const int32_t skill_id,
                           const AttackHandlerFunction handler) {
  AttackHandlers().push_back({.skill_id = skill_id, .handler = handler});
}

bool FreezeAttackHandlers() {
  std::vector<AttackHandlerEntry>& handlers = AttackHandlers();
  std::ranges::stable_sort(handlers, {}, &AttackHandlerEntry::skill_id);
  bool valid = true;
  for (size_t i = 0; i < handlers.size(); ++i) {
    const int32_t skill_id = handlers[i].skill_id;
    if (i > 0 && handlers[i - 1].skill_id == skill_id) {
      util::LogError("[Combat] skill {} has two attack handlers", skill_id);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
      util::LogError(
          "[Combat] attack handler for skill {}, which Skill.wz lacks",
          skill_id);
      valid = false;
    }
  }
  handlers.shrink_to_fit();
  util::LogInfo("[Combat] {} attack handlers registered", handlers.size());
  return valid;
}

AttackHandlerFunction FindAttackHandler(const int32_t skill_id) {
  const std::vector<AttackHandlerEntry>& handlers = AttackHandlers();
  const auto found = std::ranges::lower_bound(handlers, skill_id, {},
                                              &AttackHandlerEntry::skill_id);
  return found != handlers.end() && found->skill_id == skill_id ? found->handler
                                                                : nullptr;
}

}  // namespace lonems::game::combat
