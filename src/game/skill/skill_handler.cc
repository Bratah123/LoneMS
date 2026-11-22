#include "game/skill/skill_handler.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/skill/area_dot_request.h"
#include "game/skill/skill.h"
#include "game/stat/basic_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// FindParty 0x1531470 mirrors its rect while move action bit 0 is clear
constexpr uint8_t kFacingLeftBit = 1;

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

std::vector<SkillTableEntry<SkillUseGateFunction>>& SkillUseGates() {
  static std::vector<SkillTableEntry<SkillUseGateFunction>> gates;
  return gates;
}

std::vector<SkillTableEntry<SkillUseGateFunction>>& HeldSkillUseGates() {
  static std::vector<SkillTableEntry<SkillUseGateFunction>> gates;
  return gates;
}

std::vector<SkillTableEntry<SkillTickFunction>>& SkillTicks() {
  static std::vector<SkillTableEntry<SkillTickFunction>> ticks;
  return ticks;
}

std::vector<SkillTableEntry<AffectedAreaTickFunction>>& AffectedAreaTicks() {
  static std::vector<SkillTableEntry<AffectedAreaTickFunction>> ticks;
  return ticks;
}

std::vector<SkillTableEntry<AffectedAreaAttackFunction>>&
AffectedAreaAttacks() {
  static std::vector<SkillTableEntry<AffectedAreaAttackFunction>> attacks;
  return attacks;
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

int32_t JobOf(const user::User& user) {
  return user.character_data().character_stat().job;
}

bool IsFacingLeft(const user::User& user) {
  return (user.position().move_action & kFacingLeftBit) != 0;
}

int32_t LearnedValue(const user::User& user, const SkillId skill,
                     int32_t (wz::SkillLevelData::*value)() const) {
  const stat::LearnedSkill learned =
      user.skills().GetLearnedSkill(SkillIdValue(skill));
  return learned.learned() ? (learned.data().*value)() : 0;
}

int32_t LearnedX(const user::User& user, const SkillId skill_id) {
  const stat::LearnedSkill learned =
      user.skills().GetLearnedSkill(SkillIdValue(skill_id));
  return learned.learned() ? learned.data().x() : 0;
}

void HoldUntilToggledOff(stat::TemporaryStatEntry& entry,
                         const stat::TemporaryStatClock::time_point now) {
  entry.duration_ms = constants::kToggleTermMs;
  entry.expire = now + std::chrono::milliseconds(constants::kToggleTermMs);
}

int32_t SkillStat::Value(const wz::SkillLevelData& data,
                         const int32_t level) const {
  switch (source) {
    case Source::kField:
      return data.Get(field);
    case Source::kConstant:
      return constant;
    case Source::kLevel:
      return level;
  }
  return 0;
}

void SetSkillStats(user::User& user, const wz::SkillEntry& skill,
                   const int32_t level, const std::span<const SkillStat> rows) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, kMaxSkillStats> entries{};
  const size_t count = std::min(rows.size(), kMaxSkillStats);
  for (size_t index = 0; index < count; ++index) {
    entries[index] = MakeSkillTemporaryStat(
        rows[index].stat, rows[index].Value(data, level), skill, level, now);
  }
  user.buffs().SetTemporaryStat(std::span(entries).first(count));
}

wz::SkillLevelData GetLearnedData(const user::User& user, const SkillId id) {
  const stat::LearnedSkill learned =
      user.skills().GetLearnedSkill(SkillIdValue(id));
  return learned.learned() ? learned.data() : wz::SkillLevelData{};
}

void RegisterSkillHandler(const int32_t skill_id,
                          const SkillHandlerFunction handler) {
  SkillHandlers().push_back({.skill_id = skill_id, .function = handler});
}

void RegisterSkillCooltime(const int32_t skill_id,
                           const SkillCooltimeFunction rule) {
  SkillCooltimes().push_back({.skill_id = skill_id, .function = rule});
}

