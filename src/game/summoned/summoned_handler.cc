#include "game/summoned/summoned_handler.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "game/summoned/summoned.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::summoned {

namespace {

template <typename Value>
struct SummonedTableEntry {
  int32_t summoned_skill_id = 0;
  int32_t skill_id = 0;
  Value value{};

  [[nodiscard]] auto key() const {
    return std::pair(summoned_skill_id, skill_id);
  }
};

template <typename Value>
using SummonedTable = std::vector<SummonedTableEntry<Value>>;

SummonedTable<SummonedSkillHandlerFunction>& SkillHandlers() {
  static SummonedTable<SummonedSkillHandlerFunction> handlers;
  return handlers;
}

SummonedTable<SummonedAttackHandlerFunction>& AttackHandlers() {
  static SummonedTable<SummonedAttackHandlerFunction> handlers;
  return handlers;
}

SummonedTable<SummonedOwnAttackFunction>& OwnAttacks() {
  static SummonedTable<SummonedOwnAttackFunction> handlers;
  return handlers;
}

SummonedTable<SummonedAttackGateFunction>& AttackGates() {
  static SummonedTable<SummonedAttackGateFunction> gates;
  return gates;
}

SummonedTable<SummonedType>& Types() {
  static SummonedTable<SummonedType> types;
  return types;
}

SummonedTable<SummonedCastFunction>& Casts() {
  static SummonedTable<SummonedCastFunction> casts;
  return casts;
}

SummonedTable<bool>& NoTerms() {
  static SummonedTable<bool> no_terms;
  return no_terms;
}

SummonedTable<bool>& PartySkills() {
  static SummonedTable<bool> party_skills;
  return party_skills;
}

SummonedTable<SummonedLookFunction>& Looks() {
  static SummonedTable<SummonedLookFunction> looks;
  return looks;
}

SummonedTable<std::chrono::milliseconds>& FirstSkillDelays() {
  static SummonedTable<std::chrono::milliseconds> delays;
  return delays;
}

template <typename Value>
bool FreezeTable(SummonedTable<Value>& table, const std::string_view kind) {
  std::ranges::stable_sort(table, {}, &SummonedTableEntry<Value>::key);
  bool valid = true;
  for (size_t i = 0; i < table.size(); ++i) {
    const SummonedTableEntry<Value>& entry = table[i];
    if (i > 0 && table[i - 1].key() == entry.key()) {
      util::LogError("[Summoned] summon {} skill {} has two {}",
                     entry.summoned_skill_id, entry.skill_id, kind);
      valid = false;
    }
    if (!IsSummonedSkill(entry.summoned_skill_id)) {
      util::LogError("[Summoned] {} on skill {}, which has no Skill.wz summon",
                     kind, entry.summoned_skill_id);
      valid = false;
    }
    if (wz::SkillInfo::Get().GetSkill(entry.skill_id) == nullptr) {
      util::LogError("[Summoned] {} for skill {}, which Skill.wz lacks", kind,
                     entry.skill_id);
      valid = false;
    }
  }
  table.shrink_to_fit();
  util::LogInfo("[Summoned] {} {} registered", table.size(), kind);
  return valid;
}

template <typename Value>
const SummonedTableEntry<Value>* FindInTable(const SummonedTable<Value>& table,
                                             const int32_t summoned_skill_id,
                                             const int32_t skill_id) {
  const auto key = std::pair(summoned_skill_id, skill_id);
  const auto found =
      std::ranges::lower_bound(table, key, {}, &SummonedTableEntry<Value>::key);
  return found != table.end() && found->key() == key ? &*found : nullptr;
}

template <typename Function>
Function FindFunction(const SummonedTable<Function>& table,
                      const int32_t summoned_skill_id, const int32_t skill_id) {
  const auto* entry = FindInTable(table, summoned_skill_id, skill_id);
  return entry != nullptr ? entry->value : nullptr;
}

}  // namespace

void RegisterSummonedSkillHandler(const int32_t summoned_skill_id,
                                  const int32_t skill_id,
                                  const SummonedSkillHandlerFunction handler) {
  SkillHandlers().push_back({.summoned_skill_id = summoned_skill_id,
                             .skill_id = skill_id,
                             .value = handler});
}

void RegisterSummonedAttackHandler(
    const int32_t summoned_skill_id, const int32_t attack_skill_id,
    const SummonedAttackHandlerFunction handler) {
  AttackHandlers().push_back({.summoned_skill_id = summoned_skill_id,
                              .skill_id = attack_skill_id,
                              .value = handler});
}

void RegisterSummonedOwnAttack(const int32_t summoned_skill_id,
                               const SummonedOwnAttackFunction resolve) {
  OwnAttacks().push_back({.summoned_skill_id = summoned_skill_id,
                          .skill_id = summoned_skill_id,
                          .value = resolve});
}

void RegisterSummonedAttackGate(const int32_t summoned_skill_id,
                                const int32_t attack_skill_id,
                                const SummonedAttackGateFunction gate) {
  AttackGates().push_back({.summoned_skill_id = summoned_skill_id,
                           .skill_id = attack_skill_id,
                           .value = gate});
}

