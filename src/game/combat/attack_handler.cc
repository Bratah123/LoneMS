#include "game/combat/attack_handler.h"

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

template <typename Function>
struct AttackTableEntry {
  int32_t skill_id = 0;
  Function function = nullptr;
};

std::vector<AttackTableEntry<AttackHandlerFunction>>& AttackHandlers() {
  static std::vector<AttackTableEntry<AttackHandlerFunction>> handlers;
  return handlers;
}

std::vector<AttackTableEntry<AttackGateFunction>>& AttackGates() {
  static std::vector<AttackTableEntry<AttackGateFunction>> gates;
  return gates;
}

template <typename Entry>
bool FreezeTable(std::vector<Entry>& table, const std::string_view kind) {
  std::ranges::stable_sort(table, {}, &Entry::skill_id);
  bool valid = true;
  for (size_t i = 0; i < table.size(); ++i) {
    const int32_t skill_id = table[i].skill_id;
    if (i > 0 && table[i - 1].skill_id == skill_id) {
      util::LogError("[Combat] skill {} has two {}", skill_id, kind);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(skill_id) == nullptr) {
      util::LogError("[Combat] {} for skill {}, which Skill.wz lacks", kind,
                     skill_id);
      valid = false;
    }
  }
  table.shrink_to_fit();
  util::LogInfo("[Combat] {} {} registered", table.size(), kind);
  return valid;
}

template <typename Function>
Function FindInTable(const std::vector<AttackTableEntry<Function>>& table,
                     const int32_t skill_id) {
  const auto found = std::ranges::lower_bound(
      table, skill_id, {}, &AttackTableEntry<Function>::skill_id);
  return found != table.end() && found->skill_id == skill_id ? found->function
                                                             : nullptr;
}

}  // namespace

void RegisterAttackHandler(const int32_t skill_id,
                           const AttackHandlerFunction handler) {
  AttackHandlers().push_back({.skill_id = skill_id, .function = handler});
}

void RegisterAttackGate(const int32_t skill_id, const AttackGateFunction gate) {
  AttackGates().push_back({.skill_id = skill_id, .function = gate});
}

bool FreezeAttackHandlers() {
  const bool handlers = FreezeTable(AttackHandlers(), "attack handlers");
  const bool gates = FreezeTable(AttackGates(), "attack gates");
  return handlers && gates;
}

AttackHandlerFunction FindAttackHandler(const int32_t skill_id) {
  return FindInTable(AttackHandlers(), skill_id);
}

AttackGateFunction FindAttackGate(const int32_t skill_id) {
  return FindInTable(AttackGates(), skill_id);
}

}  // namespace lonems::game::combat