void RegisterSkillUseGate(const int32_t skill_id,
                          const SkillUseGateFunction gate) {
  SkillUseGates().push_back({.skill_id = skill_id, .function = gate});
}

void RegisterHeldSkillUseGate(const int32_t reason,
                              const SkillUseGateFunction gate) {
  HeldSkillUseGates().push_back({.skill_id = reason, .function = gate});
}

void RegisterSkillTick(const int32_t skill_id, const SkillTickFunction tick) {
  SkillTicks().push_back({.skill_id = skill_id, .function = tick});
}

void RegisterAffectedAreaTick(const int32_t skill_id,
                              const AffectedAreaTickFunction tick) {
  AffectedAreaTicks().push_back({.skill_id = skill_id, .function = tick});
}

void RegisterAffectedAreaAttack(const int32_t skill_id,
                                const AffectedAreaAttackFunction attack) {
  AffectedAreaAttacks().push_back({.skill_id = skill_id, .function = attack});
}

bool FreezeSkillHandlers() {
  const bool handlers = FreezeTable(SkillHandlers(), "skill handlers");
  const bool cooltimes = FreezeTable(SkillCooltimes(), "skill cooltime rules");
  const bool gates = FreezeTable(SkillUseGates(), "skill use gates");
  const bool held = FreezeTable(HeldSkillUseGates(), "held skill use gates");
  const bool ticks = FreezeTable(SkillTicks(), "skill ticks");
  const bool areas = FreezeTable(AffectedAreaTicks(), "affected area ticks");
  const bool area_attacks =
      FreezeTable(AffectedAreaAttacks(), "affected area attacks");
  const bool area_dots = FreezeAreaDotRequests();
  return handlers && cooltimes && gates && held && ticks && areas &&
         area_attacks && area_dots;
}

SkillHandlerFunction FindSkillHandler(const int32_t skill_id) {
  return FindInTable(SkillHandlers(), skill_id);
}

SkillCooltimeFunction FindSkillCooltime(const int32_t skill_id) {
  return FindInTable(SkillCooltimes(), skill_id);
}

SkillUseGateFunction FindSkillUseGate(const int32_t skill_id) {
  return FindInTable(SkillUseGates(), skill_id);
}

SkillUseGateFunction FindHeldSkillUseGate(const int32_t reason) {
  return FindInTable(HeldSkillUseGates(), reason);
}

bool HasHeldSkillUseGates() { return !HeldSkillUseGates().empty(); }

SkillTickFunction FindSkillTick(const int32_t skill_id) {
  return FindInTable(SkillTicks(), skill_id);
}

AffectedAreaTickFunction FindAffectedAreaTick(const int32_t skill_id) {
  return FindInTable(AffectedAreaTicks(), skill_id);
}

AffectedAreaAttackFunction FindAffectedAreaAttack(const int32_t skill_id) {
  return FindInTable(AffectedAreaAttacks(), skill_id);
}

void OnAffectedAreaAttack(
    field::Field& field, user::User& attacker,
    const std::span<const combat::AttackTargetResult> hits,
    const std::chrono::steady_clock::time_point now) {
  const field::AffectedAreaPool& pool = field.affected_area_pool();
  if (pool.attack_hooked_count() == 0) {
    return;
  }
  // A hook may create or remove areas, so each id is found again before use
  std::array<field::ObjectId, constants::kMaxAreasPerField> ids{};
  size_t count = 0;
  for (const field::AffectedArea& area : pool.areas()) {
    if (count < ids.size() &&
        FindAffectedAreaAttack(area.skill_id) != nullptr) {
      ids[count++] = area.id;
    }
  }
  for (const field::ObjectId id : std::span(ids).first(count)) {
    const field::AffectedArea* found = pool.Find(id);
    if (found == nullptr || attacker.field() != &field) {
      continue;
    }
    const field::AffectedArea area = *found;
    if (const AffectedAreaAttackFunction attack =
            FindAffectedAreaAttack(area.skill_id)) {
      attack(field, area, attacker, hits, now);
    }
  }
}

}  // namespace lonems::game::skill