void RegisterSummonedType(const int32_t summoned_skill_id,
                          const SummonedType type) {
  Types().push_back({.summoned_skill_id = summoned_skill_id,
                     .skill_id = summoned_skill_id,
                     .value = type});
}

void RegisterSummonedCast(const int32_t summoned_skill_id,
                          const SummonedCastFunction cast) {
  Casts().push_back({.summoned_skill_id = summoned_skill_id,
                     .skill_id = summoned_skill_id,
                     .value = cast});
}

void RegisterSummonedNoTerm(const int32_t summoned_skill_id) {
  NoTerms().push_back({.summoned_skill_id = summoned_skill_id,
                       .skill_id = summoned_skill_id,
                       .value = true});
}

void RegisterSummonedPartySkill(const int32_t summoned_skill_id) {
  PartySkills().push_back({.summoned_skill_id = summoned_skill_id,
                           .skill_id = summoned_skill_id,
                           .value = true});
}

void RegisterSummonedLook(const int32_t summoned_skill_id,
                          const SummonedLookFunction look) {
  Looks().push_back({.summoned_skill_id = summoned_skill_id,
                     .skill_id = summoned_skill_id,
                     .value = look});
}

void RegisterSummonedFirstSkillDelay(const int32_t summoned_skill_id,
                                     const std::chrono::milliseconds delay) {
  FirstSkillDelays().push_back({.summoned_skill_id = summoned_skill_id,
                                .skill_id = summoned_skill_id,
                                .value = delay});
}

bool FreezeSummonedHandlers() {
  LoadSummonedSkills();
  const bool skills = FreezeTable(SkillHandlers(), "summon skill handlers");
  const bool attacks = FreezeTable(AttackHandlers(), "summon attack handlers");
  const bool own_attacks = FreezeTable(OwnAttacks(), "summon own attacks");
  const bool gates = FreezeTable(AttackGates(), "summon attack gates");
  const bool types = FreezeTable(Types(), "summon types");
  const bool casts = FreezeTable(Casts(), "summon casts");
  const bool no_terms = FreezeTable(NoTerms(), "summons with no term");
  const bool party_skills =
      FreezeTable(PartySkills(), "summons with party skills");
  const bool looks = FreezeTable(Looks(), "summon looks");
  const bool first_skill_delays =
      FreezeTable(FirstSkillDelays(), "summon first skill delays");
  return skills && attacks && own_attacks && gates && types && casts &&
         no_terms && party_skills && looks && first_skill_delays;
}

SummonedSkillHandlerFunction FindSummonedSkillHandler(
    const int32_t summoned_skill_id, const int32_t skill_id) {
  return FindFunction(SkillHandlers(), summoned_skill_id, skill_id);
}

bool IsSummonedAttackSkill(const int32_t summoned_skill_id,
                           const int32_t attack_skill_id) {
  return summoned_skill_id == attack_skill_id ||
         FindSummonedAttackHandler(summoned_skill_id, attack_skill_id) !=
             nullptr ||
         FindSummonedAttackGate(summoned_skill_id, attack_skill_id) != nullptr;
}

SummonedAttackHandlerFunction FindSummonedAttackHandler(
    const int32_t summoned_skill_id, const int32_t attack_skill_id) {
  return FindFunction(AttackHandlers(), summoned_skill_id, attack_skill_id);
}

SummonedAttackGateFunction FindSummonedAttackGate(
    const int32_t summoned_skill_id, const int32_t attack_skill_id) {
  return FindFunction(AttackGates(), summoned_skill_id, attack_skill_id);
}

int32_t ResolveSummonedOwnAttack(const user::User& user,
                                 const Summoned& summoned) {
  const SummonedOwnAttackFunction resolve =
      FindFunction(OwnAttacks(), summoned.skill_id(), summoned.skill_id());
  return resolve != nullptr ? resolve(user, summoned) : summoned.skill_id();
}

const SummonedType* FindSummonedType(const int32_t summoned_skill_id) {
  const auto* entry =
      FindInTable(Types(), summoned_skill_id, summoned_skill_id);
  return entry != nullptr ? &entry->value : nullptr;
}

SummonedCastFunction FindSummonedCast(const int32_t summoned_skill_id) {
  return FindFunction(Casts(), summoned_skill_id, summoned_skill_id);
}

bool IsSummonedNoTerm(const int32_t summoned_skill_id) {
  return FindInTable(NoTerms(), summoned_skill_id, summoned_skill_id) !=
         nullptr;
}

bool IsSummonedPartySkill(const int32_t summoned_skill_id) {
  return FindInTable(PartySkills(), summoned_skill_id, summoned_skill_id) !=
         nullptr;
}

int32_t GetSummonedLook(const user::User& user,
                        const int32_t summoned_skill_id) {
  const SummonedLookFunction look =
      FindFunction(Looks(), summoned_skill_id, summoned_skill_id);
  return look != nullptr ? look(user) : 0;
}

std::optional<std::chrono::milliseconds> FindSummonedFirstSkillDelay(
    const int32_t summoned_skill_id) {
  const auto* entry =
      FindInTable(FirstSkillDelays(), summoned_skill_id, summoned_skill_id);
  return entry != nullptr ? std::optional(entry->value) : std::nullopt;
}

}  // namespace lonems::game::summoned
